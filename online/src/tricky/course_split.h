#pragma once

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "ssx/online/placement.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ssx::online::tricky {

inline constexpr float kMetres = 0.01f;  // the game's unit is a centimetre

inline Vec3 ToVec3(const game::t3Vector& v) { return {v.Vector.X, v.Vector.Y, v.Vector.Z}; }
inline Vec3 ToVec3(const game::t4Vector& v) { return {v.Vector.X, v.Vector.Y, v.Vector.Z}; }
inline bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// A matrix as a turn and a move, and what is left of it (its size, stretched and mirrored), which goes into a shape's points.
struct Split {
  Placement place;
  std::array<Vec3, 3> rest{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};  // where a shape's own axes go before the turn
  bool good = false;
  bool mirrored = false;

  explicit Split(const game::t4Matrix& m) {
    const Vec3 x = ToVec3(m.Rows[0]), y = ToVec3(m.Rows[1]), z = ToVec3(m.Rows[2]);
    place.offset = ToVec3(m.Rows[3]) * kMetres;
    constexpr float kLeast = 1e-5f;
    place.x = online::Normalised(x);
    const Vec3 flat = y - place.x * online::Dot(place.x, y);
    place.y = online::Normalised(flat);
    place.z = online::Cross(place.x, place.y);
    good = Finite(x) && Finite(y) && Finite(z) && Finite(place.offset) && online::Length(x) > kLeast && online::Length(flat) > kLeast && std::abs(online::Dot(place.z, z)) > kLeast;
    const auto turnedBack = [&](Vec3 v) { return Vec3{online::Dot(v, place.x), online::Dot(v, place.y), online::Dot(v, place.z)}; };
    rest = {turnedBack(x), turnedBack(y), turnedBack(z)};
    mirrored = online::Dot(place.z, z) < 0.0f;
  }
  Vec3 Rest(Vec3 v) const { return rest[0] * v.x + rest[1] * v.y + rest[2] * v.z; }
  bool Even(float size) const {  // the same size every way, and not a mirror's picture
    const auto near = [&](Vec3 a, Vec3 b) { return online::Length(a - b) < size * 0.01f; };
    return !mirrored && near(rest[0], {size, 0, 0}) && near(rest[1], {0, size, 0}) && near(rest[2], {0, 0, size});
  }
  float Largest() const { return std::max({online::Length(rest[0]), online::Length(rest[1]), online::Length(rest[2])}); }
};

}  // namespace ssx::online::tricky
