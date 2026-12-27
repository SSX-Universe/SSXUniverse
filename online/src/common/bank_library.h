#pragma once

#include "ssx/audio/stage.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_sound.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

// What SSX (2000) and SSX Tricky have in common here: banks of sounds in one archive, played by EA's sound library.
namespace ssx::online::common {

// A sound of a bank as the stage plays it.
inline std::shared_ptr<const audio::Patch> ToPatch(games::common::EaPatch&& in) {
  constexpr int kKey = 60, kVelocity = 127;  // SNDplaysetdef's: nothing of a course asks for others
  auto patch = std::make_shared<audio::Patch>();
  patch->randomCents = in.randomCents;
  for (games::common::EaLayer& l : in.layers) {
    if (kKey < l.keyMin || kKey > l.keyMax || kVelocity < l.velocityMin || kVelocity > l.velocityMax) continue;
    auto wave = std::make_shared<audio::Wave>();
    wave->rate = l.sound.rate;
    wave->channels = std::move(l.sound.channels);
    wave->loops = l.loops, wave->loopFrom = l.loopFrom, wave->loopTo = l.loopTo;
    audio::Layer layer;
    layer.wave = std::move(wave);
    layer.volume = l.sound.volume;
    layer.azimuth = std::sin(l.pan * 1.5707963f) * 1.5707963f;  // the library's table (SNDI_pantoazimuth)
    layer.randomVolume = l.randomVolume, layer.randomCents = l.randomCents;
    layer.startVolume = l.startVolume;
    for (const auto& p : l.envelope) layer.envelope.push_back({p.seconds, p.volume});
    layer.tremolo = std::move(l.tremolo), layer.vibrato = std::move(l.vibrato);
    patch->layers.push_back(std::move(layer));
  }
  return patch->layers.empty() ? nullptr : patch;
}

// EA's sound library over the stage, for a game's own sound code. `Base` is what that code calls: BANK_load, BANK_has,
// SNDBANK_play, SNDover, SNDset and SNDstop, as they are in online/src/tricky/game/sound/bxaudio.h.
template <class Base>
class BankLibrary final : public Base {
public:
  using Stage = audio::Stage;
  using Patches = std::vector<std::shared_ptr<const audio::Patch>>;

  explicit BankLibrary(const char* game) : game_(game) {}

  games::common::EaArchive archive;  // AUDIO.BIG

  void Reach(Stage& stage) { stage_ = &stage; }

  // By the game's name of it, "|data\audio\x.bnk". It stays read.
  const Patches* Read(const std::string& name) {
    std::string path = name.substr(name.empty() || name[0] != '|' ? 0 : 1);
    std::transform(path.begin(), path.end(), path.begin(), [](char c) { return c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    const auto known = read_.find(path);
    if (known != read_.end()) return known->second.empty() ? nullptr : &known->second;
    Patches& sounds = read_[path];
    constexpr u32 kMost = 4u << 20;
    const games::common::EaArchive::File* file = archive.Find(path);
    std::vector<u8> bytes;
    if (!file || file->size > kMost || !archive.Read(*file, bytes) || bytes.size() < 8) {
      log::Debug("{}: the sounds {} aren't there", game_, name);  // the game's lists name some that aren't on the disc
      return nullptr;
    }
    const u32 count = u32{bytes[6]} | u32{bytes[7]} << 8;
    sounds.resize(count);
    for (u32 i = 0; i < count; ++i) {
      games::common::EaPatch patch;
      std::string error;
      if (games::common::ReadEaBankPatch(bytes, i, patch, &error)) sounds[i] = ToPatch(std::move(patch));
      else if (error != "no such sound") log::Debug("{}: sound {} of {} can't be read: {}", game_, i, name, error);
    }
    return &sounds;
  }

  bool BANK_load(int bank, const char* name) override {
    const Patches* sounds = Read(name);
    banks_[bank] = sounds;
    return sounds != nullptr;
  }
  bool BANK_has(int bank, int patch) override { return Find(bank, patch) != nullptr; }
  int SNDBANK_play(int bank, int patch, int vol, int azimuth, int pitch) override {
    const auto sound = Find(bank, patch);
    if (!sound) return -1;
    if (told_.insert({bank, patch}).second) log::Detail("{}: plays sound {} of bank {} at {}", game_, patch, bank, vol);
    const int handle = next_++;
    playing_[handle] = stage_->Play(sound, {.volume = static_cast<float>(vol) / kFull, .pitch = static_cast<float>(pitch) / 4096.0f, .azimuth = Turn(azimuth)});
    return handle;
  }
  bool SNDover(int handle) override {
    const auto it = playing_.find(handle);
    if (it != playing_.end() && stage_->Plays(it->second)) return false;
    if (it != playing_.end()) playing_.erase(it);
    return true;
  }
  void SNDset(int handle, int vol, int azimuth, int pitch) override {
    const auto it = playing_.find(handle);
    if (it != playing_.end()) stage_->Change(it->second, static_cast<float>(vol) / kFull, static_cast<float>(pitch) / 4096.0f, Turn(azimuth));
  }
  void SNDstop(int handle, float seconds) override {
    const auto it = playing_.find(handle);
    if (it == playing_.end()) return;
    stage_->Stop(it->second, seconds);
    playing_.erase(it);
  }

private:
  static constexpr float kFull = 127.0f;
  static float Turn(int azimuth) { return static_cast<float>(azimuth) * (3.14159265f / 32768.0f); }
  std::shared_ptr<const audio::Patch> Find(int bank, int patch) const {
    const auto it = banks_.find(bank);
    if (it == banks_.end() || !it->second || patch < 0 || static_cast<size_t>(patch) >= it->second->size()) return nullptr;
    return (*it->second)[static_cast<size_t>(patch)];
  }

  const char* game_;  // for the log
  Stage* stage_ = nullptr;
  std::map<std::string, Patches> read_;
  std::map<int, const Patches*> banks_;
  std::map<int, Stage::Id> playing_;
  std::set<std::pair<int, int>> told_;
  int next_ = 0;
};

}  // namespace ssx::online::common
