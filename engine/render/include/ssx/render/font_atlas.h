#pragma once

#include "ssx/core/types.h"
#include "ssx/render/shelf_packer.h"
#include "ssx/rhi/device.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ssx::render {

using FontId = u32;
inline constexpr FontId kInvalidFont = 0xFFFFFFFFu;

// One rasterised glyph at one pixel size. Offsets are relative to the pen position on
// the baseline, with y pointing down (so yOffset is usually negative).
struct GlyphInfo {
  float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
  float xOffset = 0, yOffset = 0;
  float width = 0, height = 0;
  float advance = 0;
};

// TrueType fonts rasterised on demand into a single-channel GPU atlas.
class FontAtlas {
public:
  explicit FontAtlas(rhi::Device& device, u32 size = 1024);
  ~FontAtlas();
  FontAtlas(const FontAtlas&) = delete;
  FontAtlas& operator=(const FontAtlas&) = delete;

  // Takes ownership of the font file bytes. Returns kInvalidFont on failure.
  FontId AddFont(std::string name, std::vector<u8> ttfBytes);

  // Rasterises the glyph if needed. Never returns nullptr for a valid font.
  const GlyphInfo* GetGlyph(FontId font, float pixelSize, char32_t codepoint);

  // Metrics in pixels at the given size.
  float Ascent(FontId font, float pixelSize) const;
  float Descent(FontId font, float pixelSize) const;  // positive
  float CapHeight(FontId font, float pixelSize) const;
  float MeasureWidth(FontId font, float pixelSize, std::string_view utf8) const;

  // Uploads any glyphs rasterised since the last call. Call before drawing.
  void Flush();

  rhi::TextureHandle Texture() const { return texture_; }
  u32 Size() const { return size_; }
  size_t GlyphCount() const { return glyphs_.size(); }

private:
  struct FontData;

  static u64 MakeKey(FontId font, int pixelSize, char32_t cp) {
    return (static_cast<u64>(font) << 56) | (static_cast<u64>(pixelSize) << 40) | static_cast<u64>(cp);
  }

  rhi::Device& device_;
  u32 size_;
  rhi::TextureHandle texture_;
  ShelfPacker packer_;
  std::vector<u8> pixels_;  // CPU copy of the atlas
  std::vector<std::unique_ptr<FontData>> fonts_;
  std::unordered_map<u64, GlyphInfo> glyphs_;

  bool dirty_ = false;
  u32 dirtyX0_ = 0, dirtyY0_ = 0, dirtyX1_ = 0, dirtyY1_ = 0;
  bool reportedFull_ = false;
};

}  // namespace ssx::render
