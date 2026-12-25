#pragma once

#include "ssx/online/ground.h"

#include <array>
#include <optional>
#include <vector>

namespace ssx::online::tricky {
namespace game {
class cPathSys;
struct tLightRecord;
}

// What a rider of this game on one of its own courses goes by beyond what every course has: the game's paths, and its kinds of
// surface (eSurfaceType) by the numbers of the engine's ground. Lives as long as the course's details.
struct OwnCourse {
  int venue = -1;
  game::cPathSys* paths = nullptr;
  std::vector<int> patches, solids, rails;
  std::vector<const game::tLightRecord*> lights;  // those with real numbers in them
  // The models of the start and the finish area (their rows), for the views that stand at them.
  std::array<std::optional<std::array<float, 16>>, 2> areas;
};
// Nothing for a course of another game.
std::optional<OwnCourse> OwnCourseOf(const Ground& ground);

}  // namespace ssx::online::tricky
