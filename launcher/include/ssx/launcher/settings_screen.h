#pragma once

#include "ssx/launcher/game_catalog.h"
#include "ssx/launcher/settings.h"
#include "ssx/platform/window.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::launcher {

// Facts about the machine the settings screen shows or offers, gathered by the app.
struct SettingsEnvironment {
  std::string renderer;                            // what is running now, e.g. "SDL GPU · Vulkan · NVIDIA ..."
  std::vector<std::string> gpuDrivers;              // drivers the player can pick, e.g. {"vulkan", "direct3d12"}
  std::vector<platform::DisplayMode> displayModes;  // largest first
  int desktopWidth = 0;
  int desktopHeight = 0;
};

enum class SettingsPage { Graphics, Display, Audio, Controls, Games, Mods, Count };

// An option a game's module offers for that game (its own settings, shown on the Games
// page): on/off, or one of a list of choices. The launcher only draws and stores them; the
// game reads them when it runs.
struct GameOptionChoice {
  std::string id;     // stored value; lowercase letters, digits and '_'
  std::string label;  // shown to the player
};
struct GameOption {
  std::string key;    // stored as game.<game id>.<key>; lowercase letters, digits and '_'
  std::string label;  // shown to the player
  bool defaultValue = false;              // on/off options
  std::vector<GameOptionChoice> choices;  // non-empty: a choice instead of on/off
  std::string defaultChoice;              // one of choices[].id
  std::string category;                   // heading the option is listed under; options of one category come together
  bool isKey = false;                     // a key of the keyboard: its value is a platform::KeyId, defaultChoice at first
};
// The key chosen for an option that is one; a stored one that isn't a key any more counts as the default.
platform::Key GameOptionKey(const GameOptionValues& values, std::string_view gameId, const GameOption& option);
struct GameOptionList {
  std::string gameId;
  std::vector<GameOption> options;
};

// A look from an installed game (ssx/launcher/style.h).
struct StyleChoice {
  std::string id;  // the game's
  std::string name;
};

// Settings screen: page tabs in the left bar (same look as the game list), the page's
// rows on the right. Edits are applied to the Settings passed to Update immediately.
class SettingsScreen {
public:
  SettingsScreen(ui::Theme theme, SettingsEnvironment env);
  // The looks offered beside the launcher's own (Settings > Display).
  void SetStyles(std::vector<StyleChoice> styles) { styles_ = std::move(styles); }
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  // Returns true when the user asks to leave (Back row, Esc or gamepad Back).
  bool Update(ui::Context& ui, render::Canvas& canvas, Settings& settings);

  void SetPage(SettingsPage page) { page_ = page; }
  SettingsPage Page() const { return page_; }
  // Focus id of the current page's tab, so callers can put focus there on entry.
  ui::WidgetId TabId(SettingsPage page) const;
  bool CapturingKey() const { return capturing_ != ui::kNoWidget; }

  // The games the Games page offers, and SSX Online with its own settings beside them (Mods has the games only).
  // The app passes its catalog every frame so install states stay current.
  void SetGames(const std::vector<GameEntry>& entries);
  // Which game the Games page shows; ignored if the id is not in the list.
  void SelectGame(std::string_view gameId);
  // Each game's own options, from its module (the app gathers them from games/<title>).
  void SetGameOptions(std::vector<GameOptionList> lists) { gameOptions_ = std::move(lists); }
  static ui::WidgetId GameOptionId(std::string_view gameId, std::string_view key) {
    return ui::HashId(std::string("game_option:") + std::string(gameId) + "." + std::string(key));
  }
  const std::string& SelectedGame() const { return gameId_; }
  // Game id whose Uninstall row was activated since the last call, else empty. The app asks
  // for confirmation; the screen deletes nothing itself.
  std::string TakeUninstallRequest() { return std::exchange(uninstallRequest_, std::string()); }
  // Focus id of a game's tab on the Games page.
  static ui::WidgetId GameTabId(std::string_view gameId) { return ui::HashId(std::string("game_tab:") + std::string(gameId)); }
  // SSX Online's rows on that page.
  enum class OnlineRow { RenderDistance, RiderDetail, Names, Speed };
  static ui::WidgetId OnlineRowId(OnlineRow row) { return ui::HashId("online_setting", static_cast<int>(row)); }
  static ui::WidgetId UninstallId() { return ui::HashId("game_uninstall"); }
  static ui::WidgetId ResetKeysId() { return ui::HashId("game_reset_keys"); }

private:
  struct Frame;
  void DrawGraphics(Frame& f, GraphicsSettings& g);
  void DrawDisplay(Frame& f, DisplaySettings& d, std::string& launcherStyle);
  void DrawAudio(Frame& f, AudioSettings& a);
  void DrawControls(Frame& f, ControlSettings& c);
  void DrawGames(Frame& f, GameOptionValues& values, OnlineSettings& online);
  void DrawOnline(Frame& f, OnlineSettings& online);
  void DrawMods(Frame& f);
  // The per-game tab strip at the top of the Games and Mods pages; returns the shown game.
  const GameEntry& DrawGameTabs(Frame& f);
  ui::Interaction GameTab(Frame& f, const GameEntry& game, const Rect& rect, bool selected);

  void ListTabs();
  bool IsSideBarId(ui::WidgetId id) const;
  ui::WidgetId FirstRowId(SettingsPage page) const;

  ui::Theme theme_;
  std::vector<StyleChoice> styles_;
  SettingsEnvironment env_;
  SettingsPage page_ = SettingsPage::Graphics;
  ui::WidgetId capturing_ = ui::kNoWidget;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
  std::vector<GameEntry> entries_;  // what SetGames was given, but for what has no settings
  std::vector<GameEntry> games_;    // those of them the page shown has tabs for
  std::string gameId_;  // game shown on the Games and Mods pages
  std::vector<GameOptionList> gameOptions_;
  int gamesScroll_ = 0;                    // how far the Games page's list is scrolled, in virtual units
  ui::WidgetId gamesFocus_ = ui::kNoWidget;  // the focus the list last scrolled to
  std::string uninstallRequest_;
};

}  // namespace ssx::launcher
