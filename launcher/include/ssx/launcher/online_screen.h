#pragma once

#include "ssx/launcher/settings.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

namespace ssx::launcher {

// In menu order, top to bottom.
enum class OnlineMode { OnlinePlay, SingleEvent, Tournament, Speedrun, Leaderboards, Count };
const char* OnlineModeName(OnlineMode mode);         // "Single Event", ...
const char* OnlineModeDescription(OnlineMode mode);  // one line for the player

enum class OnlineAction { None, Back, Start };

struct OnlineResult {
  OnlineAction action = OnlineAction::None;
  OnlineMode mode = OnlineMode::OnlinePlay;  // for Start
};

// SSX Online's front menu (ROADMAP Phase 9):
//   top left      title
//   middle        Online Play, Single Event, Tournament, Speedrun, Leaderboards
//   bottom left   username box (a stand-in until a login system exists)
//   bottom right  Back
class OnlineScreen {
public:
  explicit OnlineScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  // Edits `online` (the username) in place.
  OnlineResult Update(ui::Context& ui, render::Canvas& canvas, OnlineSettings& online);

  static ui::WidgetId ModeId(OnlineMode mode);
  static ui::WidgetId UsernameId();
  static ui::WidgetId BackId();
  bool EditingUsername() const { return editing_ != ui::kNoWidget; }

private:
  ui::Theme theme_;
  ui::WidgetId editing_ = ui::kNoWidget;
  OnlineMode lastFocused_ = OnlineMode::OnlinePlay;
};

}  // namespace ssx::launcher
