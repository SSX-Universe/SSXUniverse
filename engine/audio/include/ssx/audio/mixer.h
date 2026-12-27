#pragma once

#include "ssx/core/sound.h"

#include <memory>
#include <mutex>
#include <vector>

namespace ssx::audio {

// Mixes the launcher's own sound: a looping piece of music, which fades over into the next, and any number of short sounds over it. Games bring their
// own mixers. Render runs on the audio thread, everything else on the caller's; both only hold the lock briefly.
class Mixer {
public:
  explicit Mixer(int rate) : rate_(rate) {}

  // Fills `frames` frames of interleaved stereo.
  void Render(i16* out, int frames);

  // Changes the music (null: none): what played fades out as the other comes in. A piece that was heard before goes on
  // from where it was, as long as somebody else still holds it.
  void SetMusic(std::shared_ptr<const Sound> music, float gain);
  // Fades the music in or out. Out, it keeps its place.
  void SetMusicPlaying(bool playing);
  void Play(std::shared_ptr<const Sound> sound, float gain);
  // 0..1, for what is playing too.
  void SetVolumes(float music, float effects);
  // Lets go of music that is silent and that nobody else holds. Call it now and then.
  void Tidy();
  // Nothing can be heard, or will be without another call.
  bool Idle() const;

private:
  struct Voice {
    std::shared_ptr<const Sound> sound;
    float gain = 1.0f;
    double at = 0.0;  // in the sound's frames
  };
  struct Track {
    Voice voice;
    float fade = 0.0f;
  };
  // The sound's frame at the voice's place, between two of its own; then moves on. False past the end.
  bool Step(Voice& v, bool loop, float& left, float& right) const;

  const int rate_;
  mutable std::mutex lock_;
  std::vector<Track> music_;           // what plays, what fades out and what may come back
  std::shared_ptr<const Sound> wanted_;  // the one of them that is to be heard
  bool musicPlaying_ = false;
  bool changing_ = false;  // from one piece to another, which is quicker than starting and stopping
  std::vector<Voice> voices_;
  float musicVolume_ = 1.0f, effectsVolume_ = 1.0f;
};

}  // namespace ssx::audio
