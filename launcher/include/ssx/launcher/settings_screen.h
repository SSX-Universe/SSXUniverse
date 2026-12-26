#pragma once

#include "ssx/launcher/game_catalog.h"
#include "ssx/launcher/settings.h"
#include "ssx/platform/window.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <functional>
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
  bool controls = false;                  // listed on the Controls page, on the game's tab there, instead of the Games page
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
  void SetOwnStylesDir(std::string dir) { ownStylesDir_ = std::move(dir); }  // shown beside the choice; empty: not
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  // Returns true when the user asks to leave (Back row, Esc or gamepad Back; from a page's rows Back goes to the list of
  // pages first).
  bool Update(ui::Context& ui, render::Canvas& canvas, Settings& settings);

  void SetPage(SettingsPage page) { page_ = page; }
  SettingsPage Page() const { return page_; }
  // Focus id of the current page's tab, so callers can put focus there on entry.
  ui::WidgetId TabId(SettingsPage page) const;
  bool CapturingKey() const { return capturing_ != ui::kNoWidget; }
  // Whether the focus is on a page's rows rather than in the list of pages.
  bool OnPage(const ui::Context& ui) const { return ui.FocusedId() != ui::kNoWidget && !IsSideBarId(ui.FocusedId()); }
  // Whether the page shown has tabs, which the shoulder buttons go through while the focus is on it.
  bool PageHasTabs() const { return games_.size() > 1 && (page_ == SettingsPage::Controls || page_ == SettingsPage::Games || page_ == SettingsPage::Mods); }
  // Where the list of pages ends, in virtual units.
  float ListBottom() const { return listBottom_; }

  // The games the Games page offers, and SSX Online with its own settings beside them (Mods has the games only).
  // The app passes its catalog every frame so install states stay current.
  void SetGames(const std::vector<GameEntry>& entries);
  // Which game the Games page shows; ignored if the id is not in the list.
  void SelectGame(std::string_view gameId);
  // Each game's own options, from its module (the app gathers them from games/<title>). A game that has some for its
  // controls gets a tab on the Controls page as well.
  void SetGameOptions(std::vector<GameOptionList> lists) { gameOptions_ = std::move(lists); }
  static ui::WidgetId GameOptionId(std::string_view gameId, std::string_view key) {
    return ui::HashId(std::string("game_option:") + std::string(gameId) + "." + std::string(key));
  }
  const std::string& SelectedGame() const { return gameId_; }
  // Game id whose Uninstall row was activated since the last call, else empty. The app asks
  // for confirmation; the screen deletes nothing itself.
  std::string TakeUninstallRequest() { return std::exchange(uninstallRequest_, std::string()); }
  // Focus id of a game's tab on the Games, Controls and Mods pages; kLauncherTab is the launcher's own on Controls.
  static ui::WidgetId GameTabId(std::string_view gameId) { return ui::HashId(std::string("game_tab:") + std::string(gameId)); }
  static constexpr std::string_view kLauncherTab = "launcher";
  // SSX Online's rows on the Games page.
  enum class OnlineRow { RenderDistance, RiderDetail, Names, Speed, Vibration };
  static ui::WidgetId OnlineRowId(OnlineRow row) { return ui::HashId("online_setting", static_cast<int>(row)); }
  static ui::WidgetId UninstallId() { return ui::HashId("game_uninstall"); }
  static ui::WidgetId ResetKeysId() { return ui::HashId("game_reset_keys"); }

private:
  struct Frame;
  void DrawGraphics(Frame& f, GraphicsSettings& g);
  void DrawDisplay(Frame& f, DisplaySettings& d, std::string& launcherStyle);
  void DrawAudio(Frame& f, AudioSettings& a);
  void DrawControls(Frame& f, ControlSettings& c, GameOptionValues& values);
  void DrawGames(Frame& f, GameOptionValues& values, OnlineSettings& online);
  void DrawOnline(Frame& f, OnlineSettings& online);
  void DrawMods(Frame& f);
  // The list under the tabs, which scrolls when it is longer than the screen.
  struct Line {
    float height;                    // virtual units
    ui::WidgetId id = ui::kNoWidget;  // what takes the focus, if anything does
    std::function<void(const Rect& row, float y)> draw;
    bool heading = false;
  };
  void DrawLines(Frame& f, const std::vector<Line>& lines);
  // A game's options, under the headings it gives: those for its controls, or all the others.
  void AddOptions(Frame& f, std::vector<Line>& lines, const GameEntry& game, GameOptionValues& values, bool controls);
  void AddHeading(Frame& f, std::vector<Line>& lines, std::string_view text);
  const GameOptionList* OptionsOf(std::string_view gameId) const;
  // The tab strip at the top of the Games, Controls and Mods pages; returns the shown game.
  const GameEntry& DrawGameTabs(Frame& f);
  ui::Interaction GameTab(Frame& f, const GameEntry& game, const Rect& rect, bool selected);

  void ListTabs();
  void StepTab(ui::Context& ui, int step);
  bool IsSideBarId(ui::WidgetId id) const;
  ui::WidgetId FirstRowId(SettingsPage page) const;

  ui::Theme theme_;
  std::vector<StyleChoice> styles_;
  std::string ownStylesDir_;
  SettingsEnvironment env_;
  SettingsPage page_ = SettingsPage::Graphics;
  ui::WidgetId capturing_ = ui::kNoWidget;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
  float listBottom_ = 0.0f;
  std::vector<GameEntry> entries_;  // what SetGames was given, but for what has no settings
  std::vector<GameEntry> games_;    // those of them the page shown has tabs for
  std::string gameId_;  // game shown on the Games and Mods pages
  std::string controlsTab_{kLauncherTab};  // and on the Controls page
  std::vector<GameOptionList> gameOptions_;
  std::string& ShownTab() { return page_ == SettingsPage::Controls ? controlsTab_ : gameId_; }
  std::string scrolledTab_;                // the page and tab the list was last drawn for
  int gamesScroll_ = 0;                    // how far that list is scrolled, in virtual units
  ui::WidgetId gamesFocus_ = ui::kNoWidget;  // the focus the list last scrolled to
  std::string uninstallRequest_;
};

}  // namespace ssx::launcher
