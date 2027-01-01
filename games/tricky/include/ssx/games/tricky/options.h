#pragma once

#include <vector>

namespace ssx::games::tricky {

// SSX Tricky's own options, shown on the launcher's Settings > Games page (as SSX 3's, games/ssx3's options.h). The
// launcher stores the values and passes them to the game's module, which reads them as it uses them.
struct OptionChoice {
  const char* id;
  const char* label;
};
struct Option {
  const char* key;    // stored as game.tricky.<key>
  const char* label;
  bool defaultValue;                  // on/off options
  std::vector<OptionChoice> choices;  // non-empty: a choice instead of on/off
  const char* defaultChoice = "";
  const char* category = "";          // the heading it is listed under
  const char* about = "";             // what it does, shown while it is chosen; keys say it in their label
  // Not empty: a key of the keyboard (defaultChoice names it) that stands for this input of a controller.
  const char* input = "";
  bool controls = false;  // listed on Settings > Controls instead, as every key is
  // The choice of how the controls are laid out for player 1 or 2. The launcher adds Custom to it, the player's own buttons,
  // and gives the game the layout those are built on.
  int layoutOf = 0;
  std::vector<OptionChoice> labels = {};  // of an input: what it does under another layout, by the layout's id
  int least = 0, most = 0;  // with a `most`: a slider in percent between these two, defaultChoice at first
};
const std::vector<Option>& Options();

}  // namespace ssx::games::tricky
