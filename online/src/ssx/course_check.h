#pragma once

#include "ssx/core/types.h"

#include <span>
#include <string>

namespace ssx::online::ssx1 {

// The game's own code turns a course's files into pointers where they lie and trusts every number in them. These look at
// all it goes by first: with `true` it stays inside the files. Only that is checked, not whether the course makes sense.

// The course itself: its tables (.wdx), what is in each part of it (.wdf), its models (.wdr), and its scripts and
// collision shapes (.wfx). They refer to each other, so they are looked at together.
bool CheckCourse(std::span<const u8> wdx, std::span<const u8> wdf, std::span<const u8> wdr, std::span<const u8> wfx, std::string* why);
// One model with its own materials behind it, such as a sky (.mdr).
bool CheckModel(std::span<const u8> mdr, std::string* why);
// Its paths (.aip).
bool CheckCoursePaths(std::span<const u8> file, std::string* why);

}  // namespace ssx::online::ssx1
