// SSX 3's race HUD. Ported from the decomp's fe/ovstatehud.cpp and its part in inline/ovstatehud_21CBA0.cpp (where everything
// goes and how it moves), fe/hudradar.cpp (how far down the course they are), fe/all_in_one_fe2.cpp (names and colours),
// ui/uiengine.cpp (the pictures' places in their sheets) and render/font.cpp. The pictures and letters are the install's.
//
// Not here yet: points and trick names, the places of other riders, ubers' letters lighting up, recovering from a crash.
#include "hud.h"

#include "bytes.h"

#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>
#include <unordered_map>

namespace ssx::games::ssx3 {
namespace {

using online::HudQuad;
using online::HudView;

constexpr Color kWhite(1, 1, 1, 1);
constexpr Color kLow(0, 1, 0), kMiddle(1, 1, 0), kHigh(1, 0, 0);  // the boost meter's
constexpr Color kNumber(0, 0.494f, 0.7f);                         // the countdown's

// GetHashValue32: how the files name things.
u32 NameHash(std::string_view name) {
  u32 hash = 0;
  for (const char c : name) {
    hash = (hash << 4) + static_cast<u8>(c);
    if (const u32 top = hash & 0xF0000000; top != 0) hash = (hash ^ (top >> 23)) ^ top;
  }
  return hash;
}

// The console's alpha, 128 for solid, as everyone else has it.
void Widen(Image& image) {
  for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>(std::min(image.rgba[i] * 255 / 128, 255));
}

Color Mixed(Color a, Color b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }

// cFont
struct Font {
  struct Glyph {
    Vec2 size, corner, offset;
    float advance = 0.0f;
  };
  std::unordered_map<u32, Glyph> glyphs;
  i32 picture = -1;
  Vec2 sheet;
  float height = 0.0f;  // MaxCharHeight

  const Glyph* Find(u32 code) const {
    const auto it = glyphs.find(code);
    return it == glyphs.end() ? nullptr : &it->second;
  }
};

bool ReadFont(std::span<const u8> file, Font& font, std::vector<Image>& pictures) {
  const Bytes d(file);
  const size_t table = d.U32(0x14), shape = d.U32(0x1C);
  const u32 count = d.U16(0xA);
  const u32 width = d.U16(shape + 4), height = d.U16(shape + 6);
  if (count == 0 || width == 0 || height == 0 || width > 1024 || height > 1024 || !d.Has(table, size_t{count} * 12)) return false;
  const size_t bytes = (size_t{width} * height + 1) / 2;
  if (!d.Has(shape + 16, bytes)) return false;
  std::array<u8, 64> palette;
  for (size_t i = 0; i < 16; ++i) {  // cFont::downloadTexture: white, from clear to solid
    palette[i * 4] = palette[i * 4 + 1] = palette[i * 4 + 2] = 255;
    palette[i * 4 + 3] = static_cast<u8>((i << 7) / 15);
  }
  Image sheet;
  if (!common::DecodeRawShape({.format = 1, .width = width, .height = height, .pixels = file.subspan(shape + 16, bytes), .palette = palette}, sheet)) return false;
  Widen(sheet);
  for (u32 i = 0; i < count; ++i) {
    const size_t at = table + size_t{i} * 12;
    const auto small = [&](size_t k) { return static_cast<float>(static_cast<i8>(d.U8(at + k))); };
    const Font::Glyph g{Vec2(d.U8(at + 2), d.U8(at + 3)), Vec2(d.U16(at + 4), d.U16(at + 6)), Vec2(small(9), small(10)), small(8)};
    font.glyphs[d.U16(at)] = g;
    if (d.U16(at) != 0xA0) font.height = std::max(font.height, g.size.y + g.offset.y);
  }
  if (const auto space = font.glyphs.find(' '); space != font.glyphs.end()) font.glyphs[0xA0] = space->second;
  font.sheet = Vec2(static_cast<float>(width), static_cast<float>(height));
  font.picture = static_cast<i32>(pictures.size());
  pictures.push_back(std::move(sheet));
  return true;
}

// The next letter of UTF-8 text; nothing at its end.
u32 NextLetter(std::string_view& text) {
  if (text.empty()) return 0;
  const auto byte = [&](size_t i) { return i < text.size() ? static_cast<u8>(text[i]) : u8{0}; };
  const u8 first = byte(0);
  const size_t more = first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
  u32 code = more == 2 ? first & 0x0F : more == 1 ? first & 0x1F : first;
  for (size_t i = 1; i <= more; ++i) code = code << 6 | (byte(i) & 0x3F);
  text.remove_prefix(std::min(text.size(), more + 1));
  return code == 0xB7 ? '-' : code;  // neither font has a middle dot
}

// What cOVStateHUD1P looks up by name.
enum Part : size_t {
  kGo, kOne, kTwo, kThree, kSphere, kFinish, kSwitch, kBar, kMe, kEnd,
  kCoilTop, kCoilMiddle, kCoilBottom, kStemTop, kStemMiddle, kStemBottom, kFullCoilTop, kFullCoilMiddle, kFullCoilBottom,
  kFullStemTop, kFullStemMiddle, kFullStemBottom, kParts
};
constexpr std::array<const char*, kParts> kNames{
    "go", "nm1w", "nm2w", "nm3w", "Sphere", "fini", "switch", "radarline", "radar1P ply", "chkstart",
    "Empty Coil Top", "Empty Coil Mid Stacker", "Empty Coil Bottom", "Empty Stem BG Top", "Empty Stem BG Mid Stacker", "Empty Stem BG Bottom",
    "White Coil Top", "White Coil Mid Stacker", "White Coil Bottom", "White Stem Fill Top", "White Stem Fill Mid Stacker", "White Stem Fill Bottom"};

struct Piece {
  i32 picture = -1;
  Vec2 from, to;
};

// The HUD being put together, in the game's 640 x 480. Elements near a side go with that side of a wider screen
// (portHUDOffset in the port's ps2/ui.h).
class Drawing {
public:
  Drawing(float width, std::vector<HudQuad>& out) : extra_(std::max(width - 640.0f, 0.0f)), out_(out) {}

  // Everything until the next one belongs to an element at `x`.
  void Beside(float x) { shift_ = x < 90.0f ? 0.0f : x > 540.0f ? extra_ : extra_ * 0.5f; }

  void Quad(const Piece& piece, Vec2 at, Vec2 size, Color colour, i32 layer) {
    if (colour.a <= 0.0f) return;
    out_.push_back({piece.picture, Vec2(at.x + shift_, at.y), size, piece.from, piece.to, colour, layer});
  }

  // cFont::textExtent: how far it reaches, with its shadow.
  static Vec2 Extent(const Font& font, std::string_view text, float scale, float shadow) {
    float x = 0.0f, left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
    while (!text.empty()) {
      const Font::Glyph* g = font.Find(NextLetter(text));
      if (!g) continue;
      left = std::min(left, x + g->offset.x * scale);
      top = std::min(top, g->offset.y * scale);
      right = std::max(right, x + (g->offset.x + g->size.x) * scale);
      bottom = std::max(bottom, (g->offset.y + g->size.y) * scale);
      x += g->advance * scale;
    }
    return Vec2(right + left + shadow, bottom + top + shadow);
  }

  void Text(const Font& font, std::string_view text, Vec2 at, float scale, Color colour, i32 layer, float shadow = 2.0f) { Text(font, text, at, Vec2(scale, scale), colour, layer, shadow); }
  void Text(const Font& font, std::string_view text, Vec2 at, Vec2 scale, Color colour, i32 layer, float shadow = 2.0f) {
    if (shadow > 0.0f) Letters(font, text, at + Vec2(shadow, shadow), scale, Color(0, 0, 0, colour.a), layer - 1);
    Letters(font, text, at, scale, colour, layer);
  }
  void Centred(const Font& font, std::string_view text, Vec2 at, float scale, Color colour, i32 layer, float shadow = 2.0f) {
    Text(font, text, Vec2(at.x - Extent(font, text, scale, shadow).x * 0.5f, at.y), scale, colour, layer, shadow);
  }

private:
  void Letters(const Font& font, std::string_view text, Vec2 at, Vec2 scale, Color colour, i32 layer) {
    constexpr float kPaper = 204.0f / 255.0f;  // white is light grey in writing (cPS2GraphicsMan::DrawString3D)
    colour = Color(colour.r * kPaper, colour.g * kPaper, colour.b * kPaper, colour.a);
    while (!text.empty()) {
      const Font::Glyph* g = font.Find(NextLetter(text));
      if (!g) continue;
      const Vec2 from(g->corner.x / font.sheet.x, g->corner.y / font.sheet.y);
      const Vec2 to((g->corner.x + g->size.x) / font.sheet.x, (g->corner.y + g->size.y) / font.sheet.y);
      Quad({font.picture, from, to}, at + Vec2(g->offset.x * scale.x, g->offset.y * scale.y), Vec2(g->size.x * scale.x, g->size.y * scale.y), colour, layer);
      at.x += g->advance * scale.x;
    }
  }

  float extra_, shift_ = 0.0f;
  std::vector<HudQuad>& out_;
};

class RaceHud final : public online::Hud {
public:
  std::vector<Image> pictures;
  std::array<Piece, kParts> parts;
  Font numbers, text;
  bool exactTimes = false;  // port_time_milliseconds: minutes, seconds and thousandths

  const std::vector<Image>& Pictures() const override { return pictures; }

  void Draw(const HudView& v, std::vector<HudQuad>& out) const override {
    const size_t first = out.size();
    Drawing d(v.width, out);
    Boost(d, v);
    Speed(d, v);
    Way(d, v);
    d.Beside(320);
    if (v.phase == online::RidePhase::Finished) Finish(d, v);
    else Time(d, v);
    if (v.starts) Countdown(d, v);
    Lines(d, v);
    std::stable_sort(out.begin() + static_cast<std::ptrdiff_t>(first), out.end(), [](const HudQuad& a, const HudQuad& b) { return a.layer < b.layer; });
  }

private:
  // renderBar: a meter of a bottom, as many middles as fit and a top, filled from below.
  void Meter(Drawing& d, float fill, float width, size_t top, Color colour, i32 layer) const {
    constexpr float kX = 582, kBottom = 392, kHeight = 242, kPiece = 23, kTop = 31;
    static constexpr int kMiddles = 8;  // setupVertBar: (242 - 54) / 23, rounded
    const float scale = kHeight / (kMiddles * kPiece + kPiece + kTop), end = kBottom - kHeight * std::clamp(fill, 0.0f, 1.0f);
    float bottom = kBottom;
    const auto stack = [&](size_t part, float height) {
      if (bottom <= end) return;
      Piece piece = parts[part];
      float y = bottom - height;
      if (y < end) {
        piece.from.y += (piece.to.y - piece.from.y) * (end - y) / height;
        y = end;
      }
      d.Quad(piece, Vec2(kX - width * 0.5f, y), Vec2(width, bottom - y), colour, layer);
      bottom = y;
    };
    stack(top + 2, kPiece * scale);
    for (int i = 0; i < kMiddles; ++i) stack(top + 1, kPiece * scale);
    stack(top, kTop * scale);
  }

  void Boost(Drawing& d, const HudView& v) const {
    d.Beside(582);
    Meter(d, 1.0f, 8, kStemTop, kWhite, 11);
    Meter(d, v.boostComing, 4, kFullStemTop, kHigh, 12);
    Meter(d, 1.0f, 50, kCoilTop, kWhite, 13);
    const float b = v.boost;
    const Color colour = b <= 0.35004237f ? kLow : b < 0.45003298f ? Mixed(kLow, kMiddle, (b - 0.35004237f) * 10.000941f)
                       : b <= 0.74995935f ? kMiddle : b < 0.84994996f ? Mixed(kMiddle, kHigh, (b - 0.74995935f) * 10.000941f) : kHigh;
    Meter(d, b, 50, kFullCoilTop, colour, 14);
    d.Quad(parts[kSphere], Vec2(566, 111), Vec2(32, 32), kWhite, 10);
    // The letters of an uber, unlit (renderUberChar).
    constexpr std::array<Vec2, 9> kLetters{{{558, 90}, {574, 90}, {590, 90}, {606, 90}, {550, 68}, {566, 68}, {582, 68}, {598, 68}, {614, 68}}};
    for (size_t i = 0; i < kLetters.size(); ++i) {
      d.Text(numbers, std::string_view("UBERSUPER").substr(i, 1), Vec2(kLetters[i].x - 6, kLetters[i].y - 9), Vec2(12.0f / 18.0f, 1.0f), Color(1, 1, 1, 0.4f), 12, 0.0f);
    }
    d.Quad(parts[kSwitch], Vec2(571, 397), Vec2(24, 22), Color(1, 1, 1, v.backwards ? 1.0f : 0.2f), 11);
  }

  // renderSpeed
  void Speed(Drawing& d, const HudView& v) const {
    d.Beside(20);
    constexpr const char* kUnits = "MPH";
    const Vec2 size = Drawing::Extent(numbers, kUnits, 1.0f, 2.0f);
    const Vec2 at(20, 460 - size.y);
    d.Text(numbers, kUnits, at, 1.0f, kWhite, 16);
    const std::string speed = std::format("{}", static_cast<int>(v.speed * 3.6f * 0.621f + 0.5f));
    const float scale = speed.size() >= 3 ? 1.12141204f : 1.36236751f;
    d.Centred(numbers, speed, Vec2(at.x + size.x * 0.5f, at.y - numbers.height * scale * 0.5f - 14.00328732f), scale, kWhite, 16);
  }

  // cHUDRiderPart::renderProgress: 50 m of the course behind and before them.
  void Way(Drawing& d, const HudView& v) const {
    if (v.length <= 0.0f) return;
    d.Beside(60);
    constexpr float kTextScale = 0.6667f, kArrow = 12.0f, kLeft = 20, kTopEdge = 110, kWidth = 80, kHeight = 240, kSeen = 100.0f, kX = kLeft + kWidth * 0.5f;
    const float textHeight = text.height * kTextScale, below = kTopEdge + kHeight - textHeight - kArrow, above = kTopEdge + kArrow, perMetre = (below - above) / kSeen;
    const float done = std::clamp(v.distance / v.length, 0.0f, 1.0f), start = v.distance - kSeen * 0.5f, end = start + kSeen;
    d.Centred(text, std::format("{}%", static_cast<int>(done * 100.0f + 0.5f)), Vec2(kX, kTopEdge + kHeight - textHeight), kTextScale, kWhite, 10);
    const float bottom = below + std::min(start, 0.0f) * perMetre, top = above + std::max(end - v.length, 0.0f) * perMetre;
    constexpr float kThick = 5.49953222f, kThin = 2.7497661f;
    if (bottom > top) {
      d.Quad(parts[kBar], Vec2(kX - kThick, top), Vec2(kThick * 2, bottom - top), kWhite, 9);
      const float red = (bottom - top) * done;
      d.Quad({}, Vec2(kX - kThin, bottom - red), Vec2(kThin * 2, red), Color(0.5f, 0, 0), 10);
    }
    const auto mark = [&](size_t part, float distance, Vec2 size, i32 layer) {
      const float y = below - (distance - start) * perMetre;
      const float y0 = std::max(y - size.y * 0.5f, above), y1 = std::min(y + size.y * 0.5f, below);
      if (y1 <= y0) return;
      Piece piece = parts[part];
      const float whole = piece.to.y - piece.from.y, from = piece.from.y;
      piece.from.y = from + whole * (y0 - (y - size.y * 0.5f)) / size.y;
      piece.to.y = from + whole * (y1 - (y - size.y * 0.5f)) / size.y;
      d.Quad(piece, Vec2(kX - size.x * 0.5f, y0), Vec2(size.x, y1 - y0), kWhite, layer);
    };
    mark(kEnd, 0.0f, Vec2(40, 8), 11);
    mark(kEnd, v.length, Vec2(40, 8), 11);
    mark(kMe, v.distance, Vec2(43, 23), 12);
  }

  // renderTime: each pair of digits in a place of its own, a 1 moved to its middle.
  void Time(Drawing& d, const HudView& v) const {
    const float pairWidth = Drawing::Extent(numbers, "00", 1.0f, 2.0f).x, dots = Drawing::Extent(numbers, ":", 1.0f, 2.0f).x;
    const float one = (pairWidth - Drawing::Extent(numbers, "11", 1.0f, 2.0f).x) * 0.25f;
    const i64 whole = static_cast<i64>(v.time * 1000.0 + 0.5);
    const i64 hours = whole / 3600000, minutes = whole / 60000 % 60, seconds = whole / 1000 % 60;
    const int firstPair = exactTimes && hours == 0 ? 1 : 0;
    const float pairs = exactTimes ? 4.5f - static_cast<float>(firstPair) : 3.0f;
    float x = 320.0f - (pairWidth * pairs + (dots + 4.0f) * (pairs - 1.0f)) * 0.5f;
    const auto shift = [&](std::string_view digits) { return static_cast<float>(std::count(digits.begin(), digits.end(), '1')) * one; };
    const std::array<std::string, 3> shown{std::format("{:02}", hours), std::format("{:02}", minutes), std::format("{:02}", seconds)};
    for (size_t i = static_cast<size_t>(firstPair); i < 3; ++i) {
      if (i > static_cast<size_t>(firstPair)) {
        d.Text(numbers, ":", Vec2(x, 20), 1.0f, kWhite, 10);
        x += dots + 2.0f;
      }
      d.Text(numbers, shown[i], Vec2(x + shift(shown[i]), 20), 1.0f, kWhite, 10);
      x += pairWidth + 2.0f;
    }
    if (!exactTimes) return;
    d.Text(numbers, ".", Vec2(x, 20), 1.0f, kWhite, 10);
    x += dots + 2.0f;
    for (const char c : std::format("{:03}", whole % 1000)) {
      d.Text(numbers, std::string_view(&c, 1), Vec2(x + (c == '1' ? one : 0.0f), 20), 1.0f, kWhite, 10);
      x += (pairWidth + 2.0f) * 0.5f;
    }
  }

  // onRender2D, its end: the numbers shrink through their second, and GO grows through its.
  void Countdown(Drawing& d, const HudView& v) const {
    const auto show = [&](size_t part, Vec2 size, float part01, float alpha, Color colour) {
      const Vec2 now = size * (part01 * 0.6f + 0.4f);
      colour.a = std::clamp(alpha, 0.0f, 1.0f);
      d.Quad(parts[part], Vec2(320.0f - now.x * 0.5f, 120), now, colour, 15);
    };
    if (v.clock < 0.0 && v.clock >= -3.0) {
      const int number = std::clamp(static_cast<int>(std::ceil(-v.clock)), 1, 3);
      const float left = static_cast<float>(-v.clock) - static_cast<float>(number - 1);
      show(kGo + static_cast<size_t>(number), Vec2(number == 1 ? 31.0f : 52.0f, 50), left, left < 0.1f ? left * 10.0f : 1.0f - (left - 0.6f) * 1.6666666f, kNumber);
    } else if (v.clock >= 0.0 && v.clock < 1.0) {
      const float since = static_cast<float>(v.clock);
      show(kGo, Vec2(164, 64), since, 1.0f - (since - 0.6f) * 1.6666666f, kWhite);
    }
  }

  // renderFinishMessage, with the best time below. Here times are always exact: there is nobody else to beat.
  void Finish(Drawing& d, const HudView& v) const {
    const auto exact = [](double seconds) {
      const i64 ms = static_cast<i64>(seconds * 1000.0 + 0.5);
      return ms >= 3600000 ? std::format("{:02}:{:02}:{:02}.{:03}", ms / 3600000, ms / 60000 % 60, ms / 1000 % 60, ms % 1000) : std::format("{:02}:{:02}.{:03}", ms / 60000, ms / 1000 % 60, ms % 1000);
    };
    constexpr Vec2 kSize(213, 41);
    d.Quad(parts[kFinish], Vec2(320.0f - kSize.x * 0.5f, 190.0f - kSize.y * 0.5f), kSize, kWhite, 11);
    float y = 190.0f + kSize.y * 0.5f;
    d.Centred(numbers, exact(v.time), Vec2(320, y), 1.90757847f, kWhite, 11);
    y += numbers.height * 1.90757847f + 6.0f;
    if (v.best > 0.0) d.Centred(numbers, v.bestNow ? "BEST TIME" : "BEST " + exact(v.best), Vec2(320, y), 1.0f, v.bestNow ? Color(1, 0.8f, 0) : kWhite, 11);
  }

  void Lines(Drawing& d, const HudView& v) const {
    const float room = v.width - 260.0f;  // between the speed and the meter
    float scale = 0.7f;                   // of the game's help lines, less if one wouldn't fit
    for (const std::string& line : v.lines) scale = std::min(scale, room / std::max(Drawing::Extent(text, line, 1.0f, 2.0f).x, 1.0f));
    const float step = text.height * scale + 1.0f;
    float y = 460.0f - step * static_cast<float>(v.lines.size());
    for (const std::string& line : v.lines) {
      d.Centred(text, line, Vec2(320, y), scale, Color(1, 1, 0, v.lineFade), 27);
      y += step;
    }
  }
};

}  // namespace

std::unique_ptr<online::Hud> MakeHud(const HudFiles& files, bool exactTimes, std::string* error) {
  const auto fail = [&](const char* why) -> std::unique_ptr<online::Hud> {
    if (error) *error = why;
    return nullptr;
  };
  auto hud = std::make_unique<RaceHud>();
  hud->exactTimes = exactTimes;
  if (!ReadFont(files.hudFont, hud->numbers, hud->pictures) || !ReadFont(files.textFont, hud->text, hud->pictures)) return fail("a font of its HUD can't be read");
  std::vector<u8> layout;
  std::span<const u8> file = files.layout;
  if (common::IsRefPack(file)) {
    if (!common::RefPackDecompress(file, layout)) return fail("the layout of its HUD is damaged");
    file = layout;
  }
  std::vector<u8> unpacked;
  std::span<const u8> textures = files.textures;
  if (common::IsRefPack(textures)) {
    if (!common::RefPackDecompress(textures, unpacked)) return fail("the pictures of its HUD are damaged");
    textures = unpacked;
  }
  std::vector<common::ShapeImage> sheets;
  if (!common::ReadShapeFile(textures, sheets)) return fail("the pictures of its HUD can't be read");

  const Bytes d(file);
  const size_t table = d.U32(0x10);  // cUITextureBank::setData
  const u32 count = d.U32(table);
  if (!d.Has(table + 4, size_t{count} * 24)) return fail("the layout of its HUD is damaged");
  std::unordered_map<u32, i32> used;  // a sheet, and the picture it became
  for (size_t part = 0; part < kParts; ++part) {
    const u32 name = NameHash(kNames[part]);
    for (u32 i = 0; i < count; ++i) {
      const size_t at = table + 4 + size_t{i} * 24;
      const u32 sheet = d.U8(at + 5);
      if (d.U32(at) != name || sheet >= sheets.size() || sheets[sheet].image.Empty()) continue;
      const auto [it, added] = used.try_emplace(sheet, static_cast<i32>(hud->pictures.size()));
      if (added) {
        Image image = sheets[sheet].image;
        if (sheets[sheet].storedAlpha) Widen(image);
        hud->pictures.push_back(std::move(image));
      }
      const Piece piece{it->second, Vec2(d.F32(at + 8), d.F32(at + 12)), Vec2(d.F32(at + 16), d.F32(at + 20))};
      const auto inside = [](Vec2 p) { return p.x >= 0.0f && p.x <= 1.0f && p.y >= 0.0f && p.y <= 1.0f; };
      if (inside(piece.from) && inside(piece.to)) hud->parts[part] = piece;
      break;
    }
    if (hud->parts[part].picture < 0) return fail("a picture of its HUD is missing");
  }
  return hud;
}

}  // namespace ssx::games::ssx3
