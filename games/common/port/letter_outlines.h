// The letters of a font made when its game was installed (vector_font.h), drawn in place of those on the game's own sheet.
// Header only, as the games are built apart from each other. 64 of the font's
// units are a pixel of the sheet.
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push, 0)
#elif defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../../third_party/stb/stb_truetype.h"
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#elif defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace ssx_letters {

class LetterOutlines {
public:
    // Reads from `ttf` for as long as it is used. With nothing, or no font, it has no letters.
    LetterOutlines(const unsigned char* ttf, size_t size)
    {
        if (size < 12 || !stbtt_InitFont(&m_font, ttf, 0)) return;
        int descent, gap;
        stbtt_GetFontVMetrics(&m_font, &m_ascent, &descent, &gap);
        m_good = m_ascent > descent;
    }

    // Draws a letter `scale` times as large into its box (width x height of the sheet's pixels, at xoffset, yoffset from the
    // pen and the top of the line), a byte a pixel, `stride` bytes a row, on top of what is clear. False if it isn't here.
    bool draw(int code, int width, int height, int xoffset, int yoffset, int scale, unsigned char* out, size_t stride) const
    {
        const int glyph = m_good ? stbtt_FindGlyphIndex(&m_font, code) : 0;
        if (glyph == 0) return false;
        const float size = scale / 64.0f; // vector_font.cpp's kUnits
        int x0, y0, x1, y1;
        stbtt_GetGlyphBitmapBox(&m_font, glyph, size, size, &x0, &y0, &x1, &y1);
        const int w = x1 - x0, h = y1 - y0;
        if (w <= 0 || h <= 0) return true; // a space
        std::vector<unsigned char> letter((size_t)w * h);
        stbtt_MakeGlyphBitmap(&m_font, letter.data(), w, h, w, size, size, glyph);
        const int left = x0 - xoffset * scale, top = y0 + (m_ascent / 64 - yoffset) * scale;
        for (int y = std::max(0, -top); y < std::min(h, height * scale - top); y++) {
            const int from = std::max(0, -left), to = std::min(w, width * scale - left);
            if (from < to) std::copy_n(&letter[(size_t)y * w + from], to - from, out + (size_t)(y + top) * stride + left + from);
        }
        return true;
    }

private:
    stbtt_fontinfo m_font{};
    int m_ascent = 0; // in the font's units, 64 to a pixel of the sheet
    bool m_good = false;
};

} // namespace ssx_letters
