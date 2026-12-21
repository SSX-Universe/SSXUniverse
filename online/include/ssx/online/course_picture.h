#pragma once

#include "ssx/online/free_camera.h"
#include "ssx/rhi/device.h"

namespace ssx::online {

// What a course's own game drew of it: the picture, and its depth, which goes with how far a point is in front of the
// eye (along the view, in metres) as depth = near + far / distance. The engine draws riders, effects and the HUD over it.
struct CourseShot {
  rhi::TextureHandle colour;
  rhi::TextureHandle depth;
  float depthNear = 1.0f;  // `near` above: the depth of what is endlessly far
  float depthFar = 0.0f;   // `far` above
};

// A course that its game draws itself (ADR 0006, its amendment of 2026-12-21): what the course is made of stays the game's,
// and what is seen of it is what that game would show. Lives as long as the riders that gave it (Riders::Picture).
class CoursePicture {
public:
  virtual ~CoursePicture() = default;
  // Outside any render pass: draws the course as `view` sees it, in a picture `aspect` wide (width / height). False when
  // there is nothing to show; the engine then draws the course itself, if it has it.
  virtual bool Draw(rhi::CommandList& cl, const CameraView& view, float aspect) = 0;
  // What the last Draw made.
  virtual CourseShot Shot() const = 0;
};

}  // namespace ssx::online
