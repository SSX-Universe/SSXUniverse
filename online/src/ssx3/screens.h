#pragma once

// The game's overlays (DATA/UI/OV.LUI), taken apart for its UI code (game/ui), which trusts what it is given: everything
// is checked here first.
#include "ssx/core/types.h"

#include "fe/hudworld.h"

#include <span>

namespace ssx::online::ssx3 {

// Puts those of `names` (by their hash) that are in the file and sound into the engine, with the file's animations.
// False if one isn't.
bool ReadScreens(std::span<const u8> file, std::span<const char* const> names, game::cUIEngine& out);

}  // namespace ssx::online::ssx3
