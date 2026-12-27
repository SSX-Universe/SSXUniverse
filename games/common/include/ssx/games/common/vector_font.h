#pragma once

// Real fonts made of the games' bitmap ones when a game is installed: every letter of a .SFN (ea_font.h) is traced
// (letter_trace.h) from the player's own disc, and the outlines are written as a TrueType font beside it. The games, SSX
// Online and the launcher styles draw their letters from those, as large as they need them (port/letter_outlines.h).
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::common {

// The font as a .ttf, named `name`; empty if the .SFN can't be read. `ways` says which letters are best traced in which
// way (TraceLetter's), picked by eye: "A:12 B:3". The others are traced by themselves. What is too large to be a letter, such
// as a button's picture, is left out, and so
// is what is hardly ink at all and any character after `last`.
std::vector<u8> MakeVectorFont(std::span<const u8> sfn, std::string_view name, std::string_view ways = {}, u32 last = 0xFFFE);

struct FontToTrace {
  const char* file;  // in the unpacked files, without its ending: "DATA/FONTS/TITLE"
  const char* ways;
  u32 last = 0xFFFE;
};

// Writes <file>.TTF beside <file>.SFN for each, in the unpacked files in `dir`. One that can't be made is logged and left out:
// its letters are then enlarged as they are.
void WriteVectorFonts(const std::string& dir, std::span<const FontToTrace> fonts);

// Where the font made of an .SFN is: its path with the other ending.
std::string VectorFontPath(std::string_view sfnPath);

}  // namespace ssx::games::common
