#include "course_sounds.h"

#include "sound/bxaudio.h"
#include "sound/fileparser.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>

namespace ssx::online::tricky {
namespace {

using audio::Stage;
using Patches = std::vector<std::shared_ptr<const audio::Patch>>;

constexpr float kFull = 127.0f;
constexpr int kKey = 60, kVelocity = 127;  // SNDplaysetdef's: nothing of a course asks for others

std::shared_ptr<const audio::Patch> ToPatch(games::common::EaPatch&& in) {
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

// The game's sound library, over the stage.
class Library final : public game::cSoundLibrary {
public:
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
      log::Debug("SSX Tricky: the sounds {} aren't there", name);  // the game's lists name some that aren't on the disc
      return nullptr;
    }
    const u32 count = u32{bytes[6]} | u32{bytes[7]} << 8;
    sounds.resize(count);
    for (u32 i = 0; i < count; ++i) {
      games::common::EaPatch patch;
      std::string error;
      if (games::common::ReadEaBankPatch(bytes, i, patch, &error)) sounds[i] = ToPatch(std::move(patch));
      else if (error != "no such sound") log::Debug("SSX Tricky: sound {} of {} can't be read: {}", i, name, error);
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
    if (told_.insert({bank, patch}).second) log::Detail("SSX Tricky: plays sound {} of bank {} at {}", patch, bank, vol);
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
  static float Turn(int azimuth) { return static_cast<float>(azimuth) * (3.14159265f / 32768.0f); }
  std::shared_ptr<const audio::Patch> Find(int bank, int patch) const {
    const auto it = banks_.find(bank);
    if (it == banks_.end() || !it->second || patch < 0 || static_cast<size_t>(patch) >= it->second->size()) return nullptr;
    return (*it->second)[static_cast<size_t>(patch)];
  }

  Stage* stage_ = nullptr;
  std::map<std::string, Patches> read_;
  std::map<int, const Patches*> banks_;
  std::map<int, Stage::Id> playing_;
  std::set<std::pair<int, int>> told_;
  int next_ = 0;
};

class Sounds final : public CourseSounds {
public:
  explicit Sounds(std::shared_ptr<CourseFiles> files) : files_(std::move(files)), audio_(&library_) {}

  bool Load(std::string* error) {
    const auto text = [&](const char* file, std::string& out) {
      std::vector<u8> bytes;
      if (!platform::ReadFile(platform::JoinPath(files_->filesDir, file), bytes) || bytes.size() > size_t{1} << 20) return false;
      out.assign(bytes.begin(), bytes.end());
      return true;
    };
    std::string banks, chants, levels;
    if (!library_.archive.Open(platform::JoinPath(files_->filesDir, "DATA/AUDIO/AUDIO.BIG"), error)) return false;
    if (!text("DATA/CONFIG/BANKS.INF", banks)) {
      if (error) *error = "DATA/CONFIG/BANKS.INF can't be read";
      return false;
    }
    std::string track = files_->code;
    std::transform(track.begin(), track.end(), track.begin(), [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
    if (track == "MERQUER") audio_.EverywhereSound = 0x7A;  // cBXAudio::WorldSound's kVenueMerquryCity
    LoadBanks(banks, track);
    // cBXAudio::LoadAmbienceNames
    if (text("DATA/CONFIG/CHANT.INF", chants)) {
      const int size = static_cast<int>(chants.size());
      game::FileParser file(chants.c_str(), size);
      char name[0x40];
      if (file.FindSection("GLOBAL")) {
        while (!file.IsEOF()) {
          if (file.AssignString(file.GetName(), name, sizeof(name))) audio_.BankNames.emplace_back(name);
        }
      }
      audio_.Triggers.LoadChantBanks(chants.c_str(), size);
    }
    if (text("DATA/CONFIG/AUDIO.INF", levels)) {
      game::FileParser file(levels.c_str(), static_cast<int>(levels.size()));
      int level = 100;
      if (file.FindSection("IGLEVELSCALING")) {
        while (!file.IsEOF()) {
          file.GetName();
          file.AssignInt("SFXLEVEL", &level);
        }
      }
      audio_.SfxVolume = static_cast<float>(std::clamp(level, 0, 200)) / 100.0f;
    }
    // What the course's places ask for is read now, not as somebody comes near.
    if (const game::cWorldSound* world = files_->course.Sounds()) {
      for (const auto& box : world->Boxes) {
        for (const int trigger : TriggersOf(*box.Audio)) {
          for (const bool first : {true, false}) {
            if (const char* bank = game::cWorldTriggerManager::SwapBankPath(trigger, first)) library_.Read(bank);
          }
          if (trigger != game::AUDIO_TRIGGER_CHANT) continue;
          for (const auto& name : audio_.Triggers.ChantBank[game::GENERAL_CHANTS]) {
            if (name[0]) library_.Read(name);
          }
        }
      }
    }
    return true;
  }

  void Begin(Stage& stage) override {
    library_.Reach(stage);
    const game::cBXAudio::tEnter enter(audio_);
    audio_.reset();
  }

  void Step(std::span<const LifeNoise> noises, const CameraView& ear, Stage& stage) override {
    library_.Reach(stage);
    if (paused_ || !std::isfinite(ear.position.x + ear.position.y + ear.position.z + ear.yaw + ear.pitch)) return;
    const game::cBXAudio::tEnter enter(audio_);
    for (const LifeNoise& n : noises) {
      const game::tResolveFile& file = files_->course.File();
      if (n.thing < 0 || n.thing >= file.NumInstances) continue;
      game::tInstanceRecord* inst = file.Instances.get() + n.thing;
      if (n.sound >= 0) audio_.WorldSound(inst, n.sound);
      else audio_.CollisionSound({n.place.x * 100.0f, n.place.y * 100.0f, n.place.z * 100.0f, 1.0f}, n.speed * 100.0f, inst);
    }
    const auto three = [](Vec3 v, float times = 1.0f) { return game::t3Vector(v.x * times, v.y * times, v.z * times); };
    const Vec3 ahead = ear.Forward(), right = ear.Right();
    audio_.update(files_->course.Sounds(), {three(ear.position, 100.0f), three(right), three(ahead), three(Cross(right, ahead))});
  }

  void Pause(bool paused, Stage& stage) override {
    library_.Reach(stage);
    if (paused == paused_) return;
    paused_ = paused;
    const game::cBXAudio::tEnter enter(audio_);
    if (paused) audio_.reset();  // what sounds all the time starts again with the next step
  }

private:
  // The part of InGameLoad that is for the course's banks.
  void LoadBanks(const std::string& text, const std::string& track) {
    game::FileParser banks(text.c_str(), static_cast<int>(text.size()));
    char path[0x80] = "", base[0x80], name[0x60];
    if (banks.FindSection("GLOBAL")) {
      while (!banks.IsEOF()) {
        banks.GetName();
        banks.AssignString("BASEPATH", path, sizeof(path));
      }
    }
    banks.rewind();
    while (const char* section = banks.FindNextSection()) {
      if (std::string_view(section).find(track) == std::string_view::npos) continue;
      std::copy(std::begin(path), std::end(path), base);
      while (!banks.IsEOF()) {
        banks.GetName();
        banks.AssignString("BASEPATH", base, sizeof(base));
        const auto file = [&] { return std::string(base) + name; };
        if (banks.AssignString("BANK", name, sizeof(name))) library_.BANK_load(game::SOUND_BANK_TRACK, file().c_str());
        else if (banks.AssignString("CROWD", name, sizeof(name))) library_.BANK_load(game::SOUND_BANK_CROWD, file().c_str());
        else if (banks.AssignString("SWAP", name, sizeof(name))) audio_.BankNames.push_back(file());
      }
    }
  }

  static std::vector<int> TriggersOf(const game::tInstanceAudio& audio) {
    std::vector<int> triggers;
    const char* cursor = audio.Data->Volumes;
    for (int i = 0; i < audio.Data->NumVolumes; ++i) {
      const auto* volume = reinterpret_cast<const game::tAudioVolume*>(cursor);
      triggers.push_back(volume->m_eTrigger);
      Skip(cursor, volume->m_eType);
    }
    return triggers;
  }
  static void Skip(const char*& cursor, int type) {
    using namespace game;
    SKIP_AUDIO_VOLUME(cursor, type)
  }

  std::shared_ptr<CourseFiles> files_;
  Library library_;
  game::cBXAudio audio_;
  bool paused_ = false;
};

}  // namespace

std::unique_ptr<CourseSounds> LoadCourseSounds(std::shared_ptr<CourseFiles> files, std::string* error) {
  auto sounds = std::make_unique<Sounds>(std::move(files));
  if (!sounds->Load(error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::tricky
