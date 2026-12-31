#include "launcher_sound.h"

#include "made_sounds.h"

#include "ssx/core/log.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <chrono>

namespace ssx::app {
namespace {

std::shared_ptr<const Sound> ReadSound(const std::string& path) {
  std::vector<u8> bytes;
  auto sound = std::make_shared<Sound>();
  if (path.empty()) return nullptr;
  if (!platform::ReadFile(path, bytes) || !DecodeWav(bytes, *sound)) {
    log::Warn("Launcher sound {} could not be read", path);
    return nullptr;
  }
  return sound;
}

// How much is read ahead for styles that aren't in use: a handful of songs. Beyond that they are read when chosen.
constexpr size_t kAheadBytes = 96u << 20;

}  // namespace

size_t LauncherSound::Sounds::Bytes() const {
  size_t bytes = music.sound ? music.sound->samples.size() * sizeof(i16) : 0;
  for (const Cued& c : cues) bytes += c.sound ? c.sound->samples.size() * sizeof(i16) : 0;
  return bytes;
}

LauncherSound::Sounds LauncherSound::Read(const std::string& dir, u64 stamp) {
  Sounds sounds;
  sounds.stamp = stamp;
  const launcher::StyleSounds files = launcher::ReadStyleSounds(dir);
  for (int i = 0; i < static_cast<int>(ui::Cue::Count); ++i) sounds.cues[i] = {ReadSound(files.cues[i].file), files.cues[i].gain};
  sounds.music = {ReadSound(files.music.file), files.music.gain};
  return sounds;
}

LauncherSound::Sounds LauncherSound::MakeOwn() {
  Sounds sounds;
  for (int i = 0; i < static_cast<int>(ui::Cue::Count); ++i) {
    if (Sound made = MakeMenuSound(static_cast<ui::Cue>(i)); made.Frames() > 0) sounds.cues[i] = {std::make_shared<Sound>(std::move(made)), 1.0f};
  }
  return sounds;
}

// Takes in what was read, and starts on what is needed next: the style in use first.
void LauncherSound::Collect(const State& state) {
  if (reader_.valid()) {
    if (reader_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    read_[reading_] = reader_.get();
  }
  // Without the launcher's music, a game's memory comes first.
  if (!state.music) std::erase_if(read_, [&](const auto& r) { return r.first != state.styleDir; });
  size_t bytes = 0;
  for (const auto& [dir, sounds] : read_) bytes += sounds.Bytes();
  const std::pair<std::string, u64>* next = nullptr;
  for (const auto& style : state.styles) {
    const auto known = read_.find(style.first);
    if (known != read_.end() && known->second.stamp == style.second) continue;
    if (style.first == state.styleDir) {
      next = &style;
      break;
    }
    if (!next && state.music && known == read_.end() && bytes < kAheadBytes) next = &style;
  }
  if (!next) return;
  reading_ = next->first;
  reader_ = std::async(std::launch::async, &LauncherSound::Read, next->first, next->second);
}

void LauncherSound::Update(const State& state, ui::Cue cue) {
  Collect(state);
  const auto found = read_.find(state.styleDir);
  const Sounds* sounds = state.styleDir.empty() ? &own_ : found == read_.end() ? nullptr : &found->second;
  if (state.styleDir != heard_ || (sounds && sounds->stamp != heardStamp_)) {
    // Not read yet: the old music goes already, and the new comes as soon as it is there.
    mixer_.SetMusic(sounds ? sounds->music.sound : nullptr, sounds ? sounds->music.gain : 1.0f);
    if (sounds || state.styleDir.empty()) heard_ = state.styleDir, heardStamp_ = sounds ? sounds->stamp : 0;
    else heard_ = "?";
  }
  mixer_.Tidy();
  using Reel = launcher::VoteReveal::Heard;
  if (state.reel.what != Reel::What::Nothing && !stop_) {
    for (int i = 0; i < 6; ++i) ticks_.push_back(std::make_shared<Sound>(MakeReelTick(1.0f + 0.12f * static_cast<float>(i))));
    stop_ = std::make_shared<Sound>(MakeReelStop());
  }
  if (!output_ && (stop_ || (sounds && sounds->Bytes() > 0))) {
    paused_ = false;
    output_ = platform::OpenAudioOutput(
        kRate, 2, [](i16* frames, int count, void* user) { static_cast<audio::Mixer*>(user)->Render(frames, count); }, &mixer_);
  }
  if (!output_) return;
  mixer_.SetVolumes(state.musicVolume, state.effectsVolume);
  mixer_.SetMusicPlaying(state.music);
  if (sounds && state.effectsVolume > 0.0f) {
    if (const Cued& c = sounds->cues[static_cast<int>(cue)]; c.sound) mixer_.Play(c.sound, c.gain);
  }
  if (state.effectsVolume > 0.0f && state.reel.what == Reel::What::Passes) mixer_.Play(ticks_[std::min(static_cast<size_t>(state.reel.at * static_cast<float>(ticks_.size())), ticks_.size() - 1)], 1.0f);
  if (state.effectsVolume > 0.0f && state.reel.what == Reel::What::Stops) mixer_.Play(stop_, 1.0f);
  // While a game plays there is nothing to hear: the device rests.
  if (const bool idle = mixer_.Idle(); idle != paused_) {
    paused_ = idle;
    output_->SetPaused(idle);
  }
}

}  // namespace ssx::app
