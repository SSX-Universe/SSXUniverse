#include "game/font_letters.h"

#include <algorithm>
#include <cmath>

#include "render/font.h"

namespace port {
namespace {

// Catmull-Rom.
float cubic_weight(float d)
{
    d = std::fabs(d);
    if (d < 1.0f) return (1.5f * d - 2.5f) * d * d + 1.0f;
    if (d < 2.0f) return ((-0.5f * d + 2.5f) * d - 4.0f) * d + 2.0f;
    return 0.0f;
}

} // namespace

std::vector<char> enlarge_letters(const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs)
{
    constexpr int s = kLetterScale;
    std::vector<char> out((size_t)width * s * height * s, 0);
    // The four weights of a step are the same for every pixel of the sheet.
    float weights[s][4];
    int first[s]; // the first pixel they are for, counted from the one enlarged
    for (int i = 0; i < s; i++) {
        const float f = (i + 0.5f) / s - 0.5f;
        first[i] = (int)std::floor(f) - 1;
        for (int k = 0; k < 4; k++) weights[i][k] = cubic_weight(f - (first[i] + k));
    }
    for (int n = 0; n < numGlyphs; n++) {
        const tGlyph& g = glyphs[n];
        if (g.u + g.width > width || g.v + g.height > height) continue;
        const auto at = [&](int x, int y) -> float { // outside its own box is clear, so that neighbours don't bleed in
            if (x < 0 || y < 0 || x >= g.width || y >= g.height) return 0.0f;
            return sheet[(size_t)(g.v + y) * width + g.u + x] / 15.0f;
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
                out[((size_t)g.v * s + ty) * width * s + g.u * s + tx] = (char)(unsigned char)std::lround(a * 255.0f);
            }
        }
    }
    return out;
}

} // namespace port
