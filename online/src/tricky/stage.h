#pragma once

#include "course_files.h"
#include "ssx/online/course.h"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ssx::online::tricky {

// The place of the game's menus (DATA/MODELS/SSXFE.BIG), read as its courses are.
struct Stage {
  std::shared_ptr<CourseFiles> files;  // its cameras are in there
  online::Course course;
  // Of each thing that was asked for by name: its number in Course::things, -1 for one that isn't there, and where it is.
  std::vector<i32> things;
  std::vector<online::Vec3> places;
};

// A text of the game's (DATA/LANG/*.LOC) by its number, empty for one that isn't in there.
std::u16string LanguageText(std::span<const u8> file, u32 id);

bool LoadStage(const std::string& filesDir, std::span<const char* const> named, Stage& out, std::string* error);

}  // namespace ssx::online::tricky
