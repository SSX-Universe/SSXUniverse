#pragma once

#include "animations.h"
#include "ssx/online/course.h"
#include "ssx/online/figure.h"

#include <string>

namespace ssx::online::ssx3 {

// How SSX 3 takes in what comes from another game (Style::AdaptCourse): here, and nowhere else, is what it needs to have
// done to a course that isn't its own before it is ridden. Which game that is makes no difference: a course says all there
// is to know in the online engine's terms.
void AdaptGuestCourse(const std::string& filesDir, online::Course& course);

// The same for a character (Style::AdaptCharacter), whose figure is put on the bones of this game's rider by the same name, or
// of a usual one, made as long as their own. So they move as that rider does, in their own proportions.
bool AdaptGuestCharacter(const std::string& filesDir, online::Character& character, std::string* error);

// The part of it that needs no files: `skeleton` gets the character's proportions, `figure` and those farther away its bones.
bool PutOnBones(Skeleton& skeleton, online::Character& character, std::string* error);

// The other way round: what the bones of this game's own riders are, for other games to take them in by.
online::Anatomy AnatomyOf(const Skeleton& skeleton, const Build& build);

}  // namespace ssx::online::ssx3
