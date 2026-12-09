#pragma once

#include "ssx/core/types.h"

#include <algorithm>
#include <cmath>

namespace ssx {

struct Vec2 {
  float x = 0.0f;
  float y = 0.0f;

  constexpr Vec2() = default;
  constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

  constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
  constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
  constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
  friend constexpr bool operator==(Vec2 a, Vec2 b) { return a.x == b.x && a.y == b.y; }
};

struct Rect {
  float x = 0.0f;
  float y = 0.0f;
  float w = 0.0f;
  float h = 0.0f;

  constexpr Rect() = default;
  constexpr Rect(float x_, float y_, float w_, float h_) : x(x_), y(y_), w(w_), h(h_) {}

  constexpr float Right() const { return x + w; }
  constexpr float Bottom() const { return y + h; }
  constexpr Vec2 Center() const { return {x + w * 0.5f, y + h * 0.5f}; }
  constexpr bool Empty() const { return w <= 0.0f || h <= 0.0f; }
  constexpr bool Contains(Vec2 p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
  constexpr Rect Inflated(float d) const { return {x - d, y - d, w + 2 * d, h + 2 * d}; }

  Rect Intersected(const Rect& o) const {
    const float x0 = std::max(x, o.x);
    const float y0 = std::max(y, o.y);
    const float x1 = std::min(Right(), o.Right());
    const float y1 = std::min(Bottom(), o.Bottom());
    return {x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
  }

  friend constexpr bool operator==(const Rect& a, const Rect& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
  }
};

// Straight (non-premultiplied) colour, components in [0, 1], authored in sRGB.
struct Color {
  float r = 1.0f;
  float g = 1.0f;
  float b = 1.0f;
  float a = 1.0f;

  constexpr Color() = default;
  constexpr Color(float r_, float g_, float b_, float a_ = 1.0f) : r(r_), g(g_), b(b_), a(a_) {}

  static constexpr Color Hex(u32 rgb, float alpha = 1.0f) {
    return {static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
            static_cast<float>(rgb & 0xFF) / 255.0f, alpha};
  }

  constexpr Color WithAlpha(float alpha) const { return {r, g, b, alpha}; }
  constexpr Color MulAlpha(float k) const { return {r, g, b, a * k}; }

  static constexpr Color Lerp(Color c0, Color c1, float t) {
    return {c0.r + (c1.r - c0.r) * t, c0.g + (c1.g - c0.g) * t, c0.b + (c1.b - c0.b) * t,
            c0.a + (c1.a - c0.a) * t};
  }

  // Packs to RGBA8 with R in the lowest byte (memory order R, G, B, A).
  u32 Pack() const {
    auto to8 = [](float v) { return static_cast<u32>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return to8(r) | (to8(g) << 8) | (to8(b) << 16) | (to8(a) << 24);
  }
};

// The largest rectangle of the given aspect ratio (width / height) that fits inside a
// width x height area, centred, in whole pixels. A ratio <= 0 means "fill": the whole area.
// Used to letterbox or pillarbox the picture to a chosen screen shape.
inline Rect FitAspect(float width, float height, float ratio) {
  if (ratio <= 0.0f || width <= 0.0f || height <= 0.0f) return Rect(0, 0, width, height);
  float w = width;
  float h = std::round(width / ratio);
  if (h > height) {
    h = height;
    w = std::round(height * ratio);
  }
  return Rect(std::floor((width - w) * 0.5f), std::floor((height - h) * 0.5f), w, h);
}

}  // namespace ssx
