// Sharper letters, for the ports of the PS2 games: their fonts are drawn from sheets of 128 to 512 pixels, soft on
// today's screens. The Fonts option (Settings > Games) shows them as they are on the disc (Original), each letter enlarged
// from its own box alone with its edges sharpened, as games/common's EnlargeFont does for the launcher (Scaled), or drawn
// from the outlines traced when the game was installed (Vectorized, vector_font.h).
//
// Glyph is the game's own glyph (code, width, height, u, v, xoffset and yoffset). Header only, as the games are built apart
// from each other. Sheets come out `scale` times as large, 0 to 255 a pixel, everything at the same place in proportion, so
// the glyphs' measures stay as they are; they start cleared, as what is outside the letters isn't written.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>

#include "letter_outlines.h"

namespace port {

// How many times larger the sheets of scaled letters are made. Letters are about 16 pixels high for a screen of 480 lines, so
// this is about one for one at 1920 lines.
constexpr int kLetterScale = 4;

// That of outlined ones, which have more to show where the game is drawn finer (render_scale, the host's). The widest sheets
// have larger letters to begin with.
inline int outline_scale(int width, int render_scale)
{
    return width <= 256 && render_scale > 3 ? 8 : 4;
}

// Catmull-Rom.
inline float letter_weight(float d)
{
    d = std::fabs(d);
    if (d < 1.0f) return (1.5f * d - 2.5f) * d * d + 1.0f;
    if (d < 2.0f) return ((-0.5f * d + 2.5f) * d - 4.0f) * d + 2.0f;
    return 0.0f;
}

// One letter, enlarged and sharpened; level(x, y) says how solid a pixel of the sheet is, 0 to 1.
template <class Glyph, class Level>
void enlarge_letter(unsigned char* out, int width, const Glyph& g, int s, Level level)
{
    const auto at = [&](int x, int y) -> float { // outside its own box is clear, so that neighbours don't bleed in
        if (x < 0 || y < 0 || x >= g.width || y >= g.height) return 0.0f;
        return level(g.u + x, g.v + y);
    };
    for (int ty = 0; ty < g.height * s; ty++) {
        const float fy = (ty + 0.5f) / s - 0.5f;
        const int y = (int)std::floor(fy) - 1;
        for (int tx = 0; tx < g.width * s; tx++) {
            const float fx = (tx + 0.5f) / s - 0.5f;
            const int x = (int)std::floor(fx) - 1;
            float a = 0.0f;
            for (int j = 0; j < 4; j++) {
                const float down = letter_weight(fy - (y + j));
                for (int k = 0; k < 4; k++) a += down * letter_weight(fx - (x + k)) * at(x + k, y + j);
            }
            // Mostly ink becomes solid and mostly clear clear, with a short, smooth ramp between.
            a = std::clamp((a - 0.3f) / 0.4f, 0.0f, 1.0f);
            a = a * a * (3.0f - 2.0f * a);
            out[((size_t)g.v * s + ty) * width * s + g.u * s + tx] = (unsigned char)std::lround(a * 255.0f);
        }
    }
}

// The whole sheet (width x height). Letters that `outlines` has are drawn from them, the others enlarged.
template <class Glyph, class Level>
void enlarge_letters(unsigned char* out, int width, int height, const Glyph* glyphs, int numGlyphs, int scale, Level level,
                     const ssx_letters::LetterOutlines* outlines = nullptr)
{
    for (int n = 0; n < numGlyphs; n++) {
        const Glyph& g = glyphs[n];
        if (g.u + g.width > width || g.v + g.height > height) continue;
        unsigned char* const box = out + ((size_t)g.v * scale * width + g.u) * scale;
        if (outlines && outlines->draw(g.code, g.width, g.height, g.xoffset, g.yoffset, scale, box, (size_t)width * scale)) continue;
        enlarge_letter(out, width, g, scale, level);
    }
}

// Where the outlines of a font are: "data/fonts/title.ttf" for "data/fonts/title.sfn".
inline std::string outlines_path(const char* font)
{
    std::string path = font ? font : "";
    if (path.size() > 4) path.replace(path.size() - 4, 4, ".ttf");
    return path;
}

// Which of a font's three sheets to draw with, by the Fonts option's value ("" for its default).
inline int letters_sheet(const char* fonts, int original, int scaled, int outlined)
{
    if (std::strcmp(fonts, "original") == 0) return original;
    return std::strcmp(fonts, "scaled") == 0 ? scaled : outlined;
}

} // namespace port
