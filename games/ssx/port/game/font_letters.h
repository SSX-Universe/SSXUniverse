// Sharper letters: larger sheets for each of the game's fonts, which Settings > Games' Fonts picks from
// (games/common/port/font_letters.h).
#pragma once

#include <vector>

#include "core/sys_alloc.h"

struct tGlyph;

namespace port {

// The font file that the calling thread is loading, whose outlines the next sheets are made from. Kept by its address.
void letters_from(const char* file);

struct LetterSheet {
    raw_vector<char> pixels; // 0 to 255 a pixel; with none, there are no outlines of this font
    int scale = 0;           // how many times as large as the game's
};

// From the game's sheet (width x height, a value of 0 to 15 a pixel for how solid it is): its letters enlarged, or drawn from
// their outlines.
LetterSheet scaled_letters(const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs);
LetterSheet outlined_letters(const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs);

// The sheet to draw with now.
int letters_texture(int original, int scaled, int outlined);

} // namespace port
