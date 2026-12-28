#pragma once

#include "course_files.h"
#include "ssx/online/sounds.h"

#include <memory>
#include <string>

namespace ssx::online::ssx1 {

// What the course sounds like: its surroundings and what its things do, picked by the game's own code
// (game/sound) from its own banks. Null if they can't be read.
std::unique_ptr<CourseSounds> LoadCourseSounds(std::shared_ptr<CourseFiles> files, std::string* error);

// What the helicopter that brings riders up to Untracked sounds like, from its own bank. Null if it can't be read.
std::shared_ptr<const audio::Patch> HelicopterSound(const std::string& filesDir);

}  // namespace ssx::online::ssx1
