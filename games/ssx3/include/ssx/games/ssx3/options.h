#pragma once

#include <vector>

namespace ssx::games::ssx3 {

// SSX 3's own options, shown on the launcher's Settings > Games page. A stand-in for the
// per-game settings the host API will carry: the launcher stores the values, and the game
// reads them once it can run. Each one may change how the game looks or loads, never how it
// plays (ADR 0004); the exceptions are race_riders, no_ai_restrictions, mirror_mode and the racer_ and racers_ ones, asked
// for by the project owner.
struct OptionChoice {
  const char* id;
  const char* label;
};
struct Option {
  const char* key;    // stored as game.ssx3.<key>
  const char* label;
  bool defaultValue;                  // on/off options
  std::vector<OptionChoice> choices;  // non-empty: a choice instead of on/off
  const char* defaultChoice = "";
  const char* category = "";          // the heading it is listed under
  const char* about = "";             // what it does, shown while it is chosen; keys say it in their label
  // Not empty: a key of the keyboard (defaultChoice names it, as platform::KeyId does) that stands for this input of a
  // controller, one of the names of app::PadTracker::SetKeys.
  const char* input = "";
  bool controls = false;  // listed on Settings > Controls instead, as every key is
  // The choice of how the controls are laid out for player 1 or 2. The launcher adds Custom to it, the player's own buttons,
  // and gives the game the layout those are built on.
  int layoutOf = 0;
  std::vector<OptionChoice> labels = {};  // of an input: what it does under another layout, by the layout's id
  int least = 0, most = 0;  // with a `most`: a slider in percent between these two, defaultChoice at first
};
const std::vector<Option>& Options();

}  // namespace ssx::games::ssx3
