#pragma once

#include "ssx/launcher/settings.h"
#include "ssx/launcher/text_keyboard.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <array>

namespace ssx::launcher {

// Tournament and Speedrun aren't on the menu until there is something behind them (kOnlineMenu).
enum class OnlineMode { OnlinePlay, DirectConnect, SingleEvent, Tournament, Speedrun, Leaderboards, Count };
// What the menu lists, top to bottom.
inline constexpr std::array kOnlineMenu{OnlineMode::OnlinePlay, OnlineMode::DirectConnect, OnlineMode::SingleEvent, OnlineMode::Leaderboards};
const char* OnlineModeName(OnlineMode mode);         // "Single Event", ...
const char* OnlineModeDescription(OnlineMode mode);  // one line for the player

enum class OnlineAction { None, Back, Start };

struct OnlineResult {
  OnlineAction action = OnlineAction::None;
  OnlineMode mode = OnlineMode::OnlinePlay;  // for Start
};

// SSX Online's front menu (ROADMAP Phase 9):
//   top left      title
//   middle        Online Play (the official server), Direct Connect (by address), Single Event, Leaderboards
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
  // The letters a controller types the username with are over the screen.
  bool KeyboardOpen() const { return keyboard_.IsOpen(); }

private:
  ui::Theme theme_;
  ui::WidgetId editing_ = ui::kNoWidget;
  TextKeyboard keyboard_;
  bool keyboardNew_ = false;  // opened in this frame
  OnlineMode lastFocused_ = OnlineMode::OnlinePlay;
};

}  // namespace ssx::launcher
