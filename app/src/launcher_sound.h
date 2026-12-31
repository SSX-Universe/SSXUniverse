#pragma once

#include "ssx/audio/mixer.h"
#include "ssx/launcher/style.h"
#include "ssx/launcher/vote_reveal.h"
#include "ssx/platform/audio.h"
#include "ssx/ui/context.h"

#include <future>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ssx::app {

// The launcher's own sound: the menu music and sounds of the launcher style in use. The launcher's own look has
// sounds that are made here, and no music.
// Files are read on a thread of their own, those of the other styles ahead of time, so that the music changes together
// with the look.
class LauncherSound {
public:
  struct State {
    std::string styleDir;  // empty: no style
    std::vector<std::pair<std::string, u64>> styles;  // all there are, each with a number that changes with its files
    bool music = false;    // the launcher has the window, not a game
    float musicVolume = 1.0f, effectsVolume = 1.0f;
    launcher::VoteReveal::Heard reel = {};  // of a party's vote, in this frame
  };
  // Every frame, with what the player did in it.
  void Update(const State& state, ui::Cue cue);

private:
  struct Cued {
    std::shared_ptr<const Sound> sound;
    float gain = 1.0f;
  };
  struct Sounds {
    u64 stamp = 0;
    Cued cues[static_cast<int>(ui::Cue::Count)];
    Cued music;
    size_t Bytes() const;
  };
  static Sounds Read(const std::string& dir, u64 stamp);
  static Sounds MakeOwn();
  void Collect(const State& state);

  static constexpr int kRate = 48000;
  audio::Mixer mixer_{kRate};
  std::unordered_map<std::string, Sounds> read_;  // by the style's folder
  const Sounds own_ = MakeOwn();                  // of the look without a style
  std::string reading_;                           // the folder being read, if any
  std::future<Sounds> reader_;
  std::string heard_;  // the style whose sounds are used, and its stamp
  u64 heardStamp_ = 0;
  std::vector<std::shared_ptr<const Sound>> ticks_;  // from low to high, once there was a vote
  std::shared_ptr<const Sound> stop_;
  bool paused_ = false;
  std::unique_ptr<platform::AudioOutput> output_;  // closed before the mixer goes
};

}  // namespace ssx::app
