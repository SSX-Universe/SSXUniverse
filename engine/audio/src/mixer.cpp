#include "ssx/audio/mixer.h"

#include <algorithm>
#include <cmath>

namespace ssx::audio {
namespace {
constexpr float kMusicFadeSeconds = 0.6f;    // starting and stopping
constexpr float kMusicChangeSeconds = 0.3f;  // from one piece to another
}

void Mixer::SetMusic(std::shared_ptr<const Sound> music, float gain) {
  if (music && (music->Frames() == 0 || music->rate <= 0)) music = nullptr;
  std::lock_guard<std::mutex> guard(lock_);
  auto track = std::find_if(music_.begin(), music_.end(), [&](const Track& t) { return t.voice.sound == music; });
  if (music && track == music_.end()) track = music_.insert(music_.end(), Track{{music, gain, 0.0}, 0.0f});
  if (music) track->voice.gain = gain;
  changing_ = std::any_of(music_.begin(), music_.end(), [](const Track& t) { return t.fade > 0.0f; });
  wanted_ = std::move(music);  // the old one is among the tracks as well, so it isn't freed here
}

void Mixer::Tidy() {
  std::vector<Track> gone;  // freed after the lock
  std::lock_guard<std::mutex> guard(lock_);
  for (Track& t : music_) {
    if (t.fade <= 0.0f && t.voice.sound != wanted_ && t.voice.sound.use_count() == 1) gone.push_back({std::move(t.voice), 0.0f});
  }
  if (!gone.empty()) std::erase_if(music_, [](const Track& t) { return !t.voice.sound; });
}

void Mixer::SetMusicPlaying(bool playing) {
  std::lock_guard<std::mutex> guard(lock_);
  if (playing != musicPlaying_) changing_ = false;
  musicPlaying_ = playing;
}

void Mixer::Play(std::shared_ptr<const Sound> sound, float gain) {
  if (!sound || sound->Frames() == 0 || sound->rate <= 0) return;
  std::lock_guard<std::mutex> guard(lock_);
  voices_.push_back({std::move(sound), gain, 0.0});
}

void Mixer::SetVolumes(float music, float effects) {
  std::lock_guard<std::mutex> guard(lock_);
  musicVolume_ = std::clamp(music, 0.0f, 1.0f);
  effectsVolume_ = std::clamp(effects, 0.0f, 1.0f);
}

bool Mixer::Idle() const {
  std::lock_guard<std::mutex> guard(lock_);
  return voices_.empty() && (!wanted_ || !musicPlaying_) &&
         std::none_of(music_.begin(), music_.end(), [](const Track& t) { return t.fade > 0.0f; });
}

bool Mixer::Step(Voice& v, bool loop, float& left, float& right) const {
  const Sound& s = *v.sound;
  const size_t frames = s.Frames(), channels = static_cast<size_t>(s.channels);
  size_t i = static_cast<size_t>(v.at);
  if (i >= frames) {
    if (!loop) return false;
    v.at = std::fmod(v.at, static_cast<double>(frames));
    i = static_cast<size_t>(v.at);
  }
  const size_t next = i + 1 < frames ? i + 1 : loop ? 0 : i;
  const float t = static_cast<float>(v.at - static_cast<double>(i));
  const auto sample = [&](size_t c) {
    const float a = s.samples[i * channels + c], b = s.samples[next * channels + c];
    return a + (b - a) * t;
  };
  left = sample(0);
  right = channels > 1 ? sample(1) : left;
  v.at += static_cast<double>(s.rate) / rate_;
  return true;
}

void Mixer::Render(i16* out, int frames) {
  std::vector<std::shared_ptr<const Sound>> ended;  // freed after the lock
  {
    std::lock_guard<std::mutex> guard(lock_);
    const float fadeStep = 1.0f / ((changing_ ? kMusicChangeSeconds : kMusicFadeSeconds) * static_cast<float>(rate_));
    for (int f = 0; f < frames; ++f) {
      float mix[2] = {0.0f, 0.0f}, left = 0.0f, right = 0.0f;
      for (Track& t : music_) {
        t.fade = std::clamp(t.fade + (musicPlaying_ && t.voice.sound == wanted_ ? fadeStep : -fadeStep), 0.0f, 1.0f);
        if (t.fade <= 0.0f || !Step(t.voice, true, left, right)) continue;
        const float gain = t.voice.gain * musicVolume_ * t.fade;
        mix[0] += left * gain;
        mix[1] += right * gain;
      }
      for (Voice& v : voices_) {
        if (!v.sound) continue;
        if (!Step(v, false, left, right)) {
          ended.push_back(std::move(v.sound));
          v.sound = nullptr;
          continue;
        }
        mix[0] += left * v.gain * effectsVolume_;
        mix[1] += right * v.gain * effectsVolume_;
      }
      for (int c = 0; c < 2; ++c) out[f * 2 + c] = static_cast<i16>(std::lround(std::clamp(mix[c], -32768.0f, 32767.0f)));
    }
    std::erase_if(voices_, [](const Voice& v) { return !v.sound; });
  }
}

}  // namespace ssx::audio
