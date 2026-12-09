#pragma once

#include <vector>

namespace ssx::games::ssx3 {

// SSX 3's own on/off options, shown on the launcher's Settings > Games page. A stand-in for
// the per-game settings the host API will carry: the launcher stores the values, and the
// game reads them once it can run.
struct Option {
  const char* key;    // stored as game.ssx3.<key>
  const char* label;
  bool defaultValue;
};
const std::vector<Option>& Options();

}  // namespace ssx::games::ssx3
