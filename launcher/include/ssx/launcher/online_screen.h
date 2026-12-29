#pragma once

#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <array>

namespace ssx::launcher {

// Tournament and Speedrun aren't on the menu until there is something behind them (kOnlineMenu).
enum class OnlineMode { OnlinePlay, DirectConnect, SingleEvent, Tournament, Speedrun, Leaderboards, Replays, Count };
// What the menu lists, top to bottom.
inline constexpr std::array kOnlineMenu{OnlineMode::OnlinePlay, OnlineMode::DirectConnect, OnlineMode::SingleEvent, OnlineMode::Leaderboards, OnlineMode::Replays};
const char* OnlineModeName(OnlineMode mode);         // "Single Event", ...
const char* OnlineModeDescription(OnlineMode mode);  // one line for the player

enum class OnlineAction { None, Back, Start };

struct OnlineResult {
  OnlineAction action = OnlineAction::None;
  OnlineMode mode = OnlineMode::OnlinePlay;  // for Start
};

// SSX Online's front menu (ROADMAP Phase 9):
//   top left      title
//   middle        Online Play (the official server), Direct Connect (by address), Single Event, Leaderboards, Replays
//   bottom right  Back
class OnlineScreen {
public:
  explicit OnlineScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  OnlineResult Update(ui::Context& ui, render::Canvas& canvas);

  static ui::WidgetId ModeId(OnlineMode mode);
  static ui::WidgetId BackId();

private:
  ui::Theme theme_;
  OnlineMode lastFocused_ = OnlineMode::OnlinePlay;
};

}  // namespace ssx::launcher
