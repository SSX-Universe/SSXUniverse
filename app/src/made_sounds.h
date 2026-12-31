#pragma once

#include "ssx/core/sound.h"
#include "ssx/ui/context.h"

namespace ssx::app {

// Sounds that are worked out here, not recorded.

// What is heard of the reels that show a party's vote (launcher::VoteReveal): the same in every launcher style, whether it brings sounds or not. `pitch`: 1 for the lowest.
Sound MakeReelTick(float pitch);
Sound MakeReelStop();

// The menus' sounds in the launcher's own look, which has no files. Empty for Cue::None.
Sound MakeMenuSound(ui::Cue cue);

}  // namespace ssx::app
