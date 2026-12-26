// Sharper letters, for the ports of the PS2 games: their fonts are drawn from sheets of 128 to 512 pixels, soft on
// today's screens. Each letter is enlarged from its own box alone and its edges are sharpened, as games/common's
// EnlargeFont does for the launcher.
//
// Glyph is the game's own glyph (width, height, u and v). Header only, as the games are built apart from each other.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace port {

// How many times larger the sheets are made. Letters are about 16 pixels high for a screen of 480 lines, so this is
// about one for one at 1920 lines.
constexpr int kLetterScale = 4;

// Catmull-Rom.
inline float letter_weight(float d)
{
    d = std::fabs(d);
    if (d < 1.0f) return (1.5f * d - 2.5f) * d * d + 1.0f;
    if (d < 2.0f) return ((-0.5f * d + 2.5f) * d - 4.0f) * d + 2.0f;
    return 0.0f;
}

// Writes the sheet (width x height; level(x, y) says how solid a pixel is, 0 to 1) kLetterScale times as large to out,
// 0 to 255 a pixel, everything at the same place in proportion, so the glyphs' measures stay as they are. Out starts
// cleared: what is outside the letters isn't written.
template <class Glyph, class Level>
void enlarge_letters(unsigned char* out, int width, int height, const Glyph* glyphs, int numGlyphs, Level level)
{
    constexpr int s = kLetterScale;
    // The four weights of a step are the same for every pixel of the sheet.
    float weights[s][4];
    int first[s]; // the first pixel they are for, counted from the one enlarged
    for (int i = 0; i < s; i++) {
        const float f = (i + 0.5f) / s - 0.5f;
        first[i] = (int)std::floor(f) - 1;
        for (int k = 0; k < 4; k++) weights[i][k] = letter_weight(f - (first[i] + k));
    }
    for (int n = 0; n < numGlyphs; n++) {
        const Glyph& g = glyphs[n];
        if (g.u + g.width > width || g.v + g.height > height) continue;
        const auto at = [&](int x, int y) -> float { // outside its own box is clear, so that neighbours don't bleed in
            if (x < 0 || y < 0 || x >= g.width || y >= g.height) return 0.0f;
            return level(g.u + x, g.v + y);
        };
        for (int ty = 0; ty < g.height * s; ty++) {
            for (int tx = 0; tx < g.width * s; tx++) {
                const int x = tx / s + first[tx % s], y = ty / s + first[ty % s];
                float a = 0.0f;
                for (int j = 0; j < 4; j++)
                    for (int k = 0; k < 4; k++) a += weights[ty % s][j] * weights[tx % s][k] * at(x + k, y + j);
                // Mostly ink becomes solid and mostly clear clear, with a short, smooth ramp between.
                a = std::clamp((a - 0.3f) / 0.4f, 0.0f, 1.0f);
                a = a * a * (3.0f - 2.0f * a);
                out[((size_t)g.v * s + ty) * width * s + g.u * s + tx] = (unsigned char)std::lround(a * 255.0f);
            }
        }
    }
}

} // namespace port
