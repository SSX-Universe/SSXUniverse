// Audio output on SDL3 (ssx/platform/audio.h).
#include "ssx/platform/audio.h"

#include "ssx/core/log.h"

#include <SDL3/SDL.h>

#include <vector>

namespace ssx::platform {
namespace {

class SdlAudioOutput final : public AudioOutput {
public:
  SdlAudioOutput(int channels, AudioPull pull, void* user) : channels_(channels), pull_(pull), user_(user) {}
  ~SdlAudioOutput() override {
    if (stream_) SDL_DestroyAudioStream(stream_);
  }

  bool Open(int rate) {
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
      log::Warn("No audio: {}", SDL_GetError());
      return false;
    }
    const SDL_AudioSpec spec{SDL_AUDIO_S16, channels_, rate};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &SdlAudioOutput::Callback, this);
    if (!stream_) {
      log::Warn("No audio device: {}", SDL_GetError());
      return false;
    }
    SDL_ResumeAudioStreamDevice(stream_);
    return true;
  }

  void SetVolume(float volume) override {
    if (stream_) SDL_SetAudioStreamGain(stream_, volume);
  }

  void SetPaused(bool paused) override {
    if (!stream_) return;
    if (paused) SDL_PauseAudioStreamDevice(stream_);
    else SDL_ResumeAudioStreamDevice(stream_);
  }

private:
  static void SDLCALL Callback(void* user, SDL_AudioStream* stream, int additional, int) {
    auto* self = static_cast<SdlAudioOutput*>(user);
    const int frameBytes = 2 * self->channels_;
    const int frames = additional / frameBytes;
    if (frames <= 0) return;
    self->buffer_.resize(static_cast<size_t>(frames) * static_cast<size_t>(self->channels_));
    self->pull_(self->buffer_.data(), frames, self->user_);
    SDL_PutAudioStreamData(stream, self->buffer_.data(), frames * frameBytes);
  }

  int channels_;
  AudioPull pull_;
  void* user_;
  SDL_AudioStream* stream_ = nullptr;
  std::vector<i16> buffer_;  // the audio thread's only
};

}  // namespace

std::unique_ptr<AudioOutput> OpenAudioOutput(int rate, int channels, AudioPull pull, void* user) {
  if (!pull || (channels != 1 && channels != 2) || rate <= 0) return nullptr;
  auto out = std::make_unique<SdlAudioOutput>(channels, pull, user);
  if (!out->Open(rate)) return nullptr;
  return out;
}

}  // namespace ssx::platform
