#pragma once

#include "ssx/core/math.h"
#include "ssx/rhi/types.h"

#include <string>

namespace ssx::app {

// Writes a captured frame as a PNG. Returns false on failure.
bool WritePng(const std::string& path, const rhi::ImageData& image);

// Keeps the part of a captured frame that shows a game (`area`, in its pixels) as a picture of the player's: a PNG named
// after the game and the time, in `folder`. Returns its file name, or nothing on failure.
std::string SavePicture(const std::string& folder, const std::string& game, const rhi::ImageData& image, const Rect& area);

}  // namespace ssx::app
