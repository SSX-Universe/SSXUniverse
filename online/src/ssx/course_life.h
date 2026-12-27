#pragma once

#include "course_files.h"
#include "object/railmannode.h"
#include "ssx/online/course_life.h"

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace ssx::online::ssx1 {

// A model that is one patch with four corners (tFenceMesh::init): what the game bends for a fence or a flag.
struct FencePatch {
  std::array<Vec3, 4> corners;  // as the model has them, up to 32767: the two of the edge that moves, then the other's
  Vec3 out;
  std::array<Vec2, 4> uv;       // of the same corners
  std::array<i16, 3> normal{};  // the first one's, as it is lit by
};
std::optional<FencePatch> PatchOf(const game::tMdrModelFile& model);

// One of the course's things that is one of Course::things, its meshes the pieces.
struct LifeThing {
  int number = 0;
  size_t thing = 0;
  std::optional<CourseSheet> bends;  // it can: what it is drawn as then
};

// The people of the course's crowds: Course::things of their own, each as many times as it is seen just then.
struct LifeCrowds {
  std::map<int, size_t> looks;                         // which of the ways they can be lit each crowd's are, by its number
  std::map<std::pair<size_t, int>, size_t> people;     // for that and the thing they are drawn as: which of Course::things
};
// How the people of a crowd stand (cCrowdBoxNode::layOut), and by what they are lit.
game::t4Matrix CrowdTransform(const game::tInstanceRecord& crowd);

// The scripts that a course has for a race or a showoff rather than for a thing (restartScript).
enum CourseScript { kCourseScript_Countdown = 0, kCourseScript_Go = 1, kCourseScript_NoCountdown = 3, kCourseScript_Race = 6, kCourseScript_Showoff = 7, kCourseScript_Freeride = 8 };

// What a course of the game keeps so that its things do what they do (Course::details): its files, whose scripts the game's
// own code runs (game/object). `effects`: which of the course's textures each of the game's effect pictures is, -1 for one
// that no script asks for. `whenNear`: CourseScripts::WhenNear.
std::shared_ptr<const CourseDetails> MakeCourseDetails(std::shared_ptr<CourseFiles> files, std::vector<LifeThing> things, LifeCrowds crowds, std::vector<i32> effects, std::vector<int> whenNear);

}  // namespace ssx::online::ssx1
