#pragma once

#include "ssx/online/vec3.h"

namespace ssx::online {

// Where something stands and which way it faces: what its own axes are in the space around it, and where its origin is.
struct Placement {
  Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, offset;

  constexpr Vec3 Point(Vec3 p) const { return Direction(p) + offset; }
  constexpr Vec3 Direction(Vec3 p) const { return x * p.x + y * p.y + z * p.z; }
};

// A placement inside another: `inner` first, then `outer`.
constexpr Placement Combine(const Placement& inner, const Placement& outer) {
  return {outer.Direction(inner.x), outer.Direction(inner.y), outer.Direction(inner.z), outer.Point(inner.offset)};
}

}  // namespace ssx::online
