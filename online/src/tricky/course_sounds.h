#pragma once

#include "course_files.h"
#include "ssx/online/sounds.h"

#include <memory>
#include <string>

namespace ssx::online::tricky {

// What the course sounds like: its surroundings, its crowd and what its things do, picked by the game's own code
// (game/sound) from its own banks. Null if they can't be read.
std::unique_ptr<CourseSounds> LoadCourseSounds(std::shared_ptr<CourseFiles> files, std::string* error);

}  // namespace ssx::online::tricky
