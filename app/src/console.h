#pragma once

#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "ssx/core/log.h"
#include "ssx/platform/event.h"
#include "ssx/render/canvas.h"

namespace ssx::app {

// The log over whatever is on the screen: the ` key shows and hides it, in the launcher, a game and SSX Online, and
// commands can be typed below it. While it is shown it has the keyboard; mouse and controllers go on as before. Not localised, like
// the log itself.
class Console {
 public:
  struct Line {
    double seconds = 0.0;  // since the start
    log::Level level = log::Level::Info;
    std::string text;
    bool here = false;  // for the console alone: never in the log file, which players hand to others
  };

  // What can be typed: `run` gets the words after the name, on the thread that TakeEvent is called on, and answers by logging.
  struct Command {
    std::string name;   // small letters
    std::string about;  // for "help": what it takes and does
    std::function<void(const std::vector<std::string>& words)> run;
    // In its place: gets what follows the name just as it was typed, and neither that nor what it answers with Say is logged.
    std::function<void(const std::string& rest)> alone = {};
  };

  Console();  // with "help" and "clear"
  void AddCommand(Command command);
  // As if it had been typed.
  void Run(const std::string& line);

  // From any thread, and from a program that is going down.
  void Add(double seconds, log::Level level, std::string_view text);
  // To the console alone; from any thread.
  void Say(std::string_view text, log::Level level = log::Level::Info);
  static double Seconds();  // since the start, for all lines
  // The latest lines, oldest first.
  std::deque<Line> Lines() const;

  // Whether this was for the console alone: its key, and the whole keyboard while it is shown, but for the F keys. `typing`: text
  // goes into a field of the launcher's, where its key is a letter like any other.
  bool TakeEvent(const platform::Event& e, bool typing);
  void Toggle();
  bool Shown() const { return shown_; }
  void Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const;

 private:
  void Scroll(long long lines);
  void OnKey(platform::Key key);

  static constexpr size_t kMostLines = 2000;  // the oldest go first; the log file has them all
  mutable std::recursive_mutex mutex_;        // a crash can come from inside it, and is logged as well
  std::deque<Line> lines_;
  unsigned long long added_ = 0;  // ever; the last of lines_ is number added_ - 1
  unsigned long long last_ = 0;   // the lowest line that is shown is number last_ - 1, unless it follows the latest
  bool follows_ = true;
  bool shown_ = false;

  std::vector<Command> commands_;  // in the order of their names
  std::string typed_;
  size_t caret_ = 0;                // in bytes, always between letters
  std::vector<std::string> before_;  // what was run, oldest first
  size_t recalled_ = 0;             // which of before_ is shown; its size: none
  bool dropText_ = false;           // the letter that the console's own key makes
};

}  // namespace ssx::app
