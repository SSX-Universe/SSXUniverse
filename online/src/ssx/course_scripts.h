#pragma once

#include "course_files.h"
#include "object/railmannode.h"

#include <array>
#include <map>
#include <set>
#include <vector>

namespace ssx::online::ssx1 {

// What a course's scripts can do to its things (the game's object/scriptnode.cpp), looked up before anything happens, so that
// what can change is made one of Course::things. The game's own code then runs them (course_life.h).
class CourseScripts {
public:
  struct Thing {
    bool changes = false;  // something can move, break, bend, hide or show it, or change its picture
    bool flips = false;    // its materials' pictures
    bool bends = false;    // like a fence or a flag
    bool hit = false;      // it does something when it is touched
    bool pushes = false;   // it can become something that pushes whoever is in it
    bool cheers = false;   // people stand on it
    bool along = false, animates = false;  // it goes along a way; it is animated
    bool slides = false;   // its textures
  };

  explicit CourseScripts(const CourseFiles& files);

  const Thing& Of(size_t thing) const { return things_[thing]; }
  // The things whose script for coming into focus does something once, which has to wait until somebody comes near. The others
  // just go on for good from then, which looks the same as from the start.
  const std::vector<int>& WhenNear() const { return whenNear_; }
  // The game's effect pictures (cEffectsLoader) that scripts ask for.
  const std::set<int>& Effects() const { return effects_; }
  // The ways that things go along and that are drawn as a wire, by the spline's number: in which colour (r, g, b).
  const std::map<int, std::array<float, 3>>& Wires() const { return wires_; }
  // The things that people of a crowd are drawn as, one for each moment of how they cheer.
  const std::set<int>& People() const { return people_; }
  bool RailSwitches(int rail) const { return switched_.contains(rail); }  // something turns it on or off

private:
  std::vector<Thing> things_;
  std::vector<int> whenNear_;
  std::map<int, std::array<float, 3>> wires_;
  std::set<int> effects_, people_, switched_;
};

}  // namespace ssx::online::ssx1
