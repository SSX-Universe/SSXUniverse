#pragma once

#include "ssx/core/sound.h"

#include <memory>
#include <mutex>
#include <vector>

namespace ssx::audio {

// Mixes the launcher's own sound: one looping piece of music and any number of short sounds over it. Games bring their
// own mixers. Render runs on the audio thread, everything else on the caller's; both only hold the lock briefly.
class Mixer {
public:
  explicit Mixer(int rate) : rate_(rate) {}

  // Fills `frames` frames of interleaved stereo.
  void Render(i16* out, int frames);

  // Replaces the music, from its start (null: none).
  void SetMusic(std::shared_ptr<const Sound> music, float gain);
  // Fades the music in or out. Out, it keeps its place.
  void SetMusicPlaying(bool playing);
  void Play(std::shared_ptr<const Sound> sound, float gain);
  // 0..1, for what is playing too.
  void SetVolumes(float music, float effects);
  // Nothing can be heard, or will be without another call.
  bool Idle() const;

private:
  struct Voice {
    std::shared_ptr<const Sound> sound;
    float gain = 1.0f;
    double at = 0.0;  // in the sound's frames
  };
  // The sound's frame at the voice's place, between two of its own; then moves on. False past the end.
  bool Step(Voice& v, bool loop, float& left, float& right) const;

  const int rate_;
  mutable std::mutex lock_;
  Voice music_;
  bool musicPlaying_ = false;
  float musicFade_ = 0.0f;
  std::vector<Voice> voices_;
  float musicVolume_ = 1.0f, effectsVolume_ = 1.0f;
};

}  // namespace ssx::audio
