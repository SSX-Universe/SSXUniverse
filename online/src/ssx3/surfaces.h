#pragma once

#include "ssx/online/ground.h"

#include <array>

namespace ssx::online::ssx3 {

// A line through four points, level beyond them (cfmGraphEval).
struct Graph {
  std::array<std::array<float, 2>, 4> points;
  float At(float x) const;
};

// How a surface rides. Centimetres and seconds; the graph goes by km/h.
struct Surface {
  float gravity = 980.0f;
  float topSpeed = 0.0f;     // -1 slow, 0 as usual, 1 fast
  float dig = 1.0f;
  float maxLean = 58.3f;     // degrees
  float airHeight = 20.0f;   // higher over it than this is in the air
  float depth1 = 10.0f;      // how far a board sinks in, standing and pressed
  float depth3 = 20.0f;
  float damping = 30.0f;
  float autoSpeed = 52.5f;   // km/h: what riders reach by themselves
  float autoBoost = 2.2f;
  float turnRate = 27.0f;
  float landingHardness = 1.0f;
  float landingSink = 0.0f;  // cm/s left of a landing
  Graph friction{{{{0.0f, 0.004f}, {40.0f, 0.017f}, {80.0f, 0.04f}, {120.0f, 0.07f}}}};
};

const Surface& SurfaceOf(online::GroundKind kind);

}  // namespace ssx::online::ssx3
