#include "ssx/render/button_pictures.h"

#include "ssx/core/math.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string_view>
#include <utility>
#include <vector>

#include "stb_truetype.h"

namespace ssx::render {
namespace {

// Shapes are given by how far a point is from their edge (negative inside), which gives smooth edges at any size.
float Circle(Vec2 p, Vec2 centre, float radius) {
  const Vec2 d = p - centre;
  return std::sqrt(d.x * d.x + d.y * d.y) - radius;
}

float RoundBox(Vec2 p, Vec2 centre, Vec2 half, float radius) {
  const float x = std::fabs(p.x - centre.x) - half.x + radius, y = std::fabs(p.y - centre.y) - half.y + radius;
  const float ox = std::max(x, 0.0f), oy = std::max(y, 0.0f);
  return std::sqrt(ox * ox + oy * oy) + std::min(std::max(x, y), 0.0f) - radius;
}

float Line(Vec2 p, Vec2 a, Vec2 b, float thickness) {
  const Vec2 ab = b - a, ap = p - a;
  const float length = ab.x * ab.x + ab.y * ab.y;
  const float t = length > 0.0f ? std::clamp((ap.x * ab.x + ap.y * ab.y) / length, 0.0f, 1.0f) : 0.0f;
  const Vec2 d = ap - ab * t;
  return std::sqrt(d.x * d.x + d.y * d.y) - thickness * 0.5f;
}

// A convex shape, corners clockwise as seen (y down).
template <size_t N>
float Polygon(Vec2 p, const std::array<Vec2, N>& corners) {
  float most = -1e9f;
  for (size_t i = 0; i < N; ++i) {
    const Vec2 a = corners[i], b = corners[(i + 1) % N];
    const Vec2 e = b - a;
    const float length = std::sqrt(e.x * e.x + e.y * e.y);
    most = std::max(most, ((p.x - a.x) * e.y - (p.y - a.y) * e.x) / length);
  }
  return most;
}

const Color kEdge = Color::Hex(0x08090B), kBody = Color::Hex(0x23262C), kLight = Color::Hex(0xF2F4F7), kDim = Color::Hex(0x7D838D);

struct Painter {
  Image image;
  std::span<const u8> font;
  Vec2 size, centre;
  float unit;  // half the shorter side: what the shapes are measured in

  Painter(u32 width, u32 height, std::span<const u8> letters) : font(letters) {
    image.width = width;
    image.height = height;
    image.rgba.assign(static_cast<size_t>(width) * height * 4, 0);
    size = Vec2(static_cast<float>(width), static_cast<float>(height));
    centre = size * 0.5f;
    unit = std::min(size.x, size.y) * 0.5f;
  }

  void Blend(size_t at, const Color& colour, float cover) {
    u8* px = &image.rgba[at * 4];
    const float a = colour.a * std::clamp(cover, 0.0f, 1.0f);
    if (a <= 0.0f) return;
    const float under = static_cast<float>(px[3]) / 255.0f, out = a + under * (1.0f - a);
    const float rgb[3] = {colour.r, colour.g, colour.b};
    for (int c = 0; c < 3; ++c) {
      const float v = (rgb[c] * a + static_cast<float>(px[c]) / 255.0f * under * (1.0f - a)) / out;
      px[c] = static_cast<u8>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
    }
    px[3] = static_cast<u8>(std::lround(out * 255.0f));
  }

  // `distance` of a point, in units from the middle, to the shape's edge.
  template <class Distance>
  void Fill(const Color& colour, Distance distance) {
    for (u32 y = 0; y < image.height; ++y) {
      for (u32 x = 0; x < image.width; ++x) {
        const Vec2 p((static_cast<float>(x) + 0.5f - centre.x) / unit, (static_cast<float>(y) + 0.5f - centre.y) / unit);
        Blend(static_cast<size_t>(y) * image.width + x, colour, 0.5f - distance(p) * unit);
      }
    }
  }

  // Text in the middle of `at` (units), as large as `room` (half its width and height) allows.
  void Text(std::string_view text, Vec2 at, Vec2 room, const Color& colour) {
    stbtt_fontinfo info;
    if (text.empty() || font.empty() || !stbtt_InitFont(&info, font.data(), stbtt_GetFontOffsetForIndex(font.data(), 0))) return;
    int x0, y0, x1, y1;
    stbtt_GetCodepointBox(&info, 'H', &x0, &y0, &x1, &y1);  // letters are centred by the height of a capital
    const float capital = static_cast<float>(y1);
    float advance = 0.0f;
    const auto step = [&](size_t i) {
      int width, bearing;
      stbtt_GetCodepointHMetrics(&info, static_cast<u8>(text[i]), &width, &bearing);
      const int kern = i + 1 < text.size() ? stbtt_GetCodepointKernAdvance(&info, static_cast<u8>(text[i]), static_cast<u8>(text[i + 1])) : 0;
      return static_cast<float>(width + kern);
    };
    for (size_t i = 0; i < text.size(); ++i) advance += step(i);
    if (capital <= 0.0f || advance <= 0.0f) return;
    const float scale = std::min(room.y * 2.0f * unit / capital, room.x * 2.0f * unit / advance);
    float pen = centre.x + at.x * unit - advance * scale * 0.5f;
    const float base = centre.y + at.y * unit + capital * scale * 0.5f;
    for (size_t i = 0; i < text.size(); ++i) {
      int w = 0, h = 0, left = 0, top = 0;
      const float whole = std::floor(pen);
      u8* glyph = stbtt_GetCodepointBitmapSubpixel(&info, scale, scale, pen - whole, 0.0f, static_cast<u8>(text[i]), &w, &h, &left, &top);
      for (int y = 0; glyph && y < h; ++y) {
        for (int x = 0; x < w; ++x) {
          const int px = static_cast<int>(whole) + left + x, py = static_cast<int>(std::lround(base)) + top + y;
          if (px < 0 || py < 0 || px >= static_cast<int>(image.width) || py >= static_cast<int>(image.height)) continue;
          Blend(static_cast<size_t>(py) * image.width + static_cast<size_t>(px), colour, static_cast<float>(glyph[y * w + x]) / 255.0f);
        }
      }
      stbtt_FreeBitmap(glyph, nullptr);
      pen += step(i) * scale;
    }
  }

  // A round button: a dark rim, so that it can be seen on anything, and a face lit a little from above.
  void Disc(const Color& face, float radius = 0.96f, Vec2 at = Vec2(0, 0)) {
    Fill(kEdge, [&](Vec2 p) { return Circle(p, at, radius); });
    Fill(Color::Lerp(face, Color(1, 1, 1, 1), 0.22f), [&](Vec2 p) { return Circle(p, at, radius - 0.08f); });
    Fill(face, [&](Vec2 p) { return Circle(p, at + Vec2(0, 0.05f), radius - 0.12f); });
  }

  // A plate `half` in size, for shoulder buttons.
  void Plate(const Color& face, Vec2 half, float radius) {
    Fill(kEdge, [&](Vec2 p) { return RoundBox(p, Vec2(0, 0), half, radius); });
    Fill(Color::Lerp(face, Color(1, 1, 1, 1), 0.25f), [&](Vec2 p) { return RoundBox(p, Vec2(0, 0), half - Vec2(0.08f, 0.08f), radius - 0.08f); });
    Fill(face, [&](Vec2 p) { return RoundBox(p, Vec2(0, 0.04f), half - Vec2(0.12f, 0.12f), radius - 0.12f); });
  }

  // How far shapes reach sideways and up, in units: 1 along the shorter side.
  Vec2 Reach() const { return Vec2(size.x * 0.5f / unit, size.y * 0.5f / unit); }
};

void SonySign(Painter& p, PromptButton button) {
  constexpr float kThick = 0.15f;
  const auto draw = [&](Color colour, auto distance) { p.Fill(colour, distance); };
  switch (button) {
    case PromptButton::South:
      draw(Color::Hex(0x8FB2F2), [](Vec2 q) { return std::min(Line(q, Vec2(-0.4f, -0.4f), Vec2(0.4f, 0.4f), kThick), Line(q, Vec2(-0.4f, 0.4f), Vec2(0.4f, -0.4f), kThick)); });
      break;
    case PromptButton::East:
      draw(Color::Hex(0xF4776F), [](Vec2 q) { return std::fabs(Circle(q, Vec2(0, 0), 0.45f)) - kThick * 0.5f; });
      break;
    case PromptButton::West:
      draw(Color::Hex(0xEE9BD2), [](Vec2 q) { return std::fabs(RoundBox(q, Vec2(0, 0), Vec2(0.4f, 0.4f), 0.02f)) - kThick * 0.5f; });
      break;
    default: {
      const Vec2 a(0, -0.52f), b(0.5f, 0.35f), c(-0.5f, 0.35f);
      draw(Color::Hex(0x5BD6AE), [=](Vec2 q) { return std::min({Line(q, a, b, kThick), Line(q, b, c, kThick), Line(q, c, a, kThick)}); });
      break;
    }
  }
}

// Which way a button of the D-pad points.
Vec2 Towards(PromptButton button) {
  switch (button) {
    case PromptButton::Up: return Vec2(0, -1);
    case PromptButton::Down: return Vec2(0, 1);
    case PromptButton::Left: return Vec2(-1, 0);
    default: return Vec2(1, 0);
  }
}

void DrawArrow(Painter& p, PromptButton button, const Color& colour, float reach) {
  const Vec2 d = Towards(button), side(-d.y, d.x);
  const std::array<Vec2, 3> tip = {d * reach, side * (reach * 0.8f) - d * (reach * 0.65f), side * (-reach * 0.8f) - d * (reach * 0.65f)};
  p.Fill(colour, [&](Vec2 q) { return Polygon(q, tip) - 0.02f; });
}

void DrawDPad(Painter& p, ButtonSet set) {
  constexpr PromptButton kWays[] = {PromptButton::Up, PromptButton::Down, PromptButton::Left, PromptButton::Right};
  if (set == ButtonSet::PlayStation || set == ButtonSet::Switch) {  // four keys of their own
    for (const PromptButton way : kWays) {
      const Vec2 d = Towards(way), side(-d.y, d.x);
      if (set == ButtonSet::Switch) {
        p.Disc(kBody, 0.35f, d * 0.6f);
        const Vec2 at = d * 0.6f;
        const std::array<Vec2, 3> tip = {at + d * 0.16f, at + side * 0.14f - d * 0.1f, at - side * 0.14f - d * 0.1f};
        p.Fill(kLight, [&](Vec2 q) { return Polygon(q, tip); });
        continue;
      }
      const std::array<Vec2, 5> key = {d * 0.16f, d * 0.42f - side * 0.28f, d * 0.9f - side * 0.28f, d * 0.9f + side * 0.28f, d * 0.42f + side * 0.28f};
      p.Fill(kEdge, [&](Vec2 q) { return Polygon(q, key) - 0.06f; });
      p.Fill(Color::Hex(0xB9BEC7), [&](Vec2 q) { return Polygon(q, key); });
    }
    return;
  }
  if (set == ButtonSet::Xbox) p.Disc(kBody);
  const float reach = set == ButtonSet::Xbox ? 0.68f : 0.89f, wide = set == ButtonSet::Xbox ? 0.22f : 0.3f;
  const auto cross = [=](Vec2 q, float more) {
    return std::min(RoundBox(q, Vec2(0, 0), Vec2(reach + more, wide + more), 0.06f), RoundBox(q, Vec2(0, 0), Vec2(wide + more, reach + more), 0.06f));
  };
  p.Fill(kEdge, [&](Vec2 q) { return cross(q, 0.06f); });
  p.Fill(Color::Hex(0xB9BEC7), [&](Vec2 q) { return cross(q, 0.0f); });
  p.Fill(kDim, [](Vec2 q) { return Circle(q, Vec2(0, 0), 0.13f); });
}

void DrawStick(Painter& p, const Color& cap, std::string_view letter, const Color& ink) {
  p.Disc(kBody);
  p.Fill(kEdge, [](Vec2 q) { return Circle(q, Vec2(0, 0), 0.68f); });
  p.Fill(cap, [](Vec2 q) { return Circle(q, Vec2(0, 0), 0.62f); });
  p.Text(letter, Vec2(0, 0), Vec2(0.4f, 0.36f), ink);
}

// Signs that say more at a few millimetres than a word would: Space, Enter, Backspace, Tab and Shift, as on keyboards.
bool KeySign(Painter& p, std::string_view name, Vec2 at) {
  constexpr float kThick = 0.14f;
  const auto lines = [&](std::initializer_list<std::pair<Vec2, Vec2>> parts) {
    p.Fill(kBody, [&](Vec2 q) {
      float d = 1e9f;
      for (const auto& [a, b] : parts) d = std::min(d, Line(q, at + a, at + b, kThick));
      return d;
    });
  };
  if (name == "Space") {
    lines({{{-0.46f, -0.06f}, {-0.46f, 0.18f}}, {{-0.46f, 0.18f}, {0.46f, 0.18f}}, {{0.46f, 0.18f}, {0.46f, -0.06f}}});
  } else if (name == "Enter") {
    lines({{{0.4f, -0.34f}, {0.4f, 0.12f}}, {{0.4f, 0.12f}, {-0.42f, 0.12f}}, {{-0.42f, 0.12f}, {-0.16f, -0.14f}}, {{-0.42f, 0.12f}, {-0.16f, 0.38f}}});
  } else if (name == "Backspace") {
    lines({{{0.46f, 0.0f}, {-0.44f, 0.0f}}, {{-0.44f, 0.0f}, {-0.12f, -0.32f}}, {{-0.44f, 0.0f}, {-0.12f, 0.32f}}});
  } else if (name == "Tab") {
    lines({{{-0.46f, 0.0f}, {0.3f, 0.0f}}, {{0.3f, 0.0f}, {0.04f, -0.26f}}, {{0.3f, 0.0f}, {0.04f, 0.26f}}, {{0.46f, -0.32f}, {0.46f, 0.32f}}});
  } else if (name == "Shift") {
    lines({{{0.0f, -0.36f}, {0.4f, 0.02f}}, {{0.4f, 0.02f}, {0.17f, 0.02f}}, {{0.17f, 0.02f}, {0.17f, 0.3f}}, {{0.17f, 0.3f}, {-0.17f, 0.3f}},
           {{-0.17f, 0.3f}, {-0.17f, 0.02f}}, {{-0.17f, 0.02f}, {-0.4f, 0.02f}}, {{-0.4f, 0.02f}, {0.0f, -0.36f}}});
  } else {
    return false;
  }
  return true;
}

// A mouse, with what is meant lit up: "Left Mouse", "Right Mouse", "Middle Mouse", "Mouse 4", "Mouse 5" (the side ones),
// "Wheel Up", "Wheel Down", or "Mouse" for moving it. False for anything else.
bool DrawMouse(Painter& p, std::string_view name) {
  constexpr std::string_view kNames[] = {"Left Mouse", "Right Mouse", "Middle Mouse", "Mouse 4", "Mouse 5", "Wheel Up", "Wheel Down", "Mouse"};
  if (std::find(std::begin(kNames), std::end(kNames), name) == std::end(kNames)) return false;
  const Color lit = Color::Hex(0x2FB8FF);
  const Vec2 half(0.62f, 0.94f);
  const auto body = [&](Vec2 q, float less) { return RoundBox(q, Vec2(0, 0), half - Vec2(less, less), 0.6f - less); };
  p.Fill(kEdge, [&](Vec2 q) { return body(q, 0.0f); });
  p.Fill(kLight, [&](Vec2 q) { return body(q, 0.09f); });
  constexpr float kSplit = -0.08f;  // the buttons are above it
  const auto button = [&](float side) {
    p.Fill(lit, [&, side](Vec2 q) { return std::max({body(q, 0.09f), q.y - kSplit, -q.x * side}); });
  };
  if (name == "Left Mouse") button(-1.0f);
  if (name == "Right Mouse") button(1.0f);
  p.Fill(kEdge, [&](Vec2 q) { return std::max(body(q, 0.05f), std::min(Line(q, Vec2(-1, kSplit), Vec2(1, kSplit), 0.07f), Line(q, Vec2(0, -1), Vec2(0, kSplit), 0.07f))); });
  const bool wheel = name == "Middle Mouse" || name == "Wheel Up" || name == "Wheel Down";
  p.Fill(kEdge, [](Vec2 q) { return RoundBox(q, Vec2(0, -0.44f), Vec2(0.17f, 0.27f), 0.17f); });
  p.Fill(wheel ? lit : kDim, [](Vec2 q) { return RoundBox(q, Vec2(0, -0.44f), Vec2(0.1f, 0.2f), 0.1f); });
  if (name == "Mouse 4" || name == "Mouse 5") {
    p.Text(name.substr(6), Vec2(0, 0.38f), Vec2(0.36f, 0.27f), Color::Hex(0x0F7FBF));
    const float y = name == "Mouse 4" ? 0.2f : -0.08f;  // 4 is the one further back
    p.Fill(kEdge, [y](Vec2 q) { return RoundBox(q, Vec2(-0.62f, y), Vec2(0.13f, 0.18f), 0.08f); });
    p.Fill(lit, [y](Vec2 q) { return RoundBox(q, Vec2(-0.62f, y), Vec2(0.07f, 0.12f), 0.04f); });
  } else if (name == "Wheel Up" || name == "Wheel Down") {
    const float d = name == "Wheel Up" ? -1.0f : 1.0f;
    const Vec2 at(0.0f, 0.36f);
    std::array<Vec2, 3> tip = {at + Vec2(0, 0.25f * d), at + Vec2(0.28f, -0.18f * d), at + Vec2(-0.28f, -0.18f * d)};
    if (d > 0.0f) std::swap(tip[1], tip[2]);
    p.Fill(Color::Hex(0x0F7FBF), [&](Vec2 q) { return Polygon(q, tip) - 0.02f; });
  } else if (name == "Mouse") {
    p.Fill(Color::Hex(0x0F7FBF), [](Vec2 q) { return std::min(Line(q, Vec2(-0.28f, 0.36f), Vec2(0.28f, 0.36f), 0.1f), Line(q, Vec2(0, 0.08f), Vec2(0, 0.64f), 0.1f)); });
  }
  return true;
}

void DrawKey(Painter& p, std::string_view label);

// Four keys as they lie on a keyboard, one above three: up, left, down, right.
void DrawFourKeys(Painter& p, const std::array<std::string_view, 4>& labels) {
  const float side = 2.0f * p.unit * 0.33f;
  const Vec2 places[4] = {Vec2(0, -0.34f), Vec2(-0.65f, 0.34f), Vec2(0, 0.34f), Vec2(0.65f, 0.34f)};
  for (size_t i = 0; i < 4; ++i) {
    const u32 size = static_cast<u32>(side);
    if (size == 0) return;
    Painter key(size, size, p.font);
    DrawKey(key, labels[i]);
    const int left = static_cast<int>(p.centre.x + places[i].x * p.unit - side * 0.5f), top = static_cast<int>(p.centre.y + places[i].y * p.unit - side * 0.5f);
    for (u32 y = 0; y < size; ++y) {
      for (u32 x = 0; x < size; ++x) {
        const int px = left + static_cast<int>(x), py = top + static_cast<int>(y);
        if (px < 0 || py < 0 || px >= static_cast<int>(p.image.width) || py >= static_cast<int>(p.image.height)) continue;
        const u8* from = &key.image.rgba[(static_cast<size_t>(y) * size + x) * 4];
        p.Blend(static_cast<size_t>(py) * p.image.width + static_cast<size_t>(px),
                Color(from[0] / 255.0f, from[1] / 255.0f, from[2] / 255.0f, from[3] / 255.0f), 1.0f);
      }
    }
  }
}

// A key or a part of the mouse, by the platform layer's name for it (platform::KeyLabel).
void DrawKey(Painter& p, std::string_view label) {
  if (label.find('\t') != std::string_view::npos) {
    std::array<std::string_view, 4> four;
    for (std::string_view& name : four) {
      const size_t end = std::min(label.find('\t'), label.size());
      name = label.substr(0, end);
      label.remove_prefix(std::min(end + 1, label.size()));
    }
    DrawFourKeys(p, four);
    return;
  }
  if (DrawMouse(p, label)) return;

  Vec2 reach = p.Reach();
  reach.x = std::min(reach.x, label.size() > 1 ? 1.4f : 1.0f);
  const Vec2 half = reach * 0.96f;
  p.Fill(kEdge, [&](Vec2 q) { return RoundBox(q, Vec2(0, 0), half, 0.24f); });
  p.Fill(Color::Hex(0x9AA0AA), [&](Vec2 q) { return RoundBox(q, Vec2(0, 0), half - Vec2(0.08f, 0.08f), 0.18f); });
  const Vec2 top = half - Vec2(0.14f, 0.18f);
  p.Fill(kLight, [&](Vec2 q) { return RoundBox(q, Vec2(0, -0.08f), top, 0.14f); });

  constexpr std::pair<std::string_view, PromptButton> kArrows[] = {
      {"Up Arrow", PromptButton::Up}, {"Down Arrow", PromptButton::Down}, {"Left Arrow", PromptButton::Left}, {"Right Arrow", PromptButton::Right}};
  for (const auto& [name, way] : kArrows) {
    if (label != name) continue;
    DrawArrow(p, way, kBody, 0.42f);
    return;
  }
  if (KeySign(p, label, Vec2(0, -0.08f))) return;
  // Which of two (Left Shift), or what kind (Num 5, Page Up): small, over the rest.
  if (const size_t space = label.find(' '); space != std::string_view::npos) {
    p.Text(label.substr(0, space), Vec2(0, -0.52f), Vec2(top.x * 0.8f, 0.17f), kBody);
    label.remove_prefix(space + 1);
    if (!KeySign(p, label, Vec2(0, 0.2f))) p.Text(label, Vec2(0, 0.17f), Vec2(top.x * 0.9f, 0.34f), kBody);
    return;
  }
  if (label == "Insert") label = "Ins";
  if (label == "Delete") label = "Del";
  p.Text(label.empty() ? "?" : label, Vec2(0, -0.08f), Vec2(top.x * 0.9f, 0.46f), kBody);
}

struct Sign {
  std::string_view text;
  Color colour;
};

// The letters on the four face buttons, south, east, west, north, as SDL has them by position.
Sign FaceSign(ButtonSet set, PromptButton button) {
  const size_t i = static_cast<size_t>(button);
  if (set == ButtonSet::Xbox) {
    const Sign signs[] = {{"A", Color::Hex(0x7BD34E)}, {"B", Color::Hex(0xFF5A4C)}, {"X", Color::Hex(0x4FA3F7)}, {"Y", Color::Hex(0xFFC83A)}};
    return signs[i];
  }
  if (set == ButtonSet::Switch) {
    const Sign signs[] = {{"B", kLight}, {"A", kLight}, {"Y", kLight}, {"X", kLight}};
    return signs[i];
  }
  const Sign signs[] = {{"A", Color::Hex(0x12A08C)}, {"X", Color::Hex(0xB4B9C2)}, {"B", Color::Hex(0xD9333F)}, {"Y", Color::Hex(0xB4B9C2)}};
  return signs[i];
}

// What the shoulders are called: left, right, left trigger, right trigger. A GameCube controller has no left shoulder
// button; the ones made for the Switch have a ZL there.
std::string_view ShoulderName(ButtonSet set, PromptButton button) {
  constexpr std::string_view kNames[][4] = {{"L1", "R1", "L2", "R2"}, {"LB", "RB", "LT", "RT"}, {"L", "R", "ZL", "ZR"}, {"ZL", "Z", "L", "R"}};
  return kNames[static_cast<size_t>(set) - static_cast<size_t>(ButtonSet::PlayStation)][static_cast<size_t>(button) - static_cast<size_t>(PromptButton::LeftShoulder)];
}

void DrawMiddleButton(Painter& p, ButtonSet set, bool start) {
  if (set == ButtonSet::GameCube) {  // Start alone, small and round, with its name
    p.Disc(Color::Hex(0xB4B9C2));
    p.Text("START", Vec2(0, 0), Vec2(0.66f, 0.3f), kBody);
    return;
  }
  p.Disc(kBody);
  const auto bar = [&](Vec2 at, Vec2 half) { p.Fill(kLight, [=](Vec2 q) { return RoundBox(q, at, half, 0.05f); }); };
  if (set == ButtonSet::Switch) {
    bar(Vec2(0, 0), Vec2(0.45f, 0.1f));
    if (start) bar(Vec2(0, 0), Vec2(0.1f, 0.45f));
  } else if (start) {
    for (const float y : {-0.28f, 0.0f, 0.28f}) bar(Vec2(0, y), Vec2(0.42f, 0.075f));
  } else if (set == ButtonSet::Xbox) {  // two windows, one behind the other
    p.Fill(kLight, [](Vec2 q) { return std::fabs(RoundBox(q, Vec2(-0.12f, -0.12f), Vec2(0.32f, 0.26f), 0.04f)) - 0.05f; });
    p.Fill(kBody, [](Vec2 q) { return RoundBox(q, Vec2(0.14f, 0.14f), Vec2(0.4f, 0.34f), 0.04f); });
    p.Fill(kLight, [](Vec2 q) { return std::fabs(RoundBox(q, Vec2(0.14f, 0.14f), Vec2(0.32f, 0.26f), 0.04f)) - 0.05f; });
  } else {  // PlayStation's Select, a plain bar
    p.Fill(kLight, [](Vec2 q) { return std::fabs(RoundBox(q, Vec2(0, 0), Vec2(0.42f, 0.22f), 0.04f)) - 0.05f; });
  }
}

}  // namespace

Image DrawButtonPicture(ButtonSet set, PromptButton button, u32 width, u32 height, std::span<const u8> font, const std::string& keyLabel) {
  if (set == ButtonSet::Original || set >= ButtonSet::Count || button >= PromptButton::Count || width == 0 || height == 0) return {};
  if (set == ButtonSet::GameCube && button == PromptButton::Back) return {};
  Painter p(width, height, font);
  if (set == ButtonSet::Keyboard) {
    DrawKey(p, keyLabel);
    return std::move(p.image);
  }
  switch (button) {
    case PromptButton::South:
    case PromptButton::East:
    case PromptButton::West:
    case PromptButton::North:
      if (set == ButtonSet::PlayStation) {
        p.Disc(kBody);
        SonySign(p, button);
      } else {
        const Sign sign = FaceSign(set, button);
        const bool filled = set == ButtonSet::GameCube;  // coloured buttons, plain letters
        p.Disc(filled ? sign.colour : kBody);
        const bool pale = filled && (button == PromptButton::East || button == PromptButton::North);
        p.Text(sign.text, Vec2(0, 0), Vec2(0.6f, 0.46f), pale ? kBody : filled ? kLight : sign.colour);
      }
      break;
    case PromptButton::LeftShoulder:
    case PromptButton::RightShoulder:
    case PromptButton::LeftTrigger:
    case PromptButton::RightTrigger: {
      const bool trigger = button == PromptButton::LeftTrigger || button == PromptButton::RightTrigger;
      const bool purple = set == ButtonSet::GameCube && !trigger;
      const Vec2 reach = p.Reach();
      const Vec2 half(std::min(reach.x, 1.75f) * 0.96f, std::min(reach.y, 1.0f) * (reach.x > 1.2f ? 0.96f : 0.72f));
      p.Plate(purple ? Color::Hex(0x5B4BB0) : set == ButtonSet::GameCube ? Color::Hex(0xB4B9C2) : kBody, half, trigger ? 0.42f : 0.22f);
      p.Text(ShoulderName(set, button), Vec2(0, 0.02f), Vec2(half.x * 0.7f, 0.42f), set == ButtonSet::GameCube && !purple ? kBody : kLight);
      break;
    }
    case PromptButton::Back: DrawMiddleButton(p, set, false); break;
    case PromptButton::Start: DrawMiddleButton(p, set, true); break;
    case PromptButton::LeftStick: DrawStick(p, Color::Hex(0xB9BEC7), set == ButtonSet::GameCube ? "" : "L", kBody); break;
    case PromptButton::RightStick:
      if (set == ButtonSet::GameCube) DrawStick(p, Color::Hex(0xF3C52C), "C", kBody);
      else DrawStick(p, Color::Hex(0xB9BEC7), "R", kBody);
      break;
    case PromptButton::DPad: DrawDPad(p, set); break;
    default:  // one way of the D-pad: the same arrow on all of them
      DrawArrow(p, button, kEdge, 0.88f);
      DrawArrow(p, button, Color::Hex(0xD5D9E0), 0.68f);
      break;
  }
  return std::move(p.image);
}

PromptButton PromptButtonOf(platform::PadInput input) {
  using platform::PadInput;
  switch (input) {
    case PadInput::South: return PromptButton::South;
    case PadInput::East: return PromptButton::East;
    case PadInput::West: return PromptButton::West;
    case PadInput::North: return PromptButton::North;
    case PadInput::LeftShoulder: return PromptButton::LeftShoulder;
    case PadInput::RightShoulder: return PromptButton::RightShoulder;
    case PadInput::LeftTrigger: return PromptButton::LeftTrigger;
    case PadInput::RightTrigger: return PromptButton::RightTrigger;
    case PadInput::Back: return PromptButton::Back;
    case PadInput::Start: return PromptButton::Start;
    case PadInput::Up: return PromptButton::Up;
    case PadInput::Down: return PromptButton::Down;
    case PadInput::Left: return PromptButton::Left;
    case PadInput::Right: return PromptButton::Right;
    case PadInput::LeftStickPress:
    case PadInput::LeftStickUp:
    case PadInput::LeftStickDown:
    case PadInput::LeftStickLeft:
    case PadInput::LeftStickRight: return PromptButton::LeftStick;
    case PadInput::RightStickPress:
    case PadInput::RightStickUp:
    case PadInput::RightStickDown:
    case PadInput::RightStickLeft:
    case PadInput::RightStickRight: return PromptButton::RightStick;
    default: return PromptButton::Count;
  }
}

std::string PadInputName(ButtonSet set, platform::PadInput input) {
  using platform::PadInput;
  if (set == ButtonSet::Original || set >= ButtonSet::Keyboard) set = ButtonSet::PlayStation;
  const size_t s = static_cast<size_t>(set) - static_cast<size_t>(ButtonSet::PlayStation);
  const PromptButton button = PromptButtonOf(input);
  switch (input) {
    case PadInput::South:
    case PadInput::East:
    case PadInput::West:
    case PadInput::North: {
      constexpr const char* kShapes[] = {"Cross", "Circle", "Square", "Triangle"};
      return set == ButtonSet::PlayStation ? std::string(kShapes[static_cast<size_t>(button)]) : std::string(FaceSign(set, button).text);
    }
    case PadInput::LeftShoulder:
    case PadInput::RightShoulder:
    case PadInput::LeftTrigger:
    case PadInput::RightTrigger: return std::string(ShoulderName(set, button));
    case PadInput::Back: {
      constexpr const char* kNames[] = {"Select", "View", "Minus", "Select"};
      return kNames[s];
    }
    case PadInput::Start: {
      constexpr const char* kNames[] = {"Start", "Menu", "Plus", "Start"};
      return kNames[s];
    }
    case PadInput::LeftStickPress: return "Press left stick";
    case PadInput::RightStickPress: return set == ButtonSet::GameCube ? "Press C-stick" : "Press right stick";
    case PadInput::Up: return "D-pad up";
    case PadInput::Down: return "D-pad down";
    case PadInput::Left: return "D-pad left";
    case PadInput::Right: return "D-pad right";
    default: break;
  }
  if (input < PadInput::LeftStickUp || input >= PadInput::Count) return {};
  constexpr const char* kWays[] = {" up", " down", " left", " right"};
  const size_t way = static_cast<size_t>(input) - static_cast<size_t>(PadInput::LeftStickUp);
  return std::string(way < 4 ? "Left stick" : set == ButtonSet::GameCube ? "C-stick" : "Right stick") + kWays[way % 4];
}

}  // namespace ssx::render
