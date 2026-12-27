#include "ui_files.h"

#include "bytes.h"

#include "bx/hashname.h"
#include "render/font.h"
#include "ssx/games/common/ea_font.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace ssx::online::ssx3 {

using online::HudQuad;

// The console's alpha, 128 for solid, as everyone else has it.
void Widen(Image& image) {
  for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>(std::min(image.rgba[i] * 255 / 128, 255));
}

// A font's letters for the game's cFont, and the picture they are on.
bool ReadFont(std::span<const u8> file, game::cFont& font, std::vector<Image>& pictures) {
  const Bytes d(file);
  const size_t table = d.U32(0x14), shape = d.U32(0x1C);
  const u32 count = d.U16(0xA);
  const u32 width = d.U16(shape + 4), height = d.U16(shape + 6);
  if (count == 0 || count > 4096 || width == 0 || height == 0 || width > 1024 || height > 1024 || !d.Has(table, size_t{count} * sizeof(game::tGlyph))) return false;
  const size_t bytes = (size_t{width} * height + 1) / 2;
  if (!d.Has(shape + 16, bytes)) return false;
  std::array<u8, 64> palette;
  for (size_t i = 0; i < 16; ++i) {  // cFont::downloadTexture: white, from clear to solid
    palette[i * 4] = palette[i * 4 + 1] = palette[i * 4 + 2] = 255;
    palette[i * 4 + 3] = static_cast<u8>((i << 7) / 15);
  }
  Image sheet;
  if (!games::common::DecodeRawShape({.format = 1, .width = width, .height = height, .pixels = file.subspan(shape + 16, bytes), .palette = palette}, sheet)) return false;
  Widen(sheet);
  font.linkFont(reinterpret_cast<const char*>(file.data()), static_cast<int>(pictures.size()), static_cast<int>(width), static_cast<int>(height));
  pictures.push_back(std::move(sheet));
  return true;
}

Image SharpLetters(std::span<const u8> file, std::span<const u8> outlines) {
  Image sheet;
  std::vector<games::common::EaGlyph> glyphs;
  if (!games::common::ReadEaFont(file, sheet, glyphs)) return {};
  const u32 kLarger = !outlines.empty() && sheet.width <= 256 ? 8 : 4;
  const std::vector<games::common::EaGlyph> small = glyphs;
  Image out{.width = sheet.width * kLarger, .height = sheet.height * kLarger};
  games::common::EnlargeFont(sheet, glyphs, static_cast<int>(kLarger), true, outlines);
  out.rgba.assign(size_t{out.width} * out.height * 4, 255);
  for (size_t i = 3; i < out.rgba.size(); i += 4) out.rgba[i] = 0;
  for (size_t g = 0; g < glyphs.size(); ++g) {
    for (u32 y = 0; y < glyphs[g].h; ++y) {
      const auto from = sheet.rgba.begin() + static_cast<std::ptrdiff_t>((size_t{glyphs[g].y + y} * sheet.width + glyphs[g].x) * 4);
      std::copy_n(from, size_t{glyphs[g].w} * 4, out.rgba.begin() + static_cast<std::ptrdiff_t>((size_t{small[g].y * kLarger + y} * out.width + small[g].x * kLarger) * 4));
    }
  }
  return out;
}

// Into the one byte a letter that the fonts have.
std::string Plain(std::string_view text) {
  std::string out;
  while (!text.empty()) {
    const u8 first = static_cast<u8>(text[0]);
    const size_t more = std::min<size_t>(first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0, text.size() - 1);
    u32 code = more == 2 ? first & 0x0F : more == 1 ? first & 0x1F : first;
    for (size_t i = 1; i <= more; ++i) code = code << 6 | (static_cast<u8>(text[i]) & 0x3F);
    text.remove_prefix(more + 1);
    if (code == 0xB7) code = '-';  // neither font has a middle dot
    if (code > 0 && code < 256) out += static_cast<char>(code);
  }
  return out;
}

unsigned short* Locale::getStringByHash(unsigned int hash) {
  auto found = known_.find(hash);
  if (found == known_.end()) {
    if (!words_) return nullptr;
    const std::u16string text = words_->Letters(hash);
    std::vector<unsigned short> letters(text.begin(), text.end());
    letters.push_back(0);
    found = known_.emplace(hash, std::move(letters)).first;
  }
  return found->second.size() > 1 ? found->second.data() : nullptr;
}

void Locale::Remember(const std::vector<char>& screen) {
  // The texts on a screen have their words by number (tUIText::mStringID).
  const Bytes d({reinterpret_cast<const u8*>(screen.data()), screen.size()});
  size_t at = d.U32(4);
  const u32 count = d.U32(at);
  at += 4;
  for (u32 i = 0; i < count; ++i, at += d.U16(at + 2)) {
    if (d.U16(at) == 0x17) getStringByHash(d.U32(at + 0x24));
  }
}

bool FindElements(std::span<const u8> lui, const std::vector<games::common::ShapeImage>& sheets, game::cUITextureBank& bank) {
  const Bytes d(lui);
  const size_t table = d.U32(0x10);
  const u32 count = d.U32(table);
  if (!d.Has(table + 4, size_t{count} * 24)) return false;
  for (u32 i = 0; i < count; ++i) {
    const size_t at = table + 4 + size_t{i} * 24;
    const u32 sheet = d.U8(at + 5);
    game::cTextureElement e;
    e.mHashID = d.U32(at);
    e.mLeft = d.F32(at + 8), e.mTop = d.F32(at + 12), e.mRight = d.F32(at + 16), e.mBottom = d.F32(at + 20);
    const auto inside = [](float v) { return v >= 0.0f && v <= 1.0f; };
    if (sheet >= sheets.size() || sheets[sheet].image.Empty() || !inside(e.mLeft) || !inside(e.mTop) || !inside(e.mRight) || !inside(e.mBottom)) continue;
    e.mSourceShape = static_cast<int>(sheet);
    bank.Elements.push_back(e);
  }
  bank.Nothing.mSourceShape = game::cGraphicsMan::kNothing;
  return true;
}

void KeepUsed(game::cUITextureBank& bank, const std::vector<games::common::ShapeImage>& sheets, std::vector<Image>& pictures) {
  std::map<int, i32> added;
  for (game::cTextureElement& e : bank.Elements) {
    if (!e.Used) continue;
    const auto [it, first] = added.try_emplace(e.mSourceShape, static_cast<i32>(pictures.size()));
    if (first) {
      const games::common::ShapeImage& sheet = sheets[static_cast<size_t>(e.mSourceShape)];
      pictures.push_back(sheet.image);
      if (sheet.storedAlpha) Widen(pictures.back());
    }
    e.mSourceShape = it->second;
  }
  std::erase_if(bank.Elements, [](const game::cTextureElement& e) { return !e.Used; });
}

void TakeQuads(const game::cHUDWorld& w, std::vector<online::HudQuad>& out) {
  const size_t first = out.size();
  static const std::pair<unsigned int, online::HudButton> kButtons[] = {
      {game::GetHashValue32("x NML"), online::HudButton::South}, {game::GetHashValue32("circle NML"), online::HudButton::East},
      {game::GetHashValue32("square NML"), online::HudButton::West}, {game::GetHashValue32("triangle NML"), online::HudButton::North},
      {game::GetHashValue32("bsl1"), online::HudButton::LeftShoulder}, {game::GetHashValue32("bsr1"), online::HudButton::RightShoulder},
      {game::GetHashValue32("bsl2"), online::HudButton::LeftTrigger}, {game::GetHashValue32("bsr2"), online::HudButton::RightTrigger},
      {game::GetHashValue32("dpad"), online::HudButton::DPad}};
  std::vector<std::pair<const game::cTextureElement*, online::HudButton>> buttons;
  for (const game::cTextureElement& e : w.UI.mTextureBank.Elements) {
    for (const auto& [hash, button] : kButtons) {
      if (e.mHashID == hash) buttons.emplace_back(&e, button);
    }
  }
  const auto near = [](float a, float b) { return std::abs(a - b) < 0.002f; };
  const auto colour = [](const game::tARGB& c) { return Color(c.R, c.G, c.B, c.A); };
  for (const game::tHUDQuad& q : w.Graphics.Quads) {
    if (q.Shape != game::tHUDQuad::kRect) {
      HudQuad& shape = out.emplace_back();
      shape.shape = q.Shape == game::tHUDQuad::kLine ? HudQuad::Shape::Line : HudQuad::Shape::Triangle;
      shape.layer = q.Layer;
      for (size_t i = 0; i < 3; ++i) shape.points[i] = Vec2(q.Points[i].x + w.Margin, q.Points[i].y), shape.colours[i] = colour(q.Colours[i]);
      continue;
    }
    out.push_back({q.Texture, Vec2(q.X + w.Margin, q.Y), Vec2(q.W, q.H), Vec2(q.U0, q.V0), Vec2(q.U1, q.V1), Color(q.Colour.R, q.Colour.G, q.Colour.B, q.Colour.A), q.Layer});
    out.back().angle = q.Angle;
    for (const auto& [e, button] : buttons) {
      if (e->mSourceShape == q.Texture && near(e->mLeft, q.U0) && near(e->mRight, q.U1) && near(e->mTop, q.V0) && near(e->mBottom, q.V1)) out.back().button = button;
    }
  }
  std::stable_sort(out.begin() + static_cast<std::ptrdiff_t>(first), out.end(), [](const HudQuad& a, const HudQuad& b) { return a.layer < b.layer; });
}

}  // namespace ssx::online::ssx3
