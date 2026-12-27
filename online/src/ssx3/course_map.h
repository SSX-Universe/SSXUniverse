#pragma once

// The game's transport and session point screens for a whole mountain (online::CourseMap), around its own code for them
// (game/fe/ovstatemap.cpp).
#include "things.h"

#include "ssx/online/course_map.h"

#include <memory>
#include <string>

namespace ssx::online::ssx3 {

// Null, with why, if a part of it can't be read. `mountain` has to outlive it.
std::unique_ptr<online::CourseMap> MakeCourseMap(const std::string& filesDir, const SceneThings& mountain, std::string* error);

}  // namespace ssx::online::ssx3
