#pragma once

#include "ssx/online/placement.h"

#include <cmath>

// Rotations and places as SSX 3's animation has them (the decomp's include/vector.h, tquat and tPose).
namespace ssx::online::ssx3 {

struct Quat {
  float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;

  Quat operator*(const Quat& b) const {  // b first, then this
    return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y + y * b.w + z * b.x - x * b.z, w * b.z + z * b.w + x * b.y - y * b.x,
            w * b.w - x * b.x - y * b.y - z * b.z};
  }
  online::Vec3 Turn(online::Vec3 v) const {
    const online::Vec3 axis{x, y, z}, c = Cross(axis, v);
    return v + (c * w + Cross(axis, c)) * 2.0f;
  }
  Quat Inverse() const { return {-x, -y, -z, w}; }
  Quat Unit() const {
    const float size = std::sqrt(x * x + y * y + z * z + w * w);
    return size > 1e-12f ? Quat{x / size, y / size, z / size, w / size} : Quat{};
  }
  static Quat About(online::Vec3 axis, float angle) {
    const float s = std::sin(angle * 0.5f);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle * 0.5f)};
  }
};

// Part of the way from one rotation to another, the short way round.
inline Quat Blend(const Quat& a, const Quat& b, float part) {
  const float same = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, k = same < 0.0f ? -part : part, keep = 1.0f - part;
  return Quat{a.x * keep + b.x * k, a.y * keep + b.y * k, a.z * keep + b.z * k, a.w * keep + b.w * k}.Unit();
}

struct Pose {
  Quat turn;
  online::Vec3 place;

  online::Vec3 Point(online::Vec3 p) const { return turn.Turn(p) + place; }
  Pose operator*(const Pose& inner) const { return {turn * inner.turn, Point(inner.place)}; }
  Pose Inverse() const { return {turn.Inverse(), turn.Inverse().Turn(place) * -1.0f}; }
};

inline online::Placement ToPlacement(const Pose& p) {
  return {p.turn.Turn({1, 0, 0}), p.turn.Turn({0, 1, 0}), p.turn.Turn({0, 0, 1}), p.place};
}

// The rotation of a placement whose axes are square and of unit length.
inline Pose ToPose(const online::Placement& p) {
  const float trace = p.x.x + p.y.y + p.z.z;
  Quat q;
  if (trace > 0.0f) {
    q = {p.y.z - p.z.y, p.z.x - p.x.z, p.x.y - p.y.x, 1.0f + trace};
  } else if (p.x.x > p.y.y && p.x.x > p.z.z) {
    q = {1.0f + p.x.x - p.y.y - p.z.z, p.x.y + p.y.x, p.z.x + p.x.z, p.y.z - p.z.y};
  } else if (p.y.y > p.z.z) {
    q = {p.x.y + p.y.x, 1.0f + p.y.y - p.x.x - p.z.z, p.y.z + p.z.y, p.z.x - p.x.z};
  } else {
    q = {p.z.x + p.x.z, p.y.z + p.z.y, 1.0f + p.z.z - p.x.x - p.y.y, p.x.y - p.y.x};
  }
  return {q.Unit(), p.offset};
}

}  // namespace ssx::online::ssx3
