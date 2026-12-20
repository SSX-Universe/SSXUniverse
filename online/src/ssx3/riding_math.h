#pragma once

// What the parts of SSX 3's riding (riding*.cpp) count with.
#include "ssx/online/ground.h"
#include "ssx/online/vec3.h"

#include <algorithm>
#include <cmath>

namespace ssx::online::ssx3 {

using online::Cross;
using online::Dot;
using online::GroundHit;
using online::GroundKind;
using online::Length;
using online::Normalised;
using online::Vec3;

inline constexpr float kStep = 1.0f / 60.0f;  // seconds
inline constexpr float kMetres = 0.01f;
inline constexpr float kPi = 3.14159265f;
inline constexpr float kKmh = 100.0f / 3.6f;  // in cm/s
inline constexpr float kToKmh = 0.036f;
inline constexpr Vec3 kUp{0, 0, 1};

constexpr float Radians(float degrees) { return degrees * (kPi / 180.0f); }

inline float Towards(float value, float target, float most) {
  return value < target ? std::min(value + most, target) : std::max(value - most, target);
}

inline Vec3 Rotated(Vec3 v, Vec3 axis, float angle) {
  const float c = std::cos(angle), s = std::sin(angle);
  return v * c + Cross(axis, v) * s + axis * (Dot(axis, v) * (1.0f - c));
}

// What of it lies in the plane.
inline Vec3 Along(Vec3 v, Vec3 normal) { return v - normal * Dot(v, normal); }

}  // namespace ssx::online::ssx3
