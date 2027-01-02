#pragma once

#include "ssx/launcher/game_catalog.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/launcher/settings.h"
#include "ssx/platform/window.h"
#include "ssx/render/button_images.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <memory>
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
  bool touchScreen = false;  // there is one: otherwise its settings are left out
  std::string logsFolder;      // where log files go, in the same way
  std::string picturesFolder;  // where F12's pictures go, if the system can show a folder; otherwise the row for it is left out
  bool discord = false;        // it can be told what is played
};

// In the order of the list.
enum class SettingsPage { Games, Display, Graphics, Audio, Controls, Mods, Launcher, Count };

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
  std::string about;                      // what it does, shown while it has the focus
  platform::PadInput plays = platform::PadInput::Unknown;  // isKey: what of a controller the key stands for
  int layoutOf = 0;                       // the choice of how the controls of player 1 or 2 are laid out
  std::vector<GameOptionChoice> labels;   // isKey: what it does under another layout, by the layout's id
  int least = 0, most = 0;                // with a `most`: a slider in percent between these two, defaultChoice at first
};
// The key chosen for an option that is one; a stored one that isn't a key any more counts as the default.
platform::Key GameOptionKey(const GameOptionValues& values, std::string_view gameId, const GameOption& option);
// Every control with a key can be moved to something else on a controller as well, stored as an option of its own beside
// the key's: "pad_jump" for "key_jump", or "pad2_jump" for player 2. That is the Custom layout, one for each player, which
// is kept while another is chosen.
std::string PadOptionKey(const GameOption& option, int player = 1);
struct GameOptionList;
// How a game's controls are laid out for player 1 or 2: one of the game's own ways, and whether the player's own buttons
// go on top of it. The game itself only ever hears of its own.
struct ControlLayout {
  std::string own;
  bool custom = false;
};
inline constexpr const char* kCustomLayout = "custom";
ControlLayout GameLayout(const GameOptionValues& values, const GameOptionList& list, int player);
// What on a controller plays a control: what the player gave it, if their layout is Custom.
platform::PadInput GamePadInput(const GameOptionValues& values, const GameOptionList& list, const GameOption& option, int player = 1);
struct GameOptionList {
  std::string gameId;
  std::vector<GameOption> options;
  // SSX Online's: the game's own list, whose layout, buttons and keys these controls have (matched by GameOption::plays) until
  // the player makes them Custom.
  std::shared_ptr<const GameOptionList> game = nullptr;
};
// Makes SSX Online's list go by the game's own, with a choice of layout ("online_controls") in front.
void FollowGameControls(GameOptionList& online, const GameOptionList& game);
// The same as above for any of the lists.
platform::Key GameOptionKey(const GameOptionValues& values, const GameOptionList& list, const GameOption& option);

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
  // The looks offered beside the launcher's own (Settings > Launcher).
  void SetStyles(std::vector<StyleChoice> styles) { styles_ = std::move(styles); }
  void SetOwnStylesDir(std::string dir) { ownStylesDir_ = std::move(dir); }  // shown beside the choice; empty: not
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void SetTouchScreen() { env_.touchScreen = true; }  // somebody touched one that the system hadn't told of
  // A controller's buttons as pictures, and whose they are, for the controls that are set here. Null: names alone.
  void SetPadPictures(render::ButtonImages* pictures, render::ButtonSet set) { padPictures_ = pictures, padSet_ = set; }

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
  bool PageHasTabs() const { return games_.size() > 1 && HasTabStrip(); }
  // A window over the page, with the buttons or the keys of a game's controls, or the launcher's own keys.
  bool WindowOpen() const { return window_ != Window::None; }
  // Where the line that says what the buttons do goes under it: its left edge and the line's middle, in virtual units.
  Vec2 WindowHints() const { return windowHints_; }
  // Where the list of pages ends, in virtual units.
  float ListBottom() const { return listBottom_; }

  // The games the Games page offers, and SSX Online with its own settings beside them.
  // The app passes its catalog every frame so install states stay current.
  void SetGames(const std::vector<GameEntry>& entries);
  // Which game the Games page shows; ignored if the id is not in the list.
  void SelectGame(std::string_view gameId);
  // Each game's own options, from its module (the app gathers them from games/<title>). A game that has some for its
  // controls gets a tab on the Controls page as well, as SSX Online does.
  void SetGameOptions(std::vector<GameOptionList> lists) { gameOptions_ = std::move(lists); }
  // What each game lets players choose about its look in SSX Online, on or off: listed on SSX Online's tab under the game's
  // name, and stored apart from what the game itself is set to (OnlineLookKey).
  void SetOnlineLooks(std::vector<GameOptionList> lists) { onlineLooks_ = std::move(lists); }
  // The controls of each game that can be played there, all of them keys (GameOption::isKey): on SSX Online's tab of Controls.
  // Their own keys say that they are SSX Online's ("key_online_jump"), so they never touch the game's.
  void SetOnlineControls(std::vector<GameOptionList> lists) { onlineControls_ = std::move(lists); }
  static std::string OnlineLookKey(std::string_view key) { return "online_" + std::string(key); }
  static ui::WidgetId GameOptionId(std::string_view gameId, std::string_view key) {
    return ui::HashId(std::string("game_option:") + std::string(gameId) + "." + std::string(key));
  }
  const std::string& SelectedGame() const { return gameId_; }
  // For somebody who comes from a race in SSX Online: the focus goes to what they can set for the game it is played as.
  void ShowPlayed(std::string_view gameId) { played_ = gameId; }
  // The headings of a page open and close what is under them, which is kept (Settings::closedCategories) by this name.
  static std::string CategoryKey(SettingsPage page, std::string_view tab, std::string_view title);
  static ui::WidgetId CategoryId(SettingsPage page, std::string_view tab, std::string_view title) { return ui::HashId("settings_category:" + CategoryKey(page, tab, title)); }

  // The mods that can be switched on the Mods page, and whether it has a way to the Workshop.
  // They have to stay until the page is drawn.
  void SetMods(const std::vector<WorkshopMod>* mods, bool workshop) { mods_ = mods, offersWorkshop_ = workshop; }
  struct ModSwitch {
    std::string gameId, id;
    bool on = false;
  };
  std::optional<ModSwitch> TakeModSwitch() { return std::exchange(modSwitch_, std::nullopt); }
  // What runs was started with other mods than are on now: its page offers to start it again, and says `what` that brings. Empty: not.
  void SetModRestart(std::string gameId, std::string what) { modRestart_ = {std::move(gameId), std::move(what)}; }
  bool TakeModRestart() { return std::exchange(modRestartAsked_, false); }
  bool TakeWorkshopRequest() { return std::exchange(workshopRequest_, false); }
  static ui::WidgetId WorkshopId() { return ui::HashId("settings_workshop"); }
  static ui::WidgetId ModId(std::string_view gameId, std::string_view id) { return ui::HashId("settings_mod:" + std::string(gameId) + "/" + std::string(id)); }
  // Game id whose Uninstall row was activated since the last call, else empty. The app asks
  // for confirmation; the screen deletes nothing itself.
  std::string TakeUninstallRequest() { return std::exchange(uninstallRequest_, std::string()); }
  // Whether the player asked to see the folder with the pictures since the last call.
  bool TakeLogsRequest() { return std::exchange(logsRequest_, false); }
  bool TakePicturesRequest() { return std::exchange(picturesRequest_, false); }
  // Focus id of a game's tab on the Games, Controls and Mods pages; kLauncherTab is the launcher's own on Controls.
  static ui::WidgetId GameTabId(std::string_view gameId) { return ui::HashId(std::string("game_tab:") + std::string(gameId)); }
  static constexpr std::string_view kLauncherTab = "launcher";
  // SSX Online's rows on the Games page, and Vibration on Controls.
  enum class OnlineRow { RenderDistance, RiderDetail, Names, Speed, Vibration, Ghost, SideBySide, ShareOutfits, GoOn, SendRuns, Direct, Chat, FieldOfView };
  static ui::WidgetId OnlineRowId(OnlineRow row) { return ui::HashId("online_setting", static_cast<int>(row)); }
  // The same for the row that clears the kept disc image.
  std::string TakeClearImageRequest() { return std::exchange(clearImageRequest_, std::string()); }
  static ui::WidgetId ClearImageId() { return ui::HashId("game_clear_image"); }
  static ui::WidgetId UninstallId() { return ui::HashId("game_uninstall"); }
  // The rows of a game's tab on Controls that open a window, and the buttons in one. What resets asks to be pressed twice.
  static ui::WidgetId PadWindowId(int player = 1) { return ui::HashId("controls_pad", player); }
  static ui::WidgetId KeyWindowId() { return ui::HashId("controls_keys"); }
  // The same on SSX Online's, for one of its games.
  static ui::WidgetId OnlinePadWindowId(std::string_view gameId) { return ui::HashId("online_pad:" + std::string(gameId)); }
  static ui::WidgetId OnlineKeyWindowId(std::string_view gameId) { return ui::HashId("online_keys:" + std::string(gameId)); }
  static ui::WidgetId WindowResetId() { return ui::HashId("window_reset"); }
  static ui::WidgetId WindowDoneId() { return ui::HashId("window_done"); }
  static ui::WidgetId ResetId() { return ui::HashId("settings_reset"); }  // the row at the end of a page

private:
  struct Frame;
  struct PageRows;  // the rows of a page as they are put together
  void DrawGraphics(Frame& f, GraphicsSettings& g);
  void DrawDisplay(Frame& f, Settings& settings);
  void DrawAudio(Frame& f, AudioSettings& a);
  void DrawControls(Frame& f, Settings& settings);
  void DrawGames(Frame& f, Settings& settings);
  void DrawLauncher(Frame& f, Settings& settings);
  void DrawMods(Frame& f);
  // What is on a page: rows and headings, which scroll when they are longer than the screen, and under them what the row
  // with the focus is about.
  struct Line {
    float height;                     // virtual units
    ui::WidgetId id = ui::kNoWidget;  // what takes the focus, if anything does
    std::function<void(const Rect& row, float y)> draw;
    bool heading = false;
    std::string about;
    bool changed = false;  // not as it is at first: gets a mark. Of a heading: something in it, while it is closed
    // A heading's own.
    std::string title = {}, key = {};
    bool open = true;
  };
  void DrawCategory(Frame& f, const Line& line, float y);
  bool IsOpen(const std::string& key) const;
  void DrawLines(Frame& f, const PageRows& page);
  void DrawAbout(Frame& f, std::string_view text);
  // A game's options, under the headings it gives: those for its controls, or all the others.
  static void AddGameOption(PageRows& page, const std::string& gameId, const GameOption& option, const std::string& key, GameOptionValues& values);
  void AddLayout(PageRows& page, const GameOptionList& list, const GameOption& option, GameOptionValues& values);
  void AddPadWindow(PageRows& page, const GameEntry& game, const GameOptionList& list, const GameOptionValues& values, int player);
  void AddOnlineControls(PageRows& page, const GameOptionList& list, const std::string& name, GameOptionValues& values);
  void AddOptions(PageRows& page, const GameEntry& game, GameOptionValues& values, bool controls);

  // The windows of the Controls page. Every control is there at once, in two columns.
  enum class Window { None, Pad, Keys, MenuKeys };  // Pad: of player windowPlayer_
  void OpenWindow(ui::Context& ui, Window window, ui::WidgetId from, ui::WidgetId first);
  void DrawWindow(Frame& f, Settings& settings);
  void BindPad(Frame& f, const Rect& row, GameOptionValues& values, const GameOptionList& list, const GameOption& option);
  void BindKey(Frame& f, const Rect& row, GameOptionValues& values, const GameOptionList& list, const GameOption& option);
  void BindMenuKey(Frame& f, const Rect& row, ControlSettings& controls, int action);
  // Whether a button that resets something was pressed for the second time; the first only asks.
  bool Sure(ui::Context& ui, ui::WidgetId id, bool pressed);
  bool HasTabStrip() const { return page_ == SettingsPage::Controls || page_ == SettingsPage::Games || page_ == SettingsPage::Mods; }
  const GameOptionList* OptionsOf(std::string_view gameId) const;
  // The tab strip at the top of the Games and Controls pages; returns the shown game.
  const GameEntry& DrawGameTabs(Frame& f);
  void GameTab(Frame& f, const GameEntry& game, const Rect& rect, float selected, float hot, bool outlined, float opacity);

  void ListTabs();
  void StepTab(ui::Context& ui, int step);
  bool IsSideBarId(ui::WidgetId id) const;
  ui::WidgetId FirstRowId(SettingsPage page) const;

  ui::Theme theme_;
  std::vector<StyleChoice> styles_;
  std::string ownStylesDir_;
  SettingsEnvironment env_;
  SettingsPage page_ = SettingsPage::Games;
  ui::WidgetId capturing_ = ui::kNoWidget;
  double captureStart_ = 0.0;             // when it began to listen for a controller's button
  ui::WidgetId asked_ = ui::kNoWidget;    // what is reset if it is pressed once more
  Window window_ = Window::None;
  int windowPlayer_ = 1;
  std::string windowOnline_;  // the game whose controls in SSX Online it has; empty for those of the tab's game
  const GameOptionList* WindowList() const;
  ui::WidgetId windowFrom_ = ui::kNoWidget;  // the row that opened it
  Vec2 windowHints_;
  render::ButtonImages* padPictures_ = nullptr;
  render::ButtonSet padSet_ = render::ButtonSet::PlayStation;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
  float listBottom_ = 0.0f;
  std::vector<GameEntry> entries_;  // what SetGames was given, but for what has no settings
  std::vector<GameEntry> games_;    // those of them the page shown has tabs for
  std::string gameId_;  // game shown on the Games page
  std::string controlsTab_{kLauncherTab};  // and on the Controls page
  std::vector<GameOptionList> gameOptions_, onlineLooks_, onlineControls_;
  std::string modsTab_;                    // and on the Mods page
  std::string& ShownTab() { return page_ == SettingsPage::Controls ? controlsTab_ : page_ == SettingsPage::Mods ? modsTab_ : gameId_; }
  std::string scrolledTab_;                // the page and tab the list was last drawn for
  int gamesScroll_ = 0;                    // how far that list is scrolled, in virtual units
  ui::WidgetId gamesFocus_ = ui::kNoWidget;  // the focus the list last scrolled to
  float tabsScroll_ = 0.0f, tabsTarget_ = 0.0f;  // how far the strip of games is, and is going, in virtual units
  std::string tabsShown_;                        // the page and tab it last went to
  std::vector<std::string>* closed_ = nullptr;   // the settings' own, during Update
  std::string played_;
  const std::vector<WorkshopMod>* mods_ = nullptr;
  bool offersWorkshop_ = false;
  std::optional<ModSwitch> modSwitch_;
  bool workshopRequest_ = false;
  std::pair<std::string, std::string> modRestart_;
  bool modRestartAsked_ = false;
  std::string uninstallRequest_;
  std::string clearImageRequest_;
  bool logsRequest_ = false;
  bool picturesRequest_ = false;
};

}  // namespace ssx::launcher
