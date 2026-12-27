#include "ssx/games/common/ea_font.h"

#include "../port/letter_outlines.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::games::common {

// The version at 0x08, the number of glyphs at 0x0A, the offsets of the glyph table at 0x14 and of the sheet at 0x1C (little
// endian); 12 bytes a glyph (fonts before version 200, as SSX (2000)'s, pack them to 11); the sheet has a 16-byte header
// with its size at 4, then 4 bits a pixel, the left one in the low half, from clear to solid.
bool ReadEaFont(std::span<const u8> sfn, Image& sheet, std::vector<EaGlyph>& glyphs) {
  const auto u16At = [&](size_t i) { return static_cast<u32>(sfn[i] | (sfn[i + 1] << 8)); };
  const auto u32At = [&](size_t i) { return u16At(i) | (u16At(i + 2) << 16); };
  if (sfn.size() < 0x20) return false;
  const u32 count = u16At(0x0A);
  const size_t stride = u16At(0x08) < 200 ? 11 : 12;
  const size_t table = u32At(0x14), shape = u32At(0x1C);
  if (count == 0 || count > 4096 || table > sfn.size() || sfn.size() - table < count * stride || shape > sfn.size() ||
      sfn.size() - shape < 16) {
    return false;
  }
  const u32 width = u16At(shape + 4), height = u16At(shape + 6);
  if (width == 0 || height == 0 || width > 4096 || height > 4096 ||
      sfn.size() - shape - 16 < static_cast<size_t>(width) * height / 2) {
    return false;
  }
  sheet.width = width;
  sheet.height = height;
  sheet.rgba.assign(static_cast<size_t>(width) * height * 4, 255);
  for (size_t i = 0; i < static_cast<size_t>(width) * height; ++i) {
    const u8 pair = i / 2 < sfn.size() - shape - 16 ? sfn[shape + 16 + i / 2] : 0;
    sheet.rgba[i * 4 + 3] = static_cast<u8>(((i & 1) ? pair >> 4 : pair & 15) * 17);
  }
  glyphs.clear();
  for (u32 i = 0; i < count; ++i) {
    const size_t g = table + i * stride;
    EaGlyph glyph;
    glyph.code = u16At(g);
    glyph.w = sfn[g + 2];
    glyph.h = sfn[g + 3];
    glyph.x = u16At(g + 4);
    glyph.y = u16At(g + 6);
    glyph.advance = static_cast<i8>(sfn[g + 8]);
    glyph.xOffset = static_cast<i8>(sfn[g + 9]);
    glyph.yOffset = static_cast<i8>(sfn[g + 10]);
    if (glyph.x + glyph.w > width || glyph.y + glyph.h > height) continue;
    glyphs.push_back(glyph);
  }
  return !glyphs.empty();
}

namespace {

// Catmull-Rom weights, for a smooth enlargement that keeps the strokes' weight.
float CubicWeight(float t) {
  t = std::fabs(t);
  if (t < 1.0f) return 1.5f * t * t * t - 2.5f * t * t + 1.0f;
  if (t < 2.0f) return -0.5f * t * t * t + 2.5f * t * t - 4.0f * t + 2.0f;
  return 0.0f;
}

}  // namespace

void EnlargeFont(Image& sheet, std::vector<EaGlyph>& glyphs, int factor, bool sharp, std::span<const u8> outlines) {
  if (factor < 2 || sheet.Empty() || glyphs.empty()) return;
  // Clear pixels round each letter on the new sheet, for filtering; in proportion, so that a letter is in the same place of
  // every such sheet.
  const u32 kPad = std::max(static_cast<u32>(factor) / 2, 1u);
  // Letters in rows on a sheet of about the same shape as the old one.
  const u32 rowWidth = std::max<u32>(sheet.width * factor, 64);
  std::vector<std::pair<u32, u32>> places(glyphs.size());
  u32 x = 0, y = 0, rowHeight = 0, width = 0;
  for (size_t i = 0; i < glyphs.size(); ++i) {
    const u32 w = glyphs[i].w * factor + kPad * 2, h = glyphs[i].h * factor + kPad * 2;
    if (x > 0 && x + w > rowWidth) {
      x = 0;
      y += rowHeight;
      rowHeight = 0;
    }
    places[i] = {x, y};
    x += w;
    width = std::max(width, x);
    rowHeight = std::max(rowHeight, h);
  }
  Image out;
  out.width = std::max<u32>(width, 1);
  out.height = std::max<u32>(y + rowHeight, 1);
  out.rgba.assign(static_cast<size_t>(out.width) * out.height * 4, 255);
  for (size_t p = 3; p < out.rgba.size(); p += 4) out.rgba[p] = 0;
  const auto coverage = [&](const EaGlyph& g, int sx, int sy) -> float {
    if (sx < 0 || sy < 0 || sx >= static_cast<int>(g.w) || sy >= static_cast<int>(g.h)) return 0.0f;  // only its own box
    return sheet.rgba[(static_cast<size_t>(g.y + sy) * sheet.width + g.x + sx) * 4 + 3] / 255.0f;
  };
  const auto weight = [sharp](float t) { return sharp ? CubicWeight(t) : std::max(1.0f - std::fabs(t), 0.0f); };
  const ssx_letters::LetterOutlines traced(outlines.data(), sharp ? outlines.size() : 0);
  std::vector<u8> letter;
  for (size_t i = 0; i < glyphs.size(); ++i) {
    EaGlyph& g = glyphs[i];
    const u32 ox = places[i].first + kPad, oy = places[i].second + kPad;
    const u32 wide = g.w * factor, high = g.h * factor;
    letter.assign(static_cast<size_t>(wide) * high, 0);
    const bool drawn = traced.draw(static_cast<int>(g.code), static_cast<int>(g.w), static_cast<int>(g.h), g.xOffset, g.yOffset, factor, letter.data(), wide);
    for (size_t p = 0; drawn && p < letter.size(); ++p) out.rgba[((oy + p / wide) * out.width + ox + p % wide) * 4 + 3] = letter[p];
    for (u32 ty = 0; !drawn && ty < high; ++ty) {
      for (u32 tx = 0; tx < g.w * factor; ++tx) {
        // The middle of this pixel in the old letter's pixels.
        const float fx = (tx + 0.5f) / factor - 0.5f, fy = (ty + 0.5f) / factor - 0.5f;
        const int bx = static_cast<int>(std::floor(fx)), by = static_cast<int>(std::floor(fy));
        float sum = 0.0f, weights = 0.0f;
        for (int j = -1; j <= 2; ++j) {
          const float wy = weight(fy - (by + j));
          for (int k = -1; k <= 2; ++k) {
            const float w = wy * weight(fx - (bx + k));
            sum += w * coverage(g, bx + k, by + j);
            weights += w;
          }
        }
        float a = weights > 0.0f ? sum / weights : 0.0f;
        // Sharpen the edge: what is mostly ink becomes solid and what is mostly clear clear, with a short, smooth
        // ramp between, a pixel or two wide at the new size.
        if (sharp) {
          a = std::clamp((a - 0.3f) / 0.4f, 0.0f, 1.0f);
          a = a * a * (3.0f - 2.0f * a);
        }
        out.rgba[(static_cast<size_t>(oy + ty) * out.width + ox + tx) * 4 + 3] = static_cast<u8>(std::lround(a * 255.0f));
      }
    }
    g.x = ox;
    g.y = oy;
    g.w *= factor;
    g.h *= factor;
    g.xOffset *= factor;
    g.yOffset *= factor;
    g.advance *= factor;
  }
  sheet = std::move(out);
}

std::string StyleGlyphLines(std::span<const EaGlyph> glyphs) {
  std::string lines;
  for (const EaGlyph& g : glyphs) {
    lines += std::format("    <glyph code=\"{}\" x=\"{}\" y=\"{}\" w=\"{}\" h=\"{}\" dx=\"{}\" dy=\"{}\" advance=\"{}\"/>\n", g.code, g.x, g.y, g.w, g.h, g.xOffset, g.yOffset, g.advance);
  }
  return lines;
}

}  // namespace ssx::games::common
