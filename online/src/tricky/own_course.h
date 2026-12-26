#pragma once

#include "ssx/online/options.h"
#include "ssx/online/course.h"
#include "ssx/online/ground.h"

#include <string_view>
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
  std::vector<const game::tLightRecord*> lights;  // null for one with numbers that aren't
  const online::CourseLampMap* lightLists = nullptr;  // which of them reach where
  // The models of the start and the finish area (their rows), for the views that stand at them.
  std::array<std::optional<std::array<float, 16>>, 2> areas;
};
// Nothing for a course of another game.
std::optional<OwnCourse> OwnCourseOf(const Ground& ground);

// How long an event lasts on one of the game's courses, by its content id (style.cpp).
std::optional<double> EventSeconds(std::string_view courseId, EventKind kind);

}  // namespace ssx::online::tricky
