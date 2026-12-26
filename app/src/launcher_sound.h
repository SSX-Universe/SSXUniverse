#pragma once

#include "ssx/audio/mixer.h"
#include "ssx/launcher/style.h"
#include "ssx/platform/audio.h"
#include "ssx/ui/context.h"

#include <memory>
#include <string>

namespace ssx::app {

// The launcher's own sound: the menu music and sounds of the launcher style in use. The launcher's own look has none.
class LauncherSound {
public:
  struct State {
    std::string styleDir;  // empty: no style
    int revision = 0;      // another number for the same folder: its files are read again
    double now = 0.0;      // seconds; another style is only heard once it has been in use for a moment
    bool music = false;    // the launcher has the window, not a game
    float musicVolume = 1.0f, effectsVolume = 1.0f;
  };
  // Every frame, with what the player did in it.
  void Update(const State& state, ui::Cue cue);

private:
  struct Cued {
    std::shared_ptr<const Sound> sound;
    float gain = 1.0f;
  };
  void Load(const std::string& dir);

  static constexpr int kRate = 48000;
  audio::Mixer mixer_{kRate};
  std::string styleDir_;
  int revision_ = 0;
  std::string nextDir_;  // the style that is waiting to be heard, and since when
  double nextSince_ = 0.0;
  Cued cues_[static_cast<int>(ui::Cue::Count)];
  bool any_ = false;
  bool paused_ = false;
  std::unique_ptr<platform::AudioOutput> output_;  // closed before the mixer goes
};

}  // namespace ssx::app
