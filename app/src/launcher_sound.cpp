#include "launcher_sound.h"

#include "ssx/core/log.h"
#include "ssx/platform/filesystem.h"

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

}  // namespace

void LauncherSound::Load(const std::string& dir) {
  styleDir_ = dir;
  const launcher::StyleSounds sounds = dir.empty() ? launcher::StyleSounds{} : launcher::ReadStyleSounds(dir);
  for (int i = 0; i < static_cast<int>(ui::Cue::Count); ++i) cues_[i] = {ReadSound(sounds.cues[i].file), sounds.cues[i].gain};
  std::shared_ptr<const Sound> music = ReadSound(sounds.music.file);
  any_ = music != nullptr;
  for (const Cued& c : cues_) any_ = any_ || c.sound;
  mixer_.SetMusic(std::move(music), sounds.music.gain);
  if (!any_) {
    output_.reset();
    return;
  }
  if (output_) return;
  paused_ = false;
  output_ = platform::OpenAudioOutput(
      kRate, 2, [](i16* frames, int count, void* user) { static_cast<audio::Mixer*>(user)->Render(frames, count); }, &mixer_);
}

void LauncherSound::Update(const State& state, ui::Cue cue) {
  if (state.styleDir != styleDir_ || state.revision != revision_) {
    revision_ = state.revision;
    Load(state.styleDir);
  }
  if (!output_) return;
  mixer_.SetVolumes(state.musicVolume, state.effectsVolume);
  mixer_.SetMusicPlaying(state.music);
  if (const Cued& c = cues_[static_cast<int>(cue)]; c.sound && state.effectsVolume > 0.0f) mixer_.Play(c.sound, c.gain);
  // While a game plays there is nothing to hear: the device rests.
  if (const bool idle = mixer_.Idle(); idle != paused_) {
    paused_ = idle;
    output_->SetPaused(idle);
  }
}

}  // namespace ssx::app
