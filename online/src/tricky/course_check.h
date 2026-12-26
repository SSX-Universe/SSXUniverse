#pragma once

#include "ssx/core/types.h"
#include "ssx/online/course.h"

#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ssx::online::tricky {

// The game's own code turns a course's files into pointers where they lie and trusts every number in them. These look at
// all it goes by first: with `true` it stays inside the file. Only that is checked, not whether the course makes sense.

// The course itself (.pbd). What isn't used here (clouds, most names, and unless `cameras` those) is taken out of its header, so `file`
// changes.
bool CheckCourseData(std::span<u8> file, std::string* why, bool cameras = false);
// Which of its `lights` reach where (.ltg): squares, with the lights' numbers in the course, in metres. Empty (size 0) if it is damaged.
online::CourseLampMap ReadLightLists(std::span<const u8> file, u32 lights, std::string* why);
// From the same file, the squares a course is divided into and the things in each. A square lists first what is always there,
// then what only showoffs have.
struct CourseParts {
  std::vector<bool> showoffs;  // of each thing, whether races do without it; empty if the file is damaged
  std::vector<std::pair<i32, i32>> in;  // a thing and a square it is in, counted along x first
  Vec3 corner;
  float size = 0.0f;
  i32 across = 0, down = 0;
};
CourseParts ReadCourseParts(std::span<const u8> file, u32 things, std::string* why);
// Its scripts and collision shapes (.ssf). False, too, if it is for a course with another number of things.
bool CheckCourseScripts(std::span<const u8> file, u32 instances, u32 splines, std::string* why);
// What is heard of it (.adl).
bool CheckCourseSounds(std::span<const u8> file, std::string* why);
// Its paths (.aip, .sop).
bool CheckCoursePaths(std::span<const u8> file, std::string* why);

}  // namespace ssx::online::tricky
