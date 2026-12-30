#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

// One party race that can be watched again, as the app hands it over.
struct ReplayEntry {
  std::string file;
  std::string courseId, gameId;  // of the map; the game it was played as
  EventType type = EventType::Race;
  i64 when = 0;                  // Unix time
  bool kept = false;             // for good
  std::string oldVersion;        // set if riding was another then: "Version 0.0.3", or "Old version" if it isn't known which
  struct Rider {
    std::string name, characterId, result;
    bool me = false;
  };
  std::vector<Rider> riders;     // best first
};

// The replays of party races, from SSX Online's menu:
//   left    the races, the latest first. Pressing one goes to what can be done with it
//   right   the one that has the focus or had it last: its map, how it ended for everybody, and Watch, Keep and Delete
//   bottom  Back
class ReplayScreen {
public:
  explicit ReplayScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void SetReplays(std::vector<ReplayEntry> replays) { replays_ = std::move(replays), listed_ = true; }
  void Open() { shown_ = scroll_ = 0, sure_ = listed_ = false, enter_ = true; }  // SetReplays comes next

  enum class Ask { None, Watch, Keep, Remove };  // Keep: for good, or no longer
  struct Asked {
    Ask what = Ask::None;
    ReplayEntry replay;
  };
  Asked TakeAsked() { return std::exchange(asked_, {}); }

  // False once the player leaves.
  bool Update(ui::Context& ui, render::Canvas& canvas, const LobbyContent& content);

  static ui::WidgetId ReplayId(int index);
  static ui::WidgetId WatchId();
  static ui::WidgetId KeepId();
  static ui::WidgetId RemoveId();
  static ui::WidgetId BackId();

private:
  ui::Theme theme_;
  std::vector<ReplayEntry> replays_;
  int shown_ = 0, scroll_ = 0;
  bool sure_ = false;  // Delete was pressed once
  bool enter_ = false, listed_ = false;
  ui::WidgetId lastFocus_ = ui::kNoWidget, focusNext_ = ui::kNoWidget;
  Asked asked_;
};

}  // namespace ssx::launcher
