#pragma once

#include "ssx/core/types.h"

#include <memory>

namespace ssx::platform {

// Fills `count` frames of interleaved signed 16-bit PCM. Called on the audio thread.
using AudioPull = void (*)(i16* frames, int count, void* user);

// Sound to the default output device, pulled as the device needs it. Closed when destroyed.
class AudioOutput {
public:
  virtual ~AudioOutput() = default;
  virtual void SetVolume(float volume) = 0;  // 0..1
  // Paused: the device stops pulling (the source is not asked for frames, so it does not move on).
  virtual void SetPaused(bool paused) = 0;
};

// Opens the default output at rate Hz with 1 or 2 channels. Null when there is no device.
std::unique_ptr<AudioOutput> OpenAudioOutput(int rate, int channels, AudioPull pull, void* user);

}  // namespace ssx::platform
