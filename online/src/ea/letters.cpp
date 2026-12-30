#include "letters.h"

#include "ssx/games/common/vector_font.h"
#include "ssx/online/bytes.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cmath>

namespace ssx::online::ea {

using online::HudQuad;

Letters::Letters(const std::string& path, float scaleX, float scaleY, std::vector<Image>& pictures) : scaleX_(scaleX), scaleY_(scaleY), picture_(static_cast<i32>(pictures.size())) {
  std::vector<u8> bytes;
  Image sheet;
  std::vector<games::common::EaGlyph> glyphs;
  if (!platform::ReadFile(path, bytes) || !games::common::ReadEaFont(bytes, sheet, glyphs)) return;
  std::vector<u8> outlines;
  (void)platform::ReadFile(games::common::VectorFontPath(path), outlines);  // the same as the enlarged ones without
  Image plain = sheet, outlined = sheet;
  std::vector<games::common::EaGlyph> same = glyphs, finer = glyphs;
  games::common::EnlargeFont(plain, same, kLarger, false);
  games::common::EnlargeFont(outlined, finer, outlines.empty() ? kLarger : kLarger * 2, true, outlines);
  games::common::EnlargeFont(sheet, glyphs, kLarger);
  for (const games::common::EaGlyph& g : glyphs) glyphs_.emplace(g.code, g), height_ = std::max(height_, static_cast<float>(g.yOffset + static_cast<int>(g.h)) / kLarger);
  size_ = Vec2(static_cast<float>(sheet.width), static_cast<float>(sheet.height));
  pictures.push_back(std::move(outlined));
  pictures.push_back(std::move(sheet));
  pictures.push_back(std::move(plain));
}

bool Letters::Has(std::u16string_view text) const {
  return std::all_of(text.begin(), text.end(), [&](char16_t c) { return c == u' ' || glyphs_.contains(c); });
}

Letters::Extent Letters::Measure(std::u16string_view text, float scale) const {
  float at = 0.0f, right = 0.0f, bottom = 0.0f;
  for (const char16_t c : text) {
    const auto found = glyphs_.find(c);
    if (found == glyphs_.end()) continue;
    const games::common::EaGlyph& g = found->second;
    right = std::max(right, at + static_cast<float>(g.xOffset + static_cast<int>(g.w)) * scale * scaleX_ / kLarger);
    bottom = std::max(bottom, static_cast<float>(g.yOffset + static_cast<int>(g.h)) * scale * scaleY_ / kLarger);
    at += static_cast<float>(g.advance) * scale * scaleX_ / kLarger;
  }
  return {static_cast<int>(std::ceil(right)), static_cast<int>(std::ceil(bottom))};
}

void Letters::Line(std::u16string_view text, Vec2 at, float scale, Color colour, std::vector<HudQuad>& out, i32 layer) const {
  const float x = scale * scaleX_ / kLarger, y = scale * scaleY_ / kLarger;
  for (const char16_t c : text) {
    const auto found = glyphs_.find(c);
    if (found == glyphs_.end()) continue;
    const games::common::EaGlyph& g = found->second;
    const Vec2 from(static_cast<float>(g.x), static_cast<float>(g.y)), size(static_cast<float>(g.w), static_cast<float>(g.h));
    out.push_back({.picture = picture_, .at = at + Vec2(static_cast<float>(g.xOffset) * x, static_cast<float>(g.yOffset) * y), .size = Vec2(size.x * x, size.y * y),
                   .from = Vec2(from.x / size_.x, from.y / size_.y), .to = Vec2((from.x + size.x) / size_.x, (from.y + size.y) / size_.y), .colour = colour, .layer = layer});
    at.x += static_cast<float>(g.advance) * x;
  }
}

void Letters::Draw(std::u16string_view text, Vec2 at, float scale, Color colour, std::vector<HudQuad>& out) const {
  constexpr float kShadow = 2.0f;
  Line(text, at + Vec2(kShadow, kShadow), scale, Color(0, 0, 0, colour.a), out);
  Line(text, at, scale, colour, out);
}

// The game's texts (*.LOC): a list of places, then what is there in 16-bit letters.
std::u16string LanguageText(std::span<const u8> file, u32 id) {
  const online::Bytes d(file);
  const size_t list = d.U32(0x10);
  std::u16string out;
  if (!d.Has(list, 16) || id >= d.U32(list + 12) || !d.Has(list + 16 + size_t{id} * 4, 4)) return out;
  for (size_t at = list + d.U32(list + 16 + size_t{id} * 4); out.size() < kLongestText && d.Has(at, 2) && d.U16(at) != 0; at += 2) out.push_back(static_cast<char16_t>(d.U16(at)));
  return out;
}

std::u16string Wide(std::string_view text) {
  std::u16string out;
  for (size_t i = 0; i < text.size();) {
    const u8 c = static_cast<u8>(text[i++]);
    u32 code = c < 0x80 ? c : c < 0xE0 ? c & 0x1F : c < 0xF0 ? c & 0x0F : c & 0x07;
    for (int more = c < 0xC0 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; more > 0 && i < text.size(); --more) code = code << 6 | (static_cast<u8>(text[i++]) & 0x3F);
    if (code != 0 && code < 0x10000) out.push_back(static_cast<char16_t>(code));
  }
  return out;
}

std::string Narrow(std::u16string_view text) {
  while (!text.empty() && text.back() == u' ') text.remove_suffix(1);
  std::string out;
  for (const char16_t c : text) {
    if (c < 0x80) out += static_cast<char>(c);
    else if (c < 0x800) out += static_cast<char>(0xC0 | c >> 6), out += static_cast<char>(0x80 | (c & 0x3F));
    else out += static_cast<char>(0xE0 | c >> 12), out += static_cast<char>(0x80 | (c >> 6 & 0x3F)), out += static_cast<char>(0x80 | (c & 0x3F));
  }
  return out;
}

int LevelOf(std::string_view difficulty) {
  return difficulty == "Easy" ? 0 : difficulty == "Intermediate" ? 1 : difficulty.ends_with("Expert") ? 2 : -1;
}

}  // namespace ssx::online::ea
