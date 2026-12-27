// Sharper letters: larger sheets for each of the game's fonts, which Settings > Games' Fonts picks from
// (games/common/port/font_letters.h).
#pragma once

struct tGlyph;

namespace port {

// The font file that the calling thread is loading, whose outlines the next sheets are made from. Kept by its address.
void letters_from(const char* file);

// A font's larger sheets: their textures, or -1, and their pixels and palettes, on the port's own heap.
struct LetterSheets {
    int scaled = -1, outlined = -1;
    void* scaledData = nullptr;
    void* outlinedData = nullptr;
};

// Makes them from the font's 4-bit one (two pixels a byte, the even one low; width x height) and adds them to the graphics
// manager. They are kept until remove_letters.
void add_letters(const char* name, const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs, LetterSheets* out);
void remove_letters(LetterSheets* sheets);

// The sheet to draw with now.
int letters_texture(int original, const LetterSheets& sheets);

} // namespace port
