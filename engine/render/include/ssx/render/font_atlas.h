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

// A font that is a sheet of letters drawn at one size, as older games have them. It is scaled to any size with its edges
// kept sharp. Measures are in the sheet's pixels, y down.
struct BitmapFont {
  struct Glyph {
    char32_t code = 0;
    int x = 0, y = 0, w = 0, h = 0;  // on the sheet
    float xOffset = 0, yOffset = 0;  // from the pen and the top of the line
    float advance = 0;
  };
  int width = 0, height = 0;
  std::vector<u8> coverage;  // width * height
  std::vector<Glyph> glyphs;
  float capHeight = 0;  // of a capital letter
  float baseline = 0;   // from the top of the line
  // How tall its capitals are next to the fallback's at the same pixel size, and how wide next to the sheet's shape.
  float size = 1, widthScale = 1;
  FontId fallback = kInvalidFont;  // a TrueType font, for letters the sheet lacks
};

// TrueType (and bitmap) fonts rasterised on demand into a single-channel GPU atlas. It starts over at twice the size
// when it fills up, and at its first size again once it holds far less (Canvas::Begin calls BeginFrame).
class FontAtlas {
public:
  explicit FontAtlas(rhi::Device& device, u32 size = 1024);
  ~FontAtlas();
  FontAtlas(const FontAtlas&) = delete;
  FontAtlas& operator=(const FontAtlas&) = delete;

  // Takes ownership of the font file bytes. Returns kInvalidFont on failure.
  FontId AddFont(std::string name, std::vector<u8> ttfBytes);

  // Returns kInvalidFont when the sheet or the fallback is unusable.
  FontId AddBitmapFont(std::string name, BitmapFont font);
  // Puts another sheet in the place of one added so. False, with the old one kept, when the new one is unusable.
  bool ReplaceBitmapFont(FontId id, BitmapFont font);

  // Call before a frame's first glyph: makes room if the last frame ran out. Glyph coordinates from earlier frames are
  // no good after it.
  void BeginFrame();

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

  // Places a w x h glyph (plus a border) in the atlas and returns where its pixels go; null when it is full.
  u8* Place(int w, int h, GlyphInfo& g);
  void Restart(u32 size);
  std::unique_ptr<FontData> MakeBitmapFont(std::string name, BitmapFont font) const;  // null when unusable

  rhi::Device& device_;
  u32 size_;
  u32 firstSize_;
  rhi::TextureHandle texture_;
  ShelfPacker packer_;
  std::vector<u8> pixels_;  // CPU copy of the atlas
  std::vector<std::unique_ptr<FontData>> fonts_;
  std::unordered_map<u64, GlyphInfo> glyphs_;

  bool dirty_ = false;
  u32 dirtyX0_ = 0, dirtyY0_ = 0, dirtyX1_ = 0, dirtyY1_ = 0;
  bool full_ = false;  // a glyph didn't fit
  u64 frame_ = 1000;  // counts BeginFrame
  u64 restarted_ = 0;
};

}  // namespace ssx::render
