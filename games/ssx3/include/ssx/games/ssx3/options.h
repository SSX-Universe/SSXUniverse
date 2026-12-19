#pragma once

#include <vector>

namespace ssx::games::ssx3 {

// SSX 3's own options, shown on the launcher's Settings > Games page. A stand-in for the
// per-game settings the host API will carry: the launcher stores the values, and the game
// reads them once it can run. Each one may change how the game looks or loads, never how it
// plays (ADR 0004); the exceptions are race_riders, no_ai_restrictions and mirror_mode, asked for by the
// project owner.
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
};
const std::vector<Option>& Options();

}  // namespace ssx::games::ssx3
