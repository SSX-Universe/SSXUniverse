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
  std::unique_ptr<BitmapFont> bitmap;  // set: a bitmap font, and the two above are unused
  std::unordered_map<char32_t, const BitmapFont::Glyph*> bitmapGlyphs;

  const BitmapFont::Glyph* Find(char32_t code) const {
    const auto it = bitmapGlyphs.find(code);
    return it == bitmapGlyphs.end() ? nullptr : it->second;
  }
};

namespace {

// As large as SDL_GPU promises a texture can be on every device it runs on.
constexpr u32 kMaxAtlasSize = 8192;

// The sheet at a point, smoothly between its pixels (clear outside the glyph's own box).
float SampleSheet(const BitmapFont& f, const BitmapFont::Glyph& g, float x, float y) {
  const auto at = [&](int px, int py) {
    if (px < 0 || py < 0 || px >= g.w || py >= g.h) return 0.0f;
    return static_cast<float>(f.coverage[static_cast<size_t>(g.y + py) * static_cast<size_t>(f.width) + static_cast<size_t>(g.x + px)]) / 255.0f;
  };
  // Catmull-Rom weights: rounder curves than straight blending gives.
  const auto weights = [](float t, float w[4]) {
    w[0] = t * (-0.5f + t * (1.0f - 0.5f * t));
    w[1] = 1.0f + t * t * (-2.5f + 1.5f * t);
    w[2] = t * (0.5f + t * (2.0f - 1.5f * t));
    w[3] = t * t * (-0.5f + 0.5f * t);
  };
  const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
  float wx[4], wy[4];
  weights(x - static_cast<float>(ix), wx);
  weights(y - static_cast<float>(iy), wy);
  float sum = 0.0f;
  for (int j = 0; j < 4; ++j) {
    for (int i = 0; i < 4; ++i) sum += wx[i] * wy[j] * at(ix + i - 1, iy + j - 1);
  }
  return sum;
}

}  // namespace

FontAtlas::FontAtlas(rhi::Device& device, u32 size)
    : device_(device), size_(size), firstSize_(size), packer_(size, size), pixels_(static_cast<size_t>(size) * size, 0) {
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

std::unique_ptr<FontAtlas::FontData> FontAtlas::MakeBitmapFont(std::string name, BitmapFont font) const {
  if (font.fallback >= fonts_.size() || fonts_[font.fallback]->bitmap) return nullptr;
  const auto usable = [&](const BitmapFont::Glyph& g) {
    return g.x >= 0 && g.y >= 0 && g.w >= 0 && g.h >= 0 && g.x + g.w <= font.width && g.y + g.h <= font.height;
  };
  if (font.capHeight <= 0.0f || font.glyphs.empty() || !std::all_of(font.glyphs.begin(), font.glyphs.end(), usable) ||
      font.coverage.size() != static_cast<size_t>(font.width) * static_cast<size_t>(font.height)) {
    log::Error("Font '{}' is not usable", name);
    return nullptr;
  }
  auto data = std::make_unique<FontData>();
  data->name = std::move(name);
  data->bitmap = std::make_unique<BitmapFont>(std::move(font));
  for (const BitmapFont::Glyph& g : data->bitmap->glyphs) data->bitmapGlyphs.emplace(g.code, &g);
  return data;
}

FontId FontAtlas::AddBitmapFont(std::string name, BitmapFont font) {
  if (fonts_.size() >= 255) return kInvalidFont;
  std::unique_ptr<FontData> data = MakeBitmapFont(std::move(name), std::move(font));
  if (!data) return kInvalidFont;
  fonts_.push_back(std::move(data));
  return static_cast<FontId>(fonts_.size() - 1);
}

bool FontAtlas::ReplaceBitmapFont(FontId id, BitmapFont font) {
  if (id >= fonts_.size() || !fonts_[id]->bitmap) return false;
  std::unique_ptr<FontData> data = MakeBitmapFont(fonts_[id]->name, std::move(font));
  if (!data) return false;
  fonts_[id] = std::move(data);
  // Its old letters keep their room in the atlas until that starts over.
  std::erase_if(glyphs_, [&](const auto& glyph) { return static_cast<FontId>(glyph.first >> 56) == id; });
  return true;
}

void FontAtlas::Restart(u32 size) {
  if (size != size_) {
    if (texture_.IsValid()) device_.DestroyTexture(texture_);
    size_ = size;
    texture_ = device_.CreateTexture({.width = size_, .height = size_, .format = rhi::Format::R8_Unorm, .debugName = "font atlas"});
  }
  packer_ = ShelfPacker(size_, size_);
  pixels_.assign(static_cast<size_t>(size_) * size_, 0);
  device_.UpdateTexture(texture_, {0, 0, size_, size_}, pixels_.data(), pixels_.size());
  glyphs_.clear();
  dirty_ = false;
  full_ = false;
}

void FontAtlas::BeginFrame() {
  ++frame_;
  if (!full_) return;
  // Glyphs nothing draws any more may fill it, so it first starts over as it is; filling up again soon means that what
  // is on screen needs more room.
  const bool again = frame_ - restarted_ < 600;
  const u32 size = again ? std::min(size_ * 2, kMaxAtlasSize) : firstSize_;
  if (again && size == size_) return;  // as large as it can be: what doesn't fit isn't drawn
  log::Debug("Font atlas full at {0}x{0}; starting over at {1}x{1}", size_, size);
  Restart(size);
  restarted_ = frame_;
}

u8* FontAtlas::Place(int w, int h, GlyphInfo& g) {
  // One pixel of padding on every side keeps bilinear sampling from bleeding between glyphs.
  u32 x = 0, y = 0;
  if (!packer_.Pack(static_cast<u32>(w) + 2, static_cast<u32>(h) + 2, x, y)) {
    if (!full_ && size_ == kMaxAtlasSize) log::Error("Font atlas ({0}x{0}) is full; further glyphs will not render", size_);
    full_ = true;
    return nullptr;
  }
  const u32 x1 = x + static_cast<u32>(w) + 2, y1 = y + static_cast<u32>(h) + 2;
  dirtyX0_ = dirty_ ? std::min(dirtyX0_, x) : x;
  dirtyY0_ = dirty_ ? std::min(dirtyY0_, y) : y;
  dirtyX1_ = dirty_ ? std::max(dirtyX1_, x1) : x1;
  dirtyY1_ = dirty_ ? std::max(dirtyY1_, y1) : y1;
  dirty_ = true;
  const float inv = 1.0f / static_cast<float>(size_);
  g.u0 = static_cast<float>(x + 1) * inv;
  g.v0 = static_cast<float>(y + 1) * inv;
  g.u1 = static_cast<float>(x1 - 1) * inv;
  g.v1 = static_cast<float>(y1 - 1) * inv;
  g.width = static_cast<float>(w);
  g.height = static_cast<float>(h);
  return pixels_.data() + static_cast<size_t>(y + 1) * size_ + (x + 1);
}

const GlyphInfo* FontAtlas::GetGlyph(FontId font, float pixelSize, char32_t codepoint) {
  if (font >= fonts_.size()) return nullptr;
  if (const FontData& fd = *fonts_[font]; fd.bitmap && !fd.Find(codepoint)) font = fd.bitmap->fallback;
  const int px = std::max(1, static_cast<int>(std::lround(pixelSize)));
  const u64 key = MakeKey(font, px, codepoint);
  if (auto it = glyphs_.find(key); it != glyphs_.end()) return &it->second;

  FontData& fd = *fonts_[font];
  GlyphInfo g;
  if (fd.bitmap) {
    const BitmapFont& f = *fd.bitmap;
    const BitmapFont::Glyph& src = *fd.Find(codepoint);
    const float ky = CapHeight(font, static_cast<float>(px)) / f.capHeight;
    const float kx = ky * f.widthScale;
    g.advance = src.advance * kx;
    // Covers the sheet's pixels and the half pixel they spread, on whole pixels from the pen and the baseline.
    const int x0 = static_cast<int>(std::floor((src.xOffset - 0.5f) * kx));
    const int y0 = static_cast<int>(std::floor((src.yOffset - 0.5f - f.baseline) * ky));
    const int x1 = static_cast<int>(std::ceil((src.xOffset + static_cast<float>(src.w) + 0.5f) * kx));
    const int y1 = static_cast<int>(std::ceil((src.yOffset + static_cast<float>(src.h) + 0.5f - f.baseline) * ky));
    if (src.w > 0 && src.h > 0) {
      if (u8* dst = Place(x1 - x0, y1 - y0, g)) {
        // Enlarged, an edge would be as many pixels soft as the sheet's pixels are large: steepen it back to about one.
        const float sharpen = std::max(1.0f, std::min(kx, ky));
        // Made smaller, a pixel is the average of all of the sheet that lies under it, or thin strokes would break up.
        const int across = std::max(1, static_cast<int>(std::ceil(1.0f / kx))), down = std::max(1, static_cast<int>(std::ceil(1.0f / ky)));
        for (int y = y0; y < y1; ++y) {
          for (int x = x0; x < x1; ++x) {
            float sum = 0.0f;
            for (int j = 0; j < down; ++j) {
              const float sy = (static_cast<float>(y) + (static_cast<float>(j) + 0.5f) / static_cast<float>(down)) / ky + f.baseline - src.yOffset - 0.5f;
              for (int i = 0; i < across; ++i) {
                sum += SampleSheet(f, src, (static_cast<float>(x) + (static_cast<float>(i) + 0.5f) / static_cast<float>(across)) / kx - src.xOffset - 0.5f, sy);
              }
            }
            const float v = std::clamp((sum / static_cast<float>(across * down) - 0.5f) * sharpen + 0.5f, 0.0f, 1.0f);
            dst[static_cast<size_t>(y - y0) * size_ + static_cast<size_t>(x - x0)] = static_cast<u8>(v * 255.0f + 0.5f);
          }
        }
      }
      g.xOffset = static_cast<float>(x0);
      g.yOffset = static_cast<float>(y0);
    }
    return &glyphs_.emplace(key, g).first->second;
  }

  const float scale = stbtt_ScaleForPixelHeight(&fd.info, static_cast<float>(px));
  const int glyphIndex = stbtt_FindGlyphIndex(&fd.info, static_cast<int>(codepoint));

  int advance = 0, lsb = 0;
  stbtt_GetGlyphHMetrics(&fd.info, glyphIndex, &advance, &lsb);
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  stbtt_GetGlyphBitmapBox(&fd.info, glyphIndex, scale, scale, &x0, &y0, &x1, &y1);

  g.advance = static_cast<float>(advance) * scale;
  const int w = x1 - x0;
  const int h = y1 - y0;
  if (w > 0 && h > 0) {
    if (u8* dst = Place(w, h, g)) stbtt_MakeGlyphBitmap(&fd.info, dst, w, h, static_cast<int>(size_), scale, scale, glyphIndex);
    g.xOffset = static_cast<float>(x0);
    g.yOffset = static_cast<float>(y0);
  }
  return &glyphs_.emplace(key, g).first->second;
}

float FontAtlas::Ascent(FontId font, float pixelSize) const {
  if (font >= fonts_.size()) return 0.0f;
  if (fonts_[font]->bitmap) return Ascent(fonts_[font]->bitmap->fallback, pixelSize);
  const stbtt_fontinfo& info = fonts_[font]->info;
  int asc = 0, desc = 0, gap = 0;
  stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
  return static_cast<float>(asc) * stbtt_ScaleForPixelHeight(&info, pixelSize);
}

float FontAtlas::Descent(FontId font, float pixelSize) const {
  if (font >= fonts_.size()) return 0.0f;
  if (fonts_[font]->bitmap) return Descent(fonts_[font]->bitmap->fallback, pixelSize);
  const stbtt_fontinfo& info = fonts_[font]->info;
  int asc = 0, desc = 0, gap = 0;
  stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
  return static_cast<float>(-desc) * stbtt_ScaleForPixelHeight(&info, pixelSize);
}

float FontAtlas::CapHeight(FontId font, float pixelSize) const {
  if (font >= fonts_.size()) return 0.0f;
  if (const BitmapFont* f = fonts_[font]->bitmap.get()) return CapHeight(f->fallback, pixelSize) * f->size;
  const stbtt_fontinfo& info = fonts_[font]->info;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  if (!stbtt_GetCodepointBox(&info, 'H', &x0, &y0, &x1, &y1)) return pixelSize * 0.7f;
  return static_cast<float>(y1) * stbtt_ScaleForPixelHeight(&info, pixelSize);
}

float FontAtlas::MeasureWidth(FontId font, float pixelSize, std::string_view utf8) const {
  if (font >= fonts_.size()) return 0.0f;
  const FontData& fd = *fonts_[font];
  const BitmapFont* bitmap = fd.bitmap.get();
  const stbtt_fontinfo& info = bitmap ? fonts_[bitmap->fallback]->info : fd.info;
  // Round to the same integer size GetGlyph uses so measured and drawn widths agree.
  const float px = static_cast<float>(std::max(1, static_cast<int>(std::lround(pixelSize))));
  const float scale = stbtt_ScaleForPixelHeight(&info, px);
  const float bitmapScale = bitmap ? CapHeight(font, px) / bitmap->capHeight * bitmap->widthScale : 0.0f;
  float width = 0.0f;
  size_t i = 0;
  while (i < utf8.size()) {
    const char32_t cp = DecodeUtf8(utf8, i);
    if (const BitmapFont::Glyph* g = bitmap ? fd.Find(cp) : nullptr) {
      width += g->advance * bitmapScale;
      continue;
    }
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
