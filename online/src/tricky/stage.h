#pragma once

#include "course_files.h"
#include "ssx/online/content.h"
#include "ssx/online/course.h"
#include "ssx/online/free_camera.h"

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
  i32 screen = -1;  // the first picture of StageFilm, in Course::textures
};

// What runs on one of its screens.
struct StageFilm {
  size_t on = static_cast<size_t>(-1);  // which of the things asked for by name; past them for none
  std::string name;                     // as ReadFilm takes it; empty for a black screen
};

bool LoadStage(const std::string& filesDir, std::span<const char* const> named, Stage& out, std::string* error, const StageFilm& film = {});

// The middle of the ten screens where the game's players choose a course, for a party to wait in: it looks at the screen of
// the chosen course, on which its film runs, or for another game's at the first one, left to WaitingRoom::screen.
bool LoadVenueRing(const std::string& filesDir, std::string_view courseId, online::WaitingRoom& out, std::string* error);
// How they stand in the middle, at the height of the floor, and are looked at with `screen` behind them: the same for every
// one of the screens but for the direction, so that going from one to another is a turn around the middle.
void StandBefore(online::Vec3 screen, online::Vec3 middle, online::WaitingRoom& out);

// One of the ways along which the menus' camera goes (cFE3DCameraScripted), by the name of its shape.
class StageCamera {
public:
  bool Find(const Stage& stage, const std::string& name);  // stays as it was if the stage has no such camera
  explicit operator bool() const { return camera_ != nullptr; }
  float Seconds() const { return seconds_; }  // how long it takes
  online::CameraView At(float seconds) const;

private:
  const game::tPS2Camera* camera_ = nullptr;  // the stage's
  float seconds_ = 0.0f;
};

}  // namespace ssx::online::tricky
