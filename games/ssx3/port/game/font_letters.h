// Sharper letters: a second, larger sheet for each of the game's fonts, which Settings > Games' "Sharpen fonts" picks.
#pragma once

struct tGlyph;

namespace port {

// Makes the sheet from a font's 4-bit one (two pixels a byte, the even one low; width x height) and adds it to the
// graphics manager. Returns its texture, or -1, and in *data its pixels and palette, on the port's own heap: they are
// kept until remove_letters.
int add_letters(const char* name, const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs, void** data);
void remove_letters(int texture, void* data);

// The sheet to draw with now.
int letters_texture(int original, int sharp);

} // namespace port
