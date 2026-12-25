#pragma once

#include "object/animobject.h"
#include "object/instancerecord.h"
#include "object/railmannode.h"
#include "ssx/core/types.h"
#include "world/coursedata.h"

#include <span>
#include <string_view>
#include <vector>

namespace ssx::online::tricky {

// What a course's scripts do to its things (the game's object/scriptnode.cpp), as far as every player sees the same of it at
// every moment: what is gone in one kind of event, and what moves or changes its picture all by itself. What riders set off is
// not followed yet, but for one thing: something solid that a script moves out of the way is out of it from the start, or
// nobody would get past.
class CourseScripts {
public:
  // What drives a thing; each points into the script file, or is null.
  struct Thing {
    bool gone = false;
    bool ended = false;  // its animation has been played already
    const game::tAnimObjectData* animates = nullptr;
    const game::tMakeUVScrollData* scrolls = nullptr;
    const game::tMakeTexFlipData* flips = nullptr;
    const game::tMakeUVScrollTexFlipData* both = nullptr;
  };

  // `file`: where the scripts are in memory. `points`: for the game's showoffs, not its races.
  CourseScripts(const game::cCourseData& course, std::span<const char> file, bool points);

  const Thing& Of(int instance) const { return things_[static_cast<size_t>(instance)]; }
  bool RailOff(int spline) const { return railsOff_[static_cast<size_t>(spline)]; }

private:
  template <class T>
  const T* At(const void* place, size_t more = 0) const;
  template <class Each>
  void Commands(const game::tScriptData& script, const Each& each) const;
  void Run(const game::tScriptData& script, int instance, int deep);
  void RunNumber(int script, int instance, int deep);
  void RunNamed(int script, int deep);
  void RunNamed(std::string_view name);
  void OpenWays();

  const game::tCourseScripts& scripts_;
  std::span<const char> file_;
  std::vector<Thing> things_;
  std::vector<bool> railsOff_;
};

}  // namespace ssx::online::tricky
