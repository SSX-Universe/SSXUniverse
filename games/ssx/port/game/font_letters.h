// Sharper letters: the game's fonts are drawn from sheets of 128 or 256 pixels, soft on today's screens.
#pragma once

#include <vector>

struct tGlyph;

namespace port {

// How many times larger the sheets are made. Letters are about 16 pixels high for a screen of 480 lines, so this is
// about one for one at 1920 lines.
constexpr int kLetterScale = 4;

// The sheet (width x height, a value of 0 to 15 a pixel for how solid it is) kLetterScale times as large, 0 to 255 a
// pixel, everything at the same place in proportion, so the glyphs' measures stay as they are. Each letter is enlarged
// from its own box alone and its edges are sharpened, as games/common's EnlargeFont does for the launcher.
std::vector<char> enlarge_letters(const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs);

} // namespace port
