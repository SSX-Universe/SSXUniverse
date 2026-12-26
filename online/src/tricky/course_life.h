#pragma once

#include "course_files.h"
#include "own_course.h"
#include "ssx/online/course_life.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace ssx::online::tricky {

// One of the course's instances that is one of Course::things, its meshes the pieces.
struct LifeThing {
  int instance = 0;
  size_t thing = 0;
  std::optional<CourseSheet> bends;  // it can: what it is drawn as then, where it stands
  std::array<Vec3, 4> corners;       // its quad's, as the game has them (GetMeshQuad)
  Vec3 out;                          // and the first one's normal
};

// `effects`: which of the course's textures each of the game's effect pictures is, -1 for one that no script asks for.
// `whenNear`: CourseScripts::WhenNear.
// What a course of the game keeps so that its things do what they do (Course::details): its files, whose scripts the game's
// own code runs (game/object).
std::shared_ptr<const CourseDetails> MakeCourseDetails(std::shared_ptr<CourseFiles> files, std::vector<LifeThing> things, std::vector<i32> effects, std::vector<int> whenNear = {});

}  // namespace ssx::online::tricky
