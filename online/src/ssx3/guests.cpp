#include "guests.h"

#include "effect_textures.h"

namespace ssx::online::ssx3 {

void AdaptGuestCourse(const std::string& filesDir, online::Course& course) {
  EffectTextures effects(filesDir);
  // Tracks in the snow, riders' shadows and falling snow belong to how the game rides, not to the course: those of a course
  // that has its own are left out for this game's.
  SetLook(effects, course);
  if (course.flake < 0) course.flake = effects.Find("sfal", course);
  if (course.glint < 0) course.glint = effects.Find("gltr", course);
  // A course that doesn't say how riders are lit has the engine's plain light.
  if (course.riderLight.values.empty()) course.riderLight.values.emplace_back();
}

}  // namespace ssx::online::ssx3
