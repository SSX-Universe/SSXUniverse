#pragma once

// Choosing riders' ubers, as the game's uber trick screen does (cFEStateUberTrick).
#include "animations.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

// The grabs that have any, in the order of the screen.
const std::vector<int>& UberGrabs();
std::string GrabName(int grab);
struct UberName {
  int variant = 0;
  std::string name;
};
// Those to choose from for a grab.
std::vector<UberName> UbersFor(int grab);
// The one a rider (the game's number) has for a grab.
int ChosenUber(int rider, const UberChoices& choices, int grab);
// Whether there is such a choice.
bool IsUber(int grab, int variant);

// They are kept at the end of the outfit's text: "~0.3~4.7". Takes them off it; what makes no sense is left out.
UberChoices TakeUbers(std::string_view& outfit);
std::string UbersText(const UberChoices& choices);

}  // namespace ssx::online::ssx3
