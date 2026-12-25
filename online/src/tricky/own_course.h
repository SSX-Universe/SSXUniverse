#pragma once

#include "ssx/online/ground.h"

#include <optional>
#include <vector>

namespace ssx::online::tricky {
namespace game {
class cPathSys;
}

// What a rider of this game on one of its own courses goes by beyond what every course has: the game's paths, and its kinds of
// surface (eSurfaceType) by the numbers of the engine's ground. Lives as long as the course's details.
struct OwnCourse {
  int venue = -1;
  game::cPathSys* paths = nullptr;
  std::vector<int> patches, solids, rails;
};
// Nothing for a course of another game.
std::optional<OwnCourse> OwnCourseOf(const Ground& ground);

}  // namespace ssx::online::tricky
