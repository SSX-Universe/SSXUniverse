#pragma once

// EA's bitmap fonts (*.SFN), as SSX 3 and SSX Tricky keep them, for the launcher styles their importers make. The
// layout is tFontFile and tGlyph in both decomps' render/font.h.
#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::games::common {

struct EaGlyph {
  u32 code = 0;        // the character
  u32 x = 0, y = 0;    // its box on the sheet
  u32 w = 0, h = 0;
  int xOffset = 0;     // where the box is drawn from the pen
  int yOffset = 0;
  int advance = 0;     // how far the pen moves on
};

// The letters as a sheet (white, coverage in alpha) and where each one is on it. False if the file can't be read;
// letters whose box leaves the sheet are left out.
bool ReadEaFont(std::span<const u8> sfn, Image& sheet, std::vector<EaGlyph>& glyphs);

// The letters `factor` times as large, each enlarged from its own box alone (so neighbours never bleed in) and
// smoothed, with their edges kept sharp: low-resolution fonts drawn large stay crisp. Boxes, offsets and advances are
// scaled to match. Without `sharp` they are only drawn larger, as a screen would show them, and lie in the same places.
// With `outlines`, the font made of them when the game was installed (vector_font.h), sharp letters are drawn from that where it
// has them.
void EnlargeFont(Image& sheet, std::vector<EaGlyph>& glyphs, int factor, bool sharp = true, std::span<const u8> outlines = {});

// The launcher style's lines for the letters ("glyph = ...", ssx/launcher/style.h).
std::string StyleGlyphLines(std::span<const EaGlyph> glyphs);

}  // namespace ssx::games::common
