#pragma once

#include "ssx/online/free_camera.h"
#include "ssx/rhi/device.h"

namespace ssx::online {

// What a course's own game drew of it: the picture, and its depth, which goes with how far a point is in front of the
// eye (along the view, in metres) as depth = near + far / distance, and 0 where there is
// nothing. The engine draws riders, effects and the HUD over it.
// What of a course's air (course_effects.h) a picture already has, which the engine then doesn't draw again.
struct CourseAirDrawn {
  bool sun = false;       // the sun's glow and flares (Course::sun, flares)
  bool halos = false;     // the light around lamps (Course::halos)
  bool fog = false;       // the clouds of fog (Course::puffs)
  bool snowfall = false;  // the snow falling around the eye (Course::snowfall)
  bool flashes = false;   // the crowds' cameras (Course::flashes)
  bool emitters = false;  // steam, smoke and the like (Course::emitters)
};

struct CourseShot {
  rhi::TextureHandle colour;
  rhi::TextureHandle depth;
  float depthNear = 0.0f;  // `near` above: the depth of what is endlessly far
  float depthFar = 1.0f;   // `far` above
  CourseAirDrawn drawn;
  // What the game does to its whole picture at the end, which is left to the engine: it is done once the riders are in it.
  CourseGlow glow;
  CourseTint tint;
};

// A course that its game draws itself (ADR 0006, its amendment of 2026-12-21): what the course is made of stays the game's,
// and what is seen of it is what that game would show. Lives as long as the riders that gave it (Riders::Picture).
class CoursePicture {
public:
  virtual ~CoursePicture() = default;
  // Outside any render pass: draws the course as `view` sees it, in a picture `aspect` wide (width / height). False when
  // there is nothing to show; the engine then draws the course itself, if it has it. The camera and the riders are drawn
  // `between` the last two steps (0 to 1, see online::Between), so whatever goes along with a rider has to be as well. With
  // several players at one window `number` is whose view it is.
  virtual bool Draw(rhi::CommandList& cl, const CameraView& view, float aspect, float between, size_t number) = 0;
  // What the last Draw made.
  virtual CourseShot Shot() const = 0;
};

}  // namespace ssx::online
