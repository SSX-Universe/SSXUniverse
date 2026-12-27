#pragma once

#include "ssx/core/image.h"

#include <string>
#include <vector>

namespace ssx::online::ssx1 {

// The pictures of its effects, by the numbers that riders and scripts use (visualfx/fxloader.cpp).
inline constexpr const char* kParticleTextures[34] = {"part", "snfl", "clod", "spry", "halo", "brk1", "brk2", "brk3", "ndl1", "ndl2", "swd1", "swd2", "swp1", "swp2", "cnf1", "cnf2", "blb1",
                                                      "blb2", "str1", "str2", "str3", "nois", "strk", "tral", "ex06", "ex07", "ex08", "ex09", "lens", "blnk", "mip1", "mip1", "mip2", "beam"};

// The game draws a rider's shape in 0.3 of its 128 into a picture that is then taken off the ground's (cPlayerShadow).
inline constexpr float kRiderShadow = 38.0f / 255.0f;
// m. The game has nothing of the kind, and its boards can sink into snow that bends, which bares the trail they lie on;
// SSX Tricky, which grew out of it, moves its riders this much nearer (cBoarderHandler::render).
inline constexpr float kRidersNearer = 0.3502286f;

// What riders throw up is drawn with (RiderSpray's pictures), by the game's numbers (cEffectsLoader::Textures). One that is
// missing is empty.
std::vector<Image> ThrownPictures(const std::string& filesDir);

}  // namespace ssx::online::ssx1
