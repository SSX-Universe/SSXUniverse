#pragma once

// Install-time changes to SSX 3's UI layouts (DATA/UI/*.LUI), so that the menus suit pictures wider than 4:3
// and the main menu leaves out Online.
//
// The layouts are 640x480. Each element can say what it does with the space beside that screen: its anchor, read by
// the game's UI code (games/ssx3/port/include/ps2/ui.h, the same values). At 4:3 there is no such space and every
// anchor does nothing, so one patched file suits every shape of picture.
//
// The file's layout follows the decomp's ui/uiengine.h and ui/uiscreen.h, and SSX-Library by GlitcherOG (GPL-3.0,
// third_party/SSX-Library): SSX-Library/FileHandlers/SSX3/LUIHandler.cs.
#include "ssx/core/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::ssx3 {

enum class LuiAnchor : u32 {
  None = 0,
  Left = 1,     // moves out to the picture's left edge
  Right = 2,    // and to the right edge
  Stretch = 3,  // vector shapes: the left half's corners go left and the right half's right; icons: both sides
  Spread = 4,   // moves as if the screen were as wide as the picture, keeping its size
  Edges = 5,    // vector shapes: corners past a side of the screen go to that side of the picture
  Inside = 6,   // stays, and isn't drawn while beside the screen: the game parks it there to hide it
};

// The hash the files store names as (bx/hashname.cpp, GetHashValue32).
u32 LuiHash(std::string_view name);

// Sets the anchors of every screen in a .lui file, and takes Online off the main menu if it is in there. Returns how many elements got one, or -1 (with `error`) if the
// file is not understood; `file` is then unchanged.
int AnchorLui(std::vector<u8>& file, std::string* error = nullptr);

}  // namespace ssx::games::ssx3
