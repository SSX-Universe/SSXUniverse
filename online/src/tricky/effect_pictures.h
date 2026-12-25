#pragma once

#include "ssx/core/image.h"

#include <string>
#include <vector>

namespace ssx::online::tricky {

// The game draws a rider's shape in 0.3 of its 128 into a picture that is then taken off the ground's (cPlayerShadow).
inline constexpr float kRiderShadow = 38.0f / 255.0f;

inline constexpr float kRidersNearer = 0.3502286f;  // m: cBoarderHandler::render

// What riders throw up is drawn with (RiderSpray's pictures), by the game's numbers (cEffectsLoader::Textures). One that is
// missing is empty.
std::vector<Image> ThrownPictures(const std::string& filesDir);

}  // namespace ssx::online::tricky
