#pragma once

#include "ssx/core/types.h"
#include "ssx/online/vec3.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace ssx::online {

// Something that is one way here and another there, as a grid over the course seen from above. Outside it, the nearest
// cell counts. Every kind of value says how fast it takes over from the one before it when the camera comes in:
// `blendRate`, in parts of the difference per second.
template <class T>
struct CourseAreas {
  std::vector<T> values;        // empty: the same, T's defaults, everywhere
  float originX = 0.0f, originY = 0.0f;
  float cellSize = 1.0f;
  u32 width = 0, height = 0;
  std::vector<u16> cells;       // width * height indices into `values`, rows along x

  const T* At(Vec3 position) const {
    if (values.empty()) return nullptr;
    if (width == 0 || height == 0) return &values[0];
    const auto cell = [&](float at, float origin, u32 count) {
      const float c = std::floor((at - origin) / cellSize);
      return static_cast<size_t>(std::clamp(c, 0.0f, static_cast<float>(count - 1)));
    };
    return &values[cells[cell(position.y, originY, height) * width + cell(position.x, originX, width)]];
  }
};

// The air riders are in: wind that pushes them along, and how warm it is.
struct CourseWind {
  float speed = 0.0f;      // m/s
  float direction = 0.0f;  // which way it blows: radians from x towards y
  float degrees = 10.0f;   // Celsius
  float blendRate = 1.5f;
};

}  // namespace ssx::online
