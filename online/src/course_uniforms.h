#pragma once

namespace ssx::online {

// What the course shader (online/shaders/course.hlsl) is told of a material, in one place for all who draw with it: as it
// stands here, something solid and plain.
struct MaterialUniforms {
  float alphaCutoff = 0.0f;
  float lit = 0.0f;
  float addsLight = 0.0f;
  float reflects = 0.0f;
  float reflectsByAlpha = 0.0f;
  float strength = 1.0f;
  float hides = 0.0f;
  float reflectsBy = 1.0f;
};

}  // namespace ssx::online
