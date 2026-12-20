#pragma once

// What a race in SSX 3 sounds like, from the player's install: the board on whatever is under it, wind, crashes, boost,
// what points and ubers sound like, the rider's grunts and the songs. What is played when, and how loud, is the game's own
// code (game/sound); this reads its recordings, tells it of the ride and plays what it asks for.
//
// Not here yet: crowds, sounds of the place and its machines, hitting things with a sound of their own, the announcer and
// what riders say, and loops in long jumps.
#include "ssx/online/sounds.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::online::ssx3 {

std::unique_ptr<online::RideSounds> MakeSounds(const std::string& filesDir, std::string_view courseId, std::string_view characterId, const online::CourseDetails* details,
                                              std::string* error);

}  // namespace ssx::online::ssx3
