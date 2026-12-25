#pragma once

#include "ssx/online/course.h"

#include <string>

namespace ssx::online::ssx3 {

// How SSX 3 takes in what comes from another game (Style::AdaptCourse): here, and nowhere else, is what it needs to have
// done to a course that isn't its own before it is ridden. Which game that is makes no difference: a course says all there
// is to know in the online engine's terms.
void AdaptGuestCourse(const std::string& filesDir, online::Course& course);

}  // namespace ssx::online::ssx3
