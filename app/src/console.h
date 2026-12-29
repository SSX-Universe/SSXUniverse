#pragma once

#include <deque>
#include <mutex>
#include <string>
#include <string_view>

#include "ssx/core/log.h"
#include "ssx/platform/event.h"
#include "ssx/render/canvas.h"

namespace ssx::app {

// The log over whatever is on the screen: the ` key shows and hides it, in the launcher, a game and SSX Online. Not localised,
// like the log itself.
class Console {
 public:
  struct Line {
    double seconds = 0.0;  // since the start
    log::Level level = log::Level::Info;
    std::string text;
  };

  // From any thread, and from a program that is going down.
  void Add(double seconds, log::Level level, std::string_view text);
  // The latest lines, oldest first.
  std::deque<Line> Lines() const;

  // Whether this was for the console alone: its key, and what moves the lines while it is shown. `typing`: text goes into a
  // field, so its key is a letter like any other.
  bool TakeEvent(const platform::Event& e, bool typing);
  void Toggle();
  bool Shown() const { return shown_; }
  void Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const;

 private:
  void Scroll(long long lines);

  static constexpr size_t kMostLines = 2000;  // the oldest go first; the log file has them all
  mutable std::recursive_mutex mutex_;        // a crash can come from inside it, and is logged as well
  std::deque<Line> lines_;
  unsigned long long added_ = 0;  // ever; the last of lines_ is number added_ - 1
  unsigned long long last_ = 0;   // the lowest line that is shown is number last_ - 1, unless it follows the latest
  bool follows_ = true;
  bool shown_ = false;
};

}  // namespace ssx::app
