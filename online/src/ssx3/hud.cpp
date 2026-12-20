// SSX 3's race HUD. Ported from the decomp's fe/ovstatehud.cpp and its part in inline/ovstatehud_21CBA0.cpp (where everything
// goes and how it moves), fe/hudradar.cpp (how far down the course they are), fe/all_in_one_fe2.cpp (names and colours),
// ui/uiengine.cpp (the pictures' places in their sheets) and render/font.cpp. The pictures and letters are the install's.
//
// What it says of tricks, ubers and crashes is kept by scoring.cpp.
//
// Not here yet: the places of other riders, and what comes with events other than races.
#include "hud.h"

#include "bytes.h"
#include "scoring.h"

#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <numbers>
#include <optional>
#include <unordered_map>

namespace ssx::online::ssx3 {
namespace {

using online::HudQuad;
using online::HudView;

constexpr Color kWhite(1, 1, 1, 1);
constexpr Color kRed(1, 0, 0), kYellow(1, 1, 0);
constexpr Color kLow(1, 0.798826f, 0), kMiddle(0.92305f, 0.343117f, 0, 0.988671f), kHigh(0.782812f, 0.061719f, 0.039844f);  // the boost meter's
constexpr Color kEarned(0.327342f, 1, 0.353905f), kEarnedAgain(1, 0.061f, 0.039f), kGrown(0.5f, 1, 0.5f);  // points, as they pop
constexpr std::array<Color, 5> kStars{Color(1, 0.799998f, 0), Color(0.958984f, 0.614379f, 0), Color(0.928515f, 0.339984f, 0), Color(0.873825f, 0.249317f, 0.017578f), Color(0.784374f, 0.061328f, 0.039453f)};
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

// How much bigger something is that has just changed, `t` of the way through showing it.
float Pop(float t, float by) { return std::sin(t * 4.0f * std::numbers::pi_v<float>) * by * (1.0f - t * t) + 1.0f; }

Color Faded(Color c, float by) { return {c.r, c.g, c.b, c.a * std::clamp(by, 0.0f, 1.0f)}; }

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
  if (!games::common::DecodeRawShape({.format = 1, .width = width, .height = height, .pixels = file.subspan(shape + 16, bytes), .palette = palette}, sheet)) return false;
  Widen(sheet);
  for (u32 i = 0; i < count; ++i) {
    const size_t at = table + size_t{i} * 12;
    const auto small = [&](size_t k) { return static_cast<float>(static_cast<i8>(d.U8(at + k))); };
    const Font::Glyph g{Vec2(d.U8(at + 2), d.U8(at + 3)), Vec2(static_cast<float>(d.U16(at + 4)), static_cast<float>(d.U16(at + 6))), Vec2(small(9), small(10)), small(8)};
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
  kFullStemTop, kFullStemMiddle, kFullStemBottom, kGlowStemTop, kGlowStemMiddle, kGlowStemBottom,
  kLetterPlate, kStar, kComboPlate, kCombo1, kCombo2, kCombo3, kCombo4, kMeterEnd, kMeterMiddle, kSquare, kLeftShoulder, kRightShoulder, kStyleBonus, kMonster, kOffLimits, kParts
};
constexpr std::array<const char*, kParts> kNames{
    "go", "nm1w", "nm2w", "nm3w", "Sphere", "fini", "switch", "radarline", "radar1P ply", "chkstart",
    "Empty Coil Top", "Empty Coil Mid Stacker", "Empty Coil Bottom", "Empty Stem BG Top", "Empty Stem BG Mid Stacker", "Empty Stem BG Bottom",
    "White Coil Top", "White Coil Mid Stacker", "White Coil Bottom", "White Stem Fill Top", "White Stem Fill Mid Stacker", "White Stem Fill Bottom",
    "White Stem BG Top", "White Stem BG Mid Stacker", "White Stem BG Bottom",
    "ubercharbkgd", "ptstar", "cc_bg", "cc_25", "cc_50", "cc_75", "cc_100", "Wipeout Bar Cap", "Wipeout Bar Mid", "square NML", "bsl1", "bsr1", "stylebonus", "monster trick", "Off Limits"};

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
  void Beside(float x) { shift_ = Shift(x); }
  // For what flies from the one at `from` to the one at `to`.
  void Between(float from, float to, float part) { shift_ = Shift(from) + (Shift(to) - Shift(from)) * part; }

  void Quad(const Piece& piece, Vec2 at, Vec2 size, Color colour, i32 layer) {
    if (colour.a <= 0.0f) return;
    out_.push_back({piece.picture, Vec2(at.x + shift_, at.y), size, piece.from, piece.to, colour, layer});
  }

  // cFont::textExtent: how far it reaches, with its shadow.
  static Vec2 Extent(const Font& font, std::string_view text, float scale, float shadow) { return Extent(font, text, Vec2(scale, scale), shadow); }
  static Vec2 Extent(const Font& font, std::string_view text, Vec2 scale, float shadow) {
    float x = 0.0f, left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
    while (!text.empty()) {
      const Font::Glyph* g = font.Find(NextLetter(text));
      if (!g) continue;
      left = std::min(left, x + g->offset.x * scale.x);
      top = std::min(top, g->offset.y * scale.y);
      right = std::max(right, x + (g->offset.x + g->size.x) * scale.x);
      bottom = std::max(bottom, (g->offset.y + g->size.y) * scale.y);
      x += g->advance * scale.x;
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

  // An element of writing (cOVStateHUD1P::renderText): `side` and `edge` say where on it `at` is, 0 for its left or top to 1.
  // Gives where it went.
  Rect Write(const Font& font, std::string_view text, Vec2 at, Vec2 scale, float side, float edge, Color colour, i32 layer, float shadow = 2.0f) {
    const Vec2 size = Extent(font, text, scale, shadow);
    at = Vec2(at.x - size.x * side, at.y - size.y * edge);
    Text(font, text, at, scale, colour, layer, shadow);
    return {at.x, at.y, size.x, size.y};
  }

private:
  float Shift(float x) const { return x < 90.0f ? 0.0f : x > 540.0f ? extra_ : extra_ * 0.5f; }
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
  i32 glow = -1;            // the picture of a glow, if there is one
  bool exactTimes = false;  // port_time_milliseconds: minutes, seconds and thousandths

  const std::vector<Image>& Pictures() const override { return pictures; }

  void Draw(const HudView& v, std::vector<HudQuad>& out) const override {
    const size_t first = out.size();
    Drawing d(v.width, out);
    const bool finished = v.phase == online::RidePhase::Finished;
    // Details of this game are RideShow: its style makes no others.
    const RideShow* show = v.details && std::string_view(v.details->GameId()) == "ssx3" ? static_cast<const RideShow*>(v.details.get()) : nullptr;
    static const RideShow kNothing;
    if (!finished) {
      Boost(d, show ? *show : kNothing);
      Speed(d, v);
      if (show) Tricks(d, *show);
    }
    Way(d, v);
    d.Beside(320);
    if (finished) Finish(d, v);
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

  static const Effect* Find(const RideShow& show, Effect::Kind kind) {
    const auto it = std::find_if(show.effects.begin(), show.effects.end(), [kind](const Effect& e) { return e.kind == kind; });
    return it == show.effects.end() ? nullptr : &*it;
  }

  // renderGlow: brighter and darker as `frame` goes from 0 to 2. Its edges stay as wide however big it is.
  void Glow(Drawing& d, Color colour, Rect around, float frame, Vec2 scale, i32 layer) const {
    if (glow < 0) return;
    constexpr float kDim = 0.26035488f, kBright = 0.49998537f, kEdge = 36.0f;
    colour = Faded(colour, kDim + (kBright - kDim) * (frame > 1.0f ? 2.0f - frame : frame));
    const Vec2 size(around.w * scale.x, around.h * scale.y), at(around.x - (size.x - around.w) * 0.5f, around.y - (size.y - around.h) * 0.5f);
    struct Strip {
      float at, size, from, to;
    };
    const auto cut = [](float length) -> std::array<Strip, 3> {
      if (length <= kEdge * 2) return {{{0, length, 0, 1}, {}, {}}};
      return {{{0, kEdge, 0, 0.5f}, {kEdge, length - kEdge * 2, 0.5f, 0.5f}, {length - kEdge, kEdge, 0.5f, 1}}};
    };
    for (const Strip& x : cut(size.x)) {
      for (const Strip& y : cut(size.y)) {
        if (x.size > 0.0f && y.size > 0.0f) d.Quad({glow, Vec2(x.from, y.from), Vec2(x.to, y.to)}, Vec2(at.x + x.at, at.y + y.at), Vec2(x.size, y.size), colour, layer);
      }
    }
  }

  void Boost(Drawing& d, const RideShow& show) const {
    d.Beside(582);
    const auto part = [&](Effect::Kind kind, float otherwise) {
      const Effect* e = Find(show, kind);
      return e ? e->Part() : otherwise;
    };
    const Effect* added = Find(show, Effect::Kind::PointsAdded);
    const float wide = added ? Pop(added->Part(), 0.2f) : 1.0f, b = part(Effect::Kind::Boost, show.boost);
    // While there is time for ubers it all glows, in a colour that says how many were done.
    const Effect* ubers = Find(show, Effect::Kind::UberState);
    const bool glowing = show.uberGlow >= 0.0f && ubers;
    Color shine = kWhite;
    if (glowing) shine = ubers->data < 5 ? Color(1, 0.797643f, 0) : ubers->data < 10 ? Color(0.922267f, 0.341797f, 0) : Color(0.784764f, 0.060547f, 0.040625f);
    Meter(d, 1.0f, 8 * wide, glowing ? kGlowStemTop : kStemTop, shine, 11);
    Meter(d, part(Effect::Kind::BoostComing, show.boostComing), 4 * wide, kFullStemTop, glowing ? kWhite : kRed, 12);
    Meter(d, 1.0f, 50 * wide, kCoilTop, shine, 13);
    const Color colour = glowing ? kWhite : b <= 0.35004237f ? kLow : b < 0.45003298f ? Mixed(kLow, kMiddle, (b - 0.35004237f) * 10.000941f)
                       : b <= 0.74995935f ? kMiddle : b < 0.84994996f ? Mixed(kMiddle, kHigh, (b - 0.74995935f) * 10.000941f) : kHigh;
    Meter(d, b, 50 * wide, kFullCoilTop, colour, 14);
    const float turned = !glowing ? 1.0f : show.uberGlow < 1.0f ? show.uberGlow : 2.0f - show.uberGlow;  // the ball turns
    d.Quad(parts[kSphere], Vec2(582 - 16 * turned, 111), Vec2(32 * turned, 32), shine, 10);
    if (glowing) {
      constexpr float kOver = 17.00097847f;
      Glow(d, shine, Rect(582 - 16 * turned - kOver, 111 - kOver, 32 * turned + kOver * 2, 32 + kOver * 2), show.uberGlow, Vec2(1, 1), 10);
      Glow(d, shine, Rect(582 - 25 * wide, 150, 50 * wide, 242), show.uberGlow, Vec2(1.5807327f, 1.02967143f), 10);
      Glow(d, shine, Rect(582 - 4 * wide, 150, 8 * wide, 242), show.uberGlow, Vec2(3.8958261f, 1.18724489f), 10);
    }

    // The letters (renderUberChar): those earned, those being earned, turning, and the rest, unlit.
    size_t letter = 0;
    enum class Lit { No, Soon, Yes };
    const auto write = [&](float plateX, float size, Lit lit, i32 layer) {
      constexpr std::array<Vec2, 9> kLetters{{{558, 90}, {574, 90}, {590, 90}, {606, 90}, {550, 68}, {566, 68}, {582, 68}, {598, 68}, {614, 68}}};
      if (letter >= kLetters.size()) return;
      const Vec2 at = kLetters[letter];
      d.Text(numbers, std::string_view("UBERSUPER").substr(letter++, 1), Vec2(at.x - 6 * size, at.y - 9 * size), Vec2(12.0f / 18.0f * size, size), lit == Lit::Yes ? Color(0, 0.4f, 0.65098f) : Color(1, 1, 1, 0.4f), 12 + layer, 0.0f);
      if (lit == Lit::No) return;
      const Vec2 plate(14 * size * plateX, 20 * size);
      d.Quad(parts[kLetterPlate], Vec2(at.x - plate.x * 0.5f, at.y - plate.y * 0.5f), plate, kWhite, 11 + layer);
      if (lit == Lit::Yes && glowing) Glow(d, shine, Rect(at.x - plate.x * 0.5f, at.y - plate.y * 0.5f, plate.x, plate.y), show.uberGlow, Vec2(3.4f, 3.4f), 10 + layer);
    };
    if (const Effect* e = Find(show, Effect::Kind::BuildUber)) {
      const float t = e->Part();
      for (int k = 0; k < e->data; ++k) {
        const float from = static_cast<float>(k) / 9.0f, to = static_cast<float>(k + 1) / 9.0f;
        if (t < from) break;
        write(1.0f, t < to ? (to - t) * 1.8001313f + 1.0f : 1.0f, Lit::Yes, t < to ? 2 : 0);  // the newest comes down from nearer
      }
    }
    if (const Effect* e = Find(show, Effect::Kind::AirUber); e && show.uberSpin >= 0.0f) {
      for (int k = 0; k < e->data; ++k) write(std::abs(show.uberSpin - 0.5f) * 2.0f, 1.0f, Lit::Soon, 0);
    }
    while (letter < 9) write(1.0f, 1.0f, Lit::No, 0);
    d.Quad(parts[kSwitch], Vec2(571, 397), Vec2(24, 22), Color(1, 1, 1, show.backwards ? 1.0f : 0.2f), 11);
  }

  // renderTrickLevel: stars for how good it is, around `middle`.
  void Stars(Drawing& d, int count, Vec2 middle, float scale, float alpha) const {
    if (count <= 0) return;
    count = std::min(count, static_cast<int>(kStars.size()));
    const float size = 40.0f * scale, step = 42.0f * scale;
    Vec2 at(middle.x - (size * static_cast<float>(count) + 2.0f * scale * static_cast<float>(count - 1)) * 0.5f, middle.y - size * 0.5f);
    for (int i = 0; i < count; ++i, at.x += step) d.Quad(parts[kStar], at, Vec2(size, size), Faded(kStars[static_cast<size_t>(count - 1)], alpha), 10);
  }

  // Points on their way up to the total (the renderText between two elements). Gives where they are.
  Rect Fly(Drawing& d, std::string_view what, Vec2 from, float fromScale, float edge, float part, float pop, Color colour) const {
    constexpr Vec2 kTo(620, 20);
    constexpr float kToScale = 1.3f;
    const Vec2 size = Drawing::Extent(numbers, what, 1.0f, 0.0f);
    const float start = fromScale * pop, end = kToScale * pop, scale = start + (end - start) * part;
    const Vec2 a(from.x - size.x * start * 0.5f, from.y - size.y * start * edge), b(kTo.x - size.x * end, kTo.y);
    const Vec2 at = a + (b - a) * part;
    d.Between(from.x, kTo.x, part);
    d.Text(numbers, what, at, Vec2(scale, scale), Faded(colour, 1.0f - part), 10, 0.0f);
    return {at.x, at.y, size.x * scale, size.y * scale};
  }

  // renderExplodeText: the points of a spoilt trick fly apart as they fall.
  void Burst(Drawing& d, const Effect& e, Vec2 from, float fromScale, i32 layer) const {
    const float t = e.Part(), scale = fromScale + (1.2f - fromScale) * t, width = Drawing::Extent(numbers, e.text, 1.0f, 0.0f).x;
    Vec2 at(320.0f - width * 0.5f, from.y + (480.0f - from.y) * t * t);
    const int length = static_cast<int>(e.text.size());
    for (int i = 0; i < length; ++i) {
      const char c = e.text[static_cast<size_t>(i)];
      const int side = i - length / 2, far = std::max(std::abs(side), 1);
      const float dx = static_cast<float>(far * (c & 0xF) * 4 & 0x7F) * (side < 0 ? -1.0f : 1.0f), dy = -static_cast<float>(far * 2 * ((c & 0x7F) >> 1) * 5 & 0x7F);
      d.Text(numbers, std::string_view(&c, 1), Vec2(at.x + t * dx, at.y + t * dy), Vec2(scale, scale), Color(1, 1, 1, 1.0f - t), layer, 0.0f);
      if (const Font::Glyph* g = numbers.Find(static_cast<u8>(c))) at.x += (g->offset.x + g->size.x) * scale;
    }
  }

  // The chain of tricks: how many, what they add up to, and how long until that is theirs.
  void Combo(Drawing& d, const Effect& e) const {
    const float t = e.Part(), pop = t < 1.0f ? Pop(t, 0.2f) : 1.0f;
    const Color colour = t < 1.0f ? kGrown : kWhite;
    const Vec2 scale(0.7f * pop, 0.7f * pop);
    const bool chain = e.data >= 2;
    float size = 0.0f, right = 0.0f;
    if (chain) {
      const Rect count = d.Write(numbers, std::format("{}X", e.data), Vec2(320, 64), Vec2(scale.x * 2.0f, scale.y * 2.4f), 1.0f, 0.5f, colour, 16);
      size = count.h;
      right = 320.0f - 4.0f - count.w;
    }
    const float side = chain ? 0.0f : 0.5f;
    const Rect points = d.Write(numbers, std::format("+{}", e.number), Vec2(320, 65), scale, side, 0.0f, colour, 16);
    const Rect word = d.Write(numbers, "Combo", Vec2(320, 65.0f - points.h), scale, side, 0.0f, colour, 16);
    if (!chain) size = word.h * 2.4f, right = 320.0f - 16.0f - word.w * 0.5f;
    const Vec2 at(right - size, 65.0f - size * 0.5f);
    d.Quad(parts[kComboPlate], at, Vec2(size, size), kWhite, 16);
    if (e.more >= 0 && e.more <= 3) d.Quad(parts[kCombo1 + static_cast<size_t>(3 - e.more)], at, Vec2(size, size), kWhite, 17);
  }

  // drawTextPictLine: a line of writing with pictures of buttons in it, standing on `bottom`.
  struct Word {
    std::string_view text;
    size_t part = kParts;  // a picture instead
    Vec2 size;
  };
  void Help(Drawing& d, std::initializer_list<Word> words, float bottom) const {
    constexpr float kScale = 0.7f;
    float width = 0.0f, height = text.height * kScale;
    const auto wide = [&](const Word& w) { return w.part < kParts ? w.size.x : Drawing::Extent(text, w.text, kScale, 2.0f).x; };
    for (const Word& w : words) width += wide(w), height = std::max(height, w.size.y);
    float x = 320.0f - width * 0.5f;
    const float middle = bottom - height * 0.5f;
    for (const Word& w : words) {
      if (w.part < kParts) d.Quad(parts[w.part], Vec2(x, middle - w.size.y * 0.5f), w.size, kWhite, 10);
      else d.Text(text, w.text, Vec2(x, middle - text.height * kScale * 0.5f), kScale, kWhite, 10);
      x += wide(w);
    }
  }

  // renderWipeoutMeter: how much of a crash is shaken off.
  void Recovering(Drawing& d, float fill, float pop, float alpha) const {
    const Color white(1, 1, 1, alpha);
    const Vec2 size(154 * pop, 12 * pop);
    const float button = 20 * pop, end = 9 * pop, edge = 3 * pop, y = 448 - size.y * 0.5f;
    float x = 320 - size.x * 0.5f;
    d.Quad(parts[kSquare], Vec2(x, 448 - button * 0.5f), Vec2(button, button), white, 10);
    x += button + 3 * pop;
    const float width = size.x - button - 3 * pop;
    d.Quad(parts[kMeterEnd], Vec2(x, y), Vec2(end, size.y), white, 10);
    d.Quad(parts[kMeterMiddle], Vec2(x + end, y), Vec2(width - end * 2, size.y), white, 10);
    Piece other = parts[kMeterEnd];
    std::swap(other.from.x, other.to.x);
    d.Quad(other, Vec2(x + width - end, y), Vec2(end, size.y), white, 10);
    if (fill > 0.0f) d.Quad({}, Vec2(x + edge, y + edge), Vec2((width - edge * 2) * std::min(fill, 1.0f), size.y - edge * 2), Faded(kRed, alpha), 11);
  }

  // cFont::textSmartLimit and renderMultiText: as many lines as it takes, the last of them on `bottom`.
  void Wrapped(Drawing& d, std::string_view what, float bottom, float scale, float room, Color colour, i32 layer) const {
    std::vector<std::string_view> lines;
    while (!what.empty() && lines.size() < 5) {
      size_t end = what.size();
      while (Drawing::Extent(text, what.substr(0, end), scale, 2.0f).x > room) {
        const size_t space = what.substr(0, end).rfind(' ');
        if (space == std::string_view::npos || space == 0) break;
        end = space;
      }
      lines.push_back(what.substr(0, end));
      what.remove_prefix(std::min(what.size(), end + 1));
    }
    const float step = text.height * scale;
    float y = bottom - step * static_cast<float>(lines.size());
    for (const std::string_view line : lines) {
      d.Centred(text, line, Vec2(320, y), scale, colour, layer);
      y += step;
    }
  }

  // What tricks earn, how they went and what to do about it (onRender2D, its effects).
  void Tricks(Drawing& d, const RideShow& show) const {
    using Kind = Effect::Kind;
    constexpr Vec2 kMiddle1(320, 100);
    const auto same = [](float v) { return Vec2(v, v); };
    const Effect *recovered = Find(show, Kind::Recovered), *crashed = Find(show, Kind::Recover), *added = Find(show, Kind::PointsAdded);
    const Effect* offLimits = Find(show, Kind::OffLimits);
    const auto banner = [&](size_t part, float width) { d.Quad(parts[part], Vec2(320 - width * 0.5f, 172), Vec2(width, 36), kWhite, 10); };
    for (const Effect& e : show.effects) {
      const float t = e.Part();
      d.Beside(320);
      switch (e.kind) {
        case Kind::TotalPoints: {
          d.Beside(620);
          d.Write(numbers, std::to_string(e.number), Vec2(620, 20), same(1.3f * (added ? Pop(added->Part(), 0.2f) : 1.0f)), 1.0f, 0.0f, added ? kEarned : kWhite, 19);
          break;
        }
        case Kind::TrickName:
          if (!recovered && !crashed) Wrapped(d, e.text, 450, 0.7f, 360, kYellow, 10);
          break;
        case Kind::TrickPoints:
          d.Write(numbers, e.text, kMiddle1, same(1.2f), 0.5f, 0.5f, kWhite, 18);
          Stars(d, e.data, kMiddle1, show.levelUp >= 0.0f ? Pop(show.levelUp, 0.2f) : 1.0f, 1.0f);
          break;
        case Kind::EarnPoints:
        case Kind::EarnRepeatPoints: {
          constexpr float kPops = 0.20715196f;
          const bool again = e.kind == Kind::EarnRepeatPoints;
          const float pop = t < kPops ? Pop(t / kPops, 0.2f) : 1.0f;
          const Color colour = t < kPops ? (again ? kEarnedAgain : kEarned) : again ? Mixed(Color(1, 0.8f, 0), kWhite, t) : kWhite;
          const Rect at = Fly(d, e.text, kMiddle1, 1.2f, 0.5f, t, pop, colour);
          Stars(d, e.data, Vec2(at.x + at.w * 0.5f, at.y + at.h * 0.5f), pop, 1.0f - t);
          break;
        }
        case Kind::EarnCombo: {
          constexpr float kPops = 0.3f;
          const float pop = t < kPops ? Pop(t / kPops, 0.2f) : 1.0f;
          const Color colour = t < kPops ? kGrown : kWhite;
          const Rect at = Fly(d, e.text, Vec2(320, 80), 0.9f, 1.0f, t, pop, colour);
          d.Beside(320);
          if (t < kPops * 2) d.Write(numbers, std::format("{}X Combo", e.data), Vec2(320, 80 - at.h), same(0.9f * pop), 0.5f, 1.0f, Faded(colour, t > kPops ? 2.0f - t / kPops : 1.0f), 16, 0.0f);
          break;
        }
        case Kind::ComboPoints: Combo(d, e); break;
        case Kind::BonusPoints: {
          const float pop = t < 1.0f ? Pop(t, 0.2f) : 1.0f;
          const Color colour = t < 1.0f ? kGrown : kWhite;
          d.Write(numbers, std::format("+{}", e.number), Vec2(320, 150), same(0.7f * pop), 0.5f, 1.0f, colour, 16);
          d.Quad(parts[kStyleBonus], Vec2(320 - 30.5f * pop, 152), Vec2(61 * pop, 29 * pop), colour, 16);
          break;
        }
        case Kind::LosePoints: Burst(d, e, kMiddle1, 1.2f, 10); break;
        case Kind::LoseCombo: Burst(d, e, Vec2(320, 65), 0.7f, 16); break;
        case Kind::LoseBonus: Burst(d, e, Vec2(320, 150), 0.7f, 16); break;
        case Kind::StyleLabel: d.Write(text, e.text, Vec2(370, 164), same(0.6f), 0.0f, 0.5f, kWhite, 12); break;
        case Kind::BigAir:
        case Kind::LongRail:
        case Kind::LongGrab:
          d.Write(text, e.kind == Kind::BigAir ? "BIG AIR" : e.kind == Kind::LongRail ? "LONG RAIL" : "LONG GRAB", Vec2(270, 164), same(0.6f), 1.0f, 0.5f, kWhite, 12);
          break;
        case Kind::OffLimits: banner(kOffLimits, 114); break;
        case Kind::MonsterTrick:
          if (!offLimits) banner(kMonster, 132);
          break;
        case Kind::Recovered: d.Write(text, "RECOVERED!", Vec2(320, 435), same(0.8f), 0.5f, 1.0f, kWhite, 10); break;
        default: break;
      }
    }
    d.Beside(320);
    if (recovered) {
      constexpr float kPops = 0.30002192f, kFades = 0.29996312f, kGone = 0.50003684f;
      const float t = recovered->Part();
      Recovering(d, 1.0f, t < kPops ? Pop(t / kPops, 0.15003453f) : 1.0f, std::clamp((kGone - t) / (kGone - kFades), 0.0f, 1.0f));
    } else if (crashed) {
      Recovering(d, crashed->Part(), 1.0f, 1.0f);
      Help(d, {{"RECOVER = "}, {{}, kSquare, Vec2(21, 20)}}, 435);
    } else if (show.uberGlow >= 0.0f && !Find(show, Kind::TrickName)) {
      Help(d, {{"UBER TRICK = "}, {{}, show.otherHelp ? kRightShoulder : kLeftShoulder, Vec2(28, 16)}, {" + "}, {{}, kSquare, Vec2(21, 20)}}, 460);
    }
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
      d.Centred(text, line, Vec2(320, y), scale, kYellow, 27);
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
  if (games::common::IsRefPack(file)) {
    if (!games::common::RefPackDecompress(file, layout)) return fail("the layout of its HUD is damaged");
    file = layout;
  }
  std::vector<u8> unpacked;
  std::span<const u8> textures = files.textures;
  if (games::common::IsRefPack(textures)) {
    if (!games::common::RefPackDecompress(textures, unpacked)) return fail("the pictures of its HUD are damaged");
    textures = unpacked;
  }
  std::vector<games::common::ShapeImage> sheets;
  if (!games::common::ReadShapeFile(textures, sheets)) return fail("the pictures of its HUD can't be read");

  if (std::vector<games::common::ShapeImage> effects; !files.effects.empty() && games::common::ReadShapeFile(files.effects, effects)) {
    if (const games::common::ShapeImage* shape = games::common::FindShape(effects, "part"); shape && !shape->image.Empty()) {
      hud->glow = static_cast<i32>(hud->pictures.size());
      hud->pictures.push_back(shape->image);
      if (shape->storedAlpha) Widen(hud->pictures.back());
    }
  }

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

}  // namespace ssx::online::ssx3
