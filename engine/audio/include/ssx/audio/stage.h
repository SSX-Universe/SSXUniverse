#pragma once

#include "ssx/core/types.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace ssx::audio {

// A recording that sounds are made from. All of its channels are of one length.
struct Wave {
  int rate = 0;  // frames a second
  std::vector<std::vector<i16>> channels;
  bool loops = false;
  size_t loopFrom = 0, loopTo = 0;  // round and round between these, once it gets there; the second is one past the last
};

// One recording within a sound, and how it goes.
struct Layer {
  std::shared_ptr<const Wave> wave;
  float volume = 1.0f;         // 0 to 1
  float azimuth = 0.0f;        // from straight ahead to the right, in radians
  float randomVolume = 0.0f;   // up to this much more or less, each time it is played
  float randomCents = 0.0f;
  // How loud it is as it goes on: to each in turn, then it ends. Empty: as loud from its start to its end.
  struct Point {
    float seconds = 0.0f;      // less than 0 to stay as it is for good
    float volume = 0.0f;
  };
  float startVolume = 1.0f;
  std::vector<Point> envelope;
  // What its volume and pitch do besides, over and over, from anywhere in them: a value for every hundredth of a second.
  std::vector<float> tremolo;  // times the volume
  std::vector<float> vibrato;  // cents
};

// A sound: everything in it starts together.
struct Patch {
  std::vector<Layer> layers;
  float randomCents = 0.0f;  // for all of them alike
};

// Sound that is made as it is needed, such as music too long to have in memory.
class Stream {
public:
  virtual ~Stream() = default;
  virtual int Rate() const = 0;
  // Fills `frames` frames of stereo, as loud as 16-bit samples: silence for what isn't ready, unless it may be waited for.
  // On the audio thread.
  virtual void Read(float* out, int frames, bool waits) = 0;
};

// What can be heard in a game of the engine's own: any number of sounds, each of which can be changed, moved and stopped as
// it plays, and one piece of music. It knows no game's sounds. Render runs on the audio thread, everything else on the
// caller's.
class Stage {
public:
  using Id = u64;  // of a sound that was played; 0 for none
  enum class Group : u8 { Effects, Voice };
  struct Playing {
    float volume = 1.0f;   // 0 to 1
    float pitch = 1.0f;    // times as fast
    float azimuth = 0.0f;  // from straight ahead to the right, in radians
    Group group = Group::Effects;
    float after = 0.0f;    // seconds until it starts
  };

  explicit Stage(int rate) : rate_(rate) {}

  Id Play(std::shared_ptr<const Patch> patch, const Playing& how);
  // For one that still plays; nothing for others.
  void Change(Id id, float volume, float pitch, float azimuth);
  void Stop(Id id, float fadeSeconds = 0.0f);
  void StopAll(float fadeSeconds = 0.0f);
  bool Plays(Id id) const;

  // In place of what plays now, at once (null: none).
  void SetMusic(std::shared_ptr<Stream> music, float volume);
  void SetMusicVolume(float volume);  // of what plays
  // The player's settings, 0 to 1, for what is playing too.
  void SetVolumes(float music, float effects, float voice);

  // Fills `frames` frames of interleaved stereo. `waits`: for the music to be ready, where nobody is listening yet.
  void Render(i16* out, int frames, bool waits = false);
  // Left and right changed over, for a mirrored picture.
  void SetMirrored(bool mirrored) { mirrored_ = mirrored; }
  // Whether it was last asked to wait: what is late then has to be waited for, not left for later.
  bool Waits() const { return waits_; }

private:
  static Playing Heard(Playing how);
  struct Voice {
    Id id = 0;
    std::shared_ptr<const Patch> patch;
    const Layer* layer = nullptr;
    Playing how;
    double at = 0.0;        // in the wave's frames
    float volume = 1.0f, cents = 0.0f;  // its own, with what chance did to them
    size_t point = 0;       // of the envelope
    float pointLeft = 0.0f, envelope = 1.0f;
    size_t tremolo = 0, vibrato = 0;
    float fade = 1.0f, fadeBy = 0.0f;  // each hundredth of a second
    float gains[2][2] = {};            // from each channel to each side, as they are now
    bool started = false, ended = false;
  };
  float Chance();  // -1 to 1
  void Tick(std::vector<float>& mix, int frames, bool waits);
  void Mix(Voice& v, std::vector<float>& mix, int frames);

  const int rate_;
  mutable std::mutex lock_;
  std::atomic<bool> waits_ = false, mirrored_ = false;
  std::span<Voice> Of(Id id);  // its voices, one for each layer; with the lock held
  std::vector<Voice> voices_;  // by their ids, as those only go up
  Id last_ = 0;
  u32 chance_ = 0x2545F491u;
  float musicVolume_ = 1.0f, effectsVolume_ = 1.0f, voiceVolume_ = 1.0f;
  std::shared_ptr<Stream> music_;
  float musicGain_ = 1.0f, musicTo_ = 1.0f;
  double musicAt_ = 0.0;
  std::vector<float> musicFrames_;  // read from it, of which the first is the last one that was played
  // What is mixed goes out in other amounts than it comes in.
  std::vector<float> mix_;
  size_t mixAt_ = 0;
};

}  // namespace ssx::audio
