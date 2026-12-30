#pragma once

#include "object/animobject.h"
#include "object/instancerecord.h"
#include "object/railmannode.h"
#include "object/splinepathnode.h"
#include "ssx/core/types.h"
#include "world/coursedata.h"

#include <array>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

namespace ssx::online::tricky {

// What a course's scripts do to its things (the game's object/scriptnode.cpp), as far as every player sees the same of it at
// every moment: what is gone in one kind of event, and what moves or changes its picture all by itself. What riders set off is
// run as they do (course_life.h); here is only found out what that can change, so that it can be drawn by itself.
class CourseScripts {
public:
  // What drives a thing; each points into the script file, or is null.
  struct Thing {
    bool gone = false;
    bool changes = false;  // something that happens can break, move, hide or show it
    bool bends = false, flat = false;  // like a fence; like a flag, which is lit as one
    bool films = false, cheers = false;  // it can become a screen, or people stand on it, only once something happens
    bool along = false;    // it goes along a way
    bool film = false;     // the course's film runs on it
    bool hit = false;      // it does something when it is touched
    bool pushes = false;   // it can become something that pushes whoever is in it
    const game::tAnimObjectData* animates = nullptr;
    const game::tMakeUVScrollData* scrolls = nullptr;
    const game::tMakeTexFlipData* flips = nullptr;
    const game::tMakeUVScrollTexFlipData* both = nullptr;
    const game::tMakeCrowdBoxData* crowd = nullptr;  // people stand on it
    const game::tMakeFlagData* waves = nullptr;
  };

  // `file`: where the scripts are in memory. `points`: for the game's showoffs, not its races.
  // `without`: whether the event has a thing at all.
  // `start`: the script that begins it all, if not that of a race or showoff.
  CourseScripts(const game::cCourseData& course, std::span<const char> file, bool points, std::string_view start = {}, const std::function<bool(int)>& without = {});

  const Thing& Of(int instance) const { return things_[static_cast<size_t>(instance)]; }
  // The things whose script for coming into focus does something once, which has to wait until somebody comes near. The others
  // just go on for good from then, which looks the same as from the start.
  const std::vector<int>& WhenNear() const { return whenNear_; }
  // The game's effect pictures (cEffectsLoader) that scripts ask for.
  const std::set<int>& Effects() const { return effects_; }
  // The ways that things go along and that are drawn as a wire, by the spline's number: in which colour (r, g, b).
  const std::map<int, std::array<float, 3>>& Wires() const { return wires_; }
  bool RailOff(int spline) const { return railsOff_[static_cast<size_t>(spline)]; }
  bool RailSwitches(int spline) const { return railSwitches_[static_cast<size_t>(spline)]; }  // something turns it on or off

private:
  template <class T>
  const T* At(const void* place, size_t more = 0) const;
  template <class Each>
  void Commands(const game::tScriptData& script, const Each& each) const;
  void Run(const game::tScriptData& script, int instance, int deep);
  void RunNumber(int script, int instance, int deep);
  void RunNamed(int script, int deep);
  void RunNamed(std::string_view name);
  bool DoesSomethingOnce(int script) const;
  void FindChanges(bool points);
  void Switches(int rail);
  void Follow(const game::tScriptData& script, int instance, bool later);

  const game::tCourseScripts& scripts_;
  std::span<const char> file_;
  std::vector<Thing> things_;
  std::vector<const game::tInstanceScriptRow*> rows_;  // each thing's own scripts, or null
  std::vector<bool> railsOff_, railSwitches_;
  std::vector<int> whenNear_;
  std::map<int, std::array<float, 3>> wires_;
  std::set<int> effects_;
  std::set<std::tuple<const void*, int, bool>> followed_;
};

}  // namespace ssx::online::tricky
