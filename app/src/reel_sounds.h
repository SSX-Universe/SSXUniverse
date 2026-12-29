#pragma once

#include "ssx/core/sound.h"

namespace ssx::app {

// What is heard of the reels that show a party's vote (launcher::VoteReveal). Worked out here, not recorded, so that they sound
// the same in every launcher style, whether it brings sounds or not. `pitch`: 1 for the lowest.
Sound MakeReelTick(float pitch);
Sound MakeReelStop();

}  // namespace ssx::app
