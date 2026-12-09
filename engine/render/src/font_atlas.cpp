#include "ssx/render/font_atlas.h"

#include "ssx/core/assert.h"
#include "ssx/core/log.h"
#include "ssx/render/utf8.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace ssx::render {

struct FontAtlas::FontData {
  std::string name;
  std::vector<u8> bytes;
  stbtt_fontinfo info{};
};

FontAtlas::FontAtlas(rhi::Device& device, u32 size)
    : device_(device), size_(size), packer_(size, size), pixels_(static_cast<size_t>(size) * size, 0) {
  texture_ = device_.CreateTexture({.width = size_, .height = size_, .format = rhi::Format::R8_Unorm, .debugName = "font atlas"});
  // Start from a defined (all zero) image so bilinear filtering never reads garbage.
  device_.UpdateTexture(texture_, {0, 0, size_, size_}, pixels_.data(), pixels_.size());
}

FontAtlas::~FontAtlas() {
  if (texture_.IsValid()) device_.DestroyTexture(texture_);
}

FontId FontAtlas::AddFont(std::string name, std::vector<u8> ttfBytes) {
  if (fonts_.size() >= 255) return kInvalidFont;
  auto data = std::make_unique<FontData>();
  data->name = std::move(name);
  data->bytes = std::move(ttfBytes);
  const int offset = stbtt_GetFontOffsetForIndex(data->bytes.data(), 0);
  if (offset < 0 || !stbtt_InitFont(&data->info, data->bytes.data(), offset)) {
    log::Error("Failed to parse font '{}'", data->name);
    return kInvalidFont;
  }
  fonts_.push_back(std::move(data));
  return static_cast<FontId>(fonts_.size() - 1);
}

const GlyphInfo* FontAtlas::GetGlyph(FontId font, float pixelSize, char32_t codepoint) {
  if (font >= fonts_.size()) return nullptr;
  const int px = std::max(1, static_cast<int>(std::lround(pixelSize)));
  const u64 key = MakeKey(font, px, codepoint);
  if (auto it = glyphs_.find(key); it != glyphs_.end()) return &it->second;

  FontData& fd = *fonts_[font];
  const float scale = stbtt_ScaleForPixelHeight(&fd.info, static_cast<float>(px));
  const int glyphIndex = stbtt_FindGlyphIndex(&fd.info, static_cast<int>(codepoint));

  int advance = 0, lsb = 0;
  stbtt_GetGlyphHMetrics(&fd.info, glyphIndex, &advance, &lsb);
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  stbtt_GetGlyphBitmapBox(&fd.info, glyphIndex, scale, scale, &x0, &y0, &x1, &y1);

  GlyphInfo g;
  g.advance = static_cast<float>(advance) * scale;
  const int w = x1 - x0;
  const int h = y1 - y0;
  if (w > 0 && h > 0) {
    // One pixel of padding on every side keeps bilinear sampling from bleeding between glyphs.
    u32 px0 = 0, py0 = 0;
    if (packer_.Pack(static_cast<u32>(w) + 2, static_cast<u32>(h) + 2, px0, py0)) {
      u8* dst = pixels_.data() + static_cast<size_t>(py0 + 1) * size_ + (px0 + 1);
      stbtt_MakeGlyphBitmap(&fd.info, dst, w, h, static_cast<int>(size_), scale, scale, glyphIndex);

      const u32 rx0 = px0, ry0 = py0, rx1 = px0 + static_cast<u32>(w) + 2, ry1 = py0 + static_cast<u32>(h) + 2;
      if (!dirty_) {
        dirtyX0_ = rx0;
        dirtyY0_ = ry0;
        dirtyX1_ = rx1;
        dirtyY1_ = ry1;
        dirty_ = true;
      } else {
        dirtyX0_ = std::min(dirtyX0_, rx0);
        dirtyY0_ = std::min(dirtyY0_, ry0);
        dirtyX1_ = std::max(dirtyX1_, rx1);
        dirtyY1_ = std::max(dirtyY1_, ry1);
      }

      const float inv = 1.0f / static_cast<float>(size_);
      g.u0 = static_cast<float>(px0 + 1) * inv;
      g.v0 = static_cast<float>(py0 + 1) * inv;
      g.u1 = static_cast<float>(px0 + 1 + w) * inv;
      g.v1 = static_cast<float>(py0 + 1 + h) * inv;
      g.xOffset = static_cast<float>(x0);
      g.yOffset = static_cast<float>(y0);
      g.width = static_cast<float>(w);
      g.height = static_cast<float>(h);
    } else if (!reportedFull_) {
      reportedFull_ = true;
      log::Error("Font atlas ({0}x{0}) is full; further glyphs will not render", size_);
    }
  }
  return &glyphs_.emplace(key, g).first->second;
}

float FontAtlas::Ascent(FontId font, float pixelSize) const {
  if (font >= fonts_.size()) return 0.0f;
  const stbtt_fontinfo& info = fonts_[font]->info;
  int asc = 0, desc = 0, gap = 0;
  stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
  return static_cast<float>(asc) * stbtt_ScaleForPixelHeight(&info, pixelSize);
}

float FontAtlas::Descent(FontId font, float pixelSize) const {
  if (font >= fonts_.size()) return 0.0f;
  const stbtt_fontinfo& info = fonts_[font]->info;
  int asc = 0, desc = 0, gap = 0;
  stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
  return static_cast<float>(-desc) * stbtt_ScaleForPixelHeight(&info, pixelSize);
}

float FontAtlas::CapHeight(FontId font, float pixelSize) const {
  if (font >= fonts_.size()) return 0.0f;
  const stbtt_fontinfo& info = fonts_[font]->info;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  if (!stbtt_GetCodepointBox(&info, 'H', &x0, &y0, &x1, &y1)) return pixelSize * 0.7f;
  return static_cast<float>(y1) * stbtt_ScaleForPixelHeight(&info, pixelSize);
}

float FontAtlas::MeasureWidth(FontId font, float pixelSize, std::string_view utf8) const {
  if (font >= fonts_.size()) return 0.0f;
  const stbtt_fontinfo& info = fonts_[font]->info;
  // Round to the same integer size GetGlyph uses so measured and drawn widths agree.
  const float px = static_cast<float>(std::max(1, static_cast<int>(std::lround(pixelSize))));
  const float scale = stbtt_ScaleForPixelHeight(&info, px);
  float width = 0.0f;
  size_t i = 0;
  while (i < utf8.size()) {
    const char32_t cp = DecodeUtf8(utf8, i);
    int advance = 0, lsb = 0;
    stbtt_GetCodepointHMetrics(&info, static_cast<int>(cp), &advance, &lsb);
    width += static_cast<float>(advance) * scale;
  }
  return width;
}

void FontAtlas::Flush() {
  if (!dirty_) return;
  const u32 x0 = dirtyX0_, y0 = dirtyY0_;
  const u32 w = std::min(dirtyX1_, size_) - x0;
  const u32 h = std::min(dirtyY1_, size_) - y0;
  std::vector<u8> region(static_cast<size_t>(w) * h);
  for (u32 row = 0; row < h; ++row) {
    std::memcpy(region.data() + static_cast<size_t>(row) * w, pixels_.data() + static_cast<size_t>(y0 + row) * size_ + x0, w);
  }
  device_.UpdateTexture(texture_, {x0, y0, w, h}, region.data(), region.size());
  dirty_ = false;
}

}  // namespace ssx::render
