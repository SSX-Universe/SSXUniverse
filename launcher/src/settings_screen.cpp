#include "ssx/launcher/settings_screen.h"

#include "screen_common.h"
#include "ssx/launcher/style.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <iterator>
#include <string>

namespace ssx::launcher {
namespace {

using detail::kBarWidth;
using detail::kRowGap;
using detail::kRowHeight;

// Content area rows (virtual units).
constexpr float kContentLeftGap = 80.0f;
constexpr float kContentMaxWidth = 1000.0f;
constexpr float kContentRightMargin = 100.0f;
constexpr float kPageTitleY = 104.0f;  // cap centre of the page title
constexpr float kFirstRowY = 170.0f;
constexpr float kPageRowHeight = 64.0f;
constexpr float kPageRowGap = 8.0f;
constexpr float kRowStep = kPageRowHeight + kPageRowGap;
constexpr float kPageHeadingHeight = detail::kHeadingHeight;

constexpr const char* kPageNames[] = {"Graphics", "Display", "Audio", "Controls", "Games", "Mods"};
static_assert(std::size(kPageNames) == static_cast<size_t>(SettingsPage::Count));

std::string Upper(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

std::string Resolution(int w, int h) { return std::format("{} \xC3\x97 {}", w, h); }

template <size_t N>
int IndexOf(const std::array<int, N>& values, int v) {
  const auto it = std::find(values.begin(), values.end(), v);
  return it == values.end() ? 0 : static_cast<int>(it - values.begin());
}

}  // namespace

struct SettingsScreen::Frame : detail::ScreenFrame {
  float contentLeft = 0.0f;
  float contentWidth = 0.0f;

  // Rect of the i-th row on a page, in pixels.
  Rect Row(int i) const {
    return R(contentLeft, kFirstRowY + static_cast<float>(i) * (kPageRowHeight + kPageRowGap), contentWidth, kPageRowHeight);
  }
  // Virtual y just below row i, for notes.
  float BelowRow(int i) const { return kFirstRowY + static_cast<float>(i) * (kPageRowHeight + kPageRowGap) + 28.0f; }
};

SettingsScreen::SettingsScreen(ui::Theme theme, SettingsEnvironment env) : theme_(theme), env_(std::move(env)) {}

void SettingsScreen::SetGames(const std::vector<GameEntry>& entries) {
  entries_ = entries;
  ListTabs();
}

void SettingsScreen::ListTabs() {
  games_.clear();
  const bool controls = page_ == SettingsPage::Controls;
  if (controls) {
    GameEntry launcher;
    launcher.id = kLauncherTab;
    launcher.name = "Launcher";
    launcher.kind = EntryKind::Game;
    launcher.state = InstallState::Installed;
    games_.push_back(std::move(launcher));
  }
  for (const GameEntry& e : entries_) {
    if (controls) {
      const GameOptionList* options = OptionsOf(e.id);
      if (options && std::any_of(options->options.begin(), options->options.end(), [](const GameOption& o) { return o.controls; })) games_.push_back(e);
      continue;
    }
    if (e.kind == EntryKind::Game || (e.kind == EntryKind::Online && page_ != SettingsPage::Mods)) games_.push_back(e);
  }
  const bool known = std::any_of(games_.begin(), games_.end(), [&](const GameEntry& g) { return g.id == ShownTab(); });
  if (!known) ShownTab() = games_.empty() ? std::string() : games_.front().id;
}

const GameOptionList* SettingsScreen::OptionsOf(std::string_view gameId) const {
  for (const GameOptionList& l : gameOptions_) {
    if (l.gameId == gameId) return &l;
  }
  return nullptr;
}

void SettingsScreen::SelectGame(std::string_view gameId) {
  controlsTab_ = gameId;  // the launcher's tab when it has none there
  for (const GameEntry& g : games_) {
    if (g.id == gameId) gameId_ = g.id;
  }
}

ui::WidgetId SettingsScreen::TabId(SettingsPage page) const { return ui::HashId("settings_tab", static_cast<int>(page)); }

bool SettingsScreen::IsSideBarId(ui::WidgetId id) const {
  if (id == ui::HashId("settings_back")) return true;
  for (int i = 0; i < static_cast<int>(SettingsPage::Count); ++i) {
    if (id == TabId(static_cast<SettingsPage>(i))) return true;
  }
  return false;
}

ui::WidgetId SettingsScreen::FirstRowId(SettingsPage page) const {
  switch (page) {
    case SettingsPage::Graphics: return ui::HashId("gfx_api");
    case SettingsPage::Display: return ui::HashId("disp_mode");
    case SettingsPage::Audio: return ui::HashId("aud_master");
    case SettingsPage::Controls: return GameTabId(controlsTab_);
    case SettingsPage::Games:
    case SettingsPage::Mods: return GameTabId(gameId_);  // the selected game's tab
    case SettingsPage::Count: break;
  }
  return ui::kNoWidget;
}

// The shoulder buttons: the next tab on a page that has some, else the next page, with the focus kept where it was.
void SettingsScreen::StepTab(ui::Context& ui, int step) {
  ui.AddCue(ui::Cue::Move);
  const bool onPage = OnPage(ui);
  const auto next = [step](int at, int count) { return (at + step + count) % count; };
  if (onPage && PageHasTabs()) {
    int at = 0;
    for (size_t i = 0; i < games_.size(); ++i) {
      if (games_[i].id == ShownTab()) at = static_cast<int>(i);
    }
    ShownTab() = games_[static_cast<size_t>(next(at, static_cast<int>(games_.size())))].id;
    ui.SetFocus(GameTabId(ShownTab()));
    return;
  }
  page_ = static_cast<SettingsPage>(next(static_cast<int>(page_), static_cast<int>(SettingsPage::Count)));
  ListTabs();
  ui.SetFocus(onPage ? FirstRowId(page_) : TabId(page_));
}

bool SettingsScreen::Update(ui::Context& ui, render::Canvas& canvas, Settings& settings) {
  Frame f{detail::MakeFrame(ui, canvas)};
  f.contentLeft = kBarWidth + kContentLeftGap;
  f.contentWidth = std::min(kContentMaxWidth, f.W - f.contentLeft - kContentRightMargin);

  // Moving between the side bar and the page with a controller should be predictable,
  // not whatever happens to be level: entering a page lands on its first row, and
  // leaving it returns to the current page's tab (never switching pages by accident).
  const ui::WidgetId focus = ui.FocusedId();
  if (ui.UsingNav() && focus != lastFocus_ && lastFocus_ != ui::kNoWidget && focus != ui::kNoWidget) {
    const bool wasSideBar = IsSideBarId(lastFocus_);
    const bool isSideBar = IsSideBarId(focus);
    if (wasSideBar && !isSideBar) ui.SetFocus(FirstRowId(page_));
    else if (!wasSideBar && isSideBar) ui.SetFocus(TabId(page_));
  }
  if (const int step = (ui.Input().navNextTab ? 1 : 0) - (ui.Input().navPrevTab ? 1 : 0); step != 0 && ui.InteractionEnabled()) StepTab(ui, step);

  detail::DrawBackground(f, theme_, true);
  detail::DrawSideBar(f, theme_);

  // --- Tabs ---
  bool leave = false, enter = false;
  ui.SetDefaultFocus(TabId(page_));
  float y = detail::kListTop;
  for (int i = 0; i < static_cast<int>(SettingsPage::Count); ++i) {
    const auto page = static_cast<SettingsPage>(i);
    const ui::Interaction ia = detail::SideBarRow(f, theme_, TabId(page), y, kPageNames[i], page_ == page);
    if (ia.clicked || (ia.focused && ui.UsingNav())) page_ = page;
    if (ia.clicked && ui.AcceptedByNav(TabId(page))) enter = true;
    y += kRowHeight + kRowGap;
  }
  ListTabs();
  if (enter) ui.SetFocus(FirstRowId(page_));  // onto the page
  y += 20.0f;
  detail::DrawSideBarDivider(f, theme_, y);
  y += 20.0f;
  if (detail::SideBarRow(f, theme_, ui::HashId("settings_back"), y, "Back", false).clicked) leave = true;
  listBottom_ = y + kRowHeight;
  ui.LinkWrap(TabId(SettingsPage::Graphics), ui::NavDirection::Up, ui::HashId("settings_back"));
  ui.LinkWrap(ui::HashId("settings_back"), ui::NavDirection::Down, TabId(SettingsPage::Graphics));

  // Back on keyboard or gamepad. Input() withholds it while a key is being captured.
  // From a page's rows it goes back to the list of pages, as Accept there came to them.
  if (ui.Input().navCancel && ui.InteractionEnabled()) {
    if (ui.UsingNav() && OnPage(ui)) ui.SetFocus(TabId(page_));
    else leave = true;
  }

  // --- Page ---
  const std::string title = Upper(kPageNames[static_cast<int>(page_)]);
  const float titlePx = 72 * f.s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx,
                          Vec2(f.contentLeft * f.s, f.CapBaseline(theme_.fontBold, titlePx, kPageTitleY * f.s)),
                          theme_.textPrimary, title);

  switch (page_) {
    case SettingsPage::Graphics: DrawGraphics(f, settings.graphics); break;
    case SettingsPage::Display: DrawDisplay(f, settings.display, settings.launcherStyle); break;
    case SettingsPage::Audio: DrawAudio(f, settings.audio); break;
    case SettingsPage::Controls: DrawControls(f, settings.controls, settings.gameOptions); break;
    case SettingsPage::Games: DrawGames(f, settings.gameOptions, settings.online); break;
    case SettingsPage::Mods: DrawMods(f); break;
    case SettingsPage::Count: break;
  }

  if (leave && capturing_ != ui::kNoWidget) {
    capturing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
  }
  lastFocus_ = leave ? ui::kNoWidget : ui.FocusedId();
  return leave;
}

void SettingsScreen::DrawGraphics(Frame& f, GraphicsSettings& g) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;

  ui::InfoRow(ui, c, theme_, f.Row(0), "Renderer", env_.renderer);

  // Graphics API (SDL_GPU driver). Takes effect at the next start.
  std::vector<std::string> apiIds = {""};
  for (const std::string& d : env_.gpuDrivers) apiIds.push_back(d);
  std::vector<std::string> apiLabels;
  for (const std::string& id : apiIds) apiLabels.push_back(GpuDriverLabel(id));
  int api = static_cast<int>(std::find(apiIds.begin(), apiIds.end(), g.gpuDriver) - apiIds.begin());
  if (api >= static_cast<int>(apiIds.size())) api = 0;
  if (ui::OptionRow(ui, c, theme_, ui::HashId("gfx_api"), f.Row(1), "Graphics API", api, apiLabels)) {
    g.gpuDriver = apiIds[static_cast<size_t>(api)];
  }

  ui::ToggleRow(ui, c, theme_, ui::HashId("gfx_vsync"), f.Row(2), "VSync", g.vsync);

  static const std::vector<std::string> kLimitLabels = [] {
    std::vector<std::string> v;
    for (int fps : kFrameLimits) {
      v.push_back(fps == 0                     ? std::string("Match display")
                  : fps == kUnlimitedFrameRate ? std::string("Unlimited (Not recommended)")
                                               : std::format("{} FPS", fps));
    }
    return v;
  }();
  int limit = IndexOf(kFrameLimits, g.frameLimit);
  if (ui::OptionRow(ui, c, theme_, ui::HashId("gfx_limit"), f.Row(3), "Frame rate", limit, kLimitLabels)) {
    g.frameLimit = kFrameLimits[static_cast<size_t>(limit)];
  }

  static const std::vector<std::string> kScaleLabels = [] {
    std::vector<std::string> v;
    for (int pct : kUiScales) v.push_back(std::format("{}%", pct));
    return v;
  }();
  int scale = IndexOf(kUiScales, g.uiScale);
  if (ui::OptionRow(ui, c, theme_, ui::HashId("gfx_scale"), f.Row(4), "UI scale", scale, kScaleLabels)) {
    g.uiScale = kUiScales[static_cast<size_t>(scale)];
  }

  ui::ToggleRow(ui, c, theme_, ui::HashId("gfx_fps"), f.Row(5), "Show FPS counter", g.showFps);
  if (ui::ButtonRow(ui, c, theme_, ui::HashId("gfx_reset"), f.Row(6), "Reset graphics settings", "Reset")) g = GraphicsSettings{};

  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(7),
                   "Graphics API changes apply the next time SSX Universe starts. The software renderer is not built yet.");
}

void SettingsScreen::DrawDisplay(Frame& f, DisplaySettings& d, std::string& launcherStyle) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;

  static const std::vector<std::string> kModeLabels = {"Windowed", "Borderless", "Fullscreen"};
  int mode = static_cast<int>(d.mode);
  if (ui::OptionRow(ui, c, theme_, ui::HashId("disp_mode"), f.Row(0), "Window mode", mode, kModeLabels)) {
    d.mode = static_cast<platform::WindowMode>(mode);
  }

  if (d.mode == platform::WindowMode::Borderless) {
    // Borderless always covers the desktop, so there is nothing to choose.
    int zero = 0;
    const std::vector<std::string> desktop = {Resolution(env_.desktopWidth, env_.desktopHeight) + "  (desktop)"};
    ui::OptionRow(ui, c, theme_, ui::HashId("disp_res"), f.Row(1), "Resolution", zero, desktop, false);
  } else {
    std::vector<std::pair<int, int>> sizes;
    for (const platform::DisplayMode& m : env_.displayModes) {
      if (m.width >= 640 && m.height >= 360) sizes.emplace_back(m.width, m.height);
    }
    if (std::find(sizes.begin(), sizes.end(), std::make_pair(d.width, d.height)) == sizes.end()) {
      sizes.emplace_back(d.width, d.height);  // keep a custom size selectable
      std::sort(sizes.begin(), sizes.end(), std::greater<>());
    }
    std::vector<std::string> labels;
    for (const auto& [w, h] : sizes) labels.push_back(Resolution(w, h));
    int index = static_cast<int>(std::find(sizes.begin(), sizes.end(), std::make_pair(d.width, d.height)) - sizes.begin());
    if (ui::OptionRow(ui, c, theme_, ui::HashId("disp_res"), f.Row(1), "Resolution", index, labels)) {
      d.width = sizes[static_cast<size_t>(index)].first;
      d.height = sizes[static_cast<size_t>(index)].second;
    }
  }

  static const std::vector<std::string> kAspectLabels = [] {
    std::vector<std::string> v;
    for (const AspectRatioPreset& p : kAspectRatios) v.push_back(p.label);
    return v;
  }();
  int aspect = 0;
  for (size_t i = 0; i < kAspectRatios.size(); ++i) {
    if (d.aspectRatio == kAspectRatios[i].id) aspect = static_cast<int>(i);
  }
  if (ui::OptionRow(ui, c, theme_, ui::HashId("disp_aspect"), f.Row(2), "Aspect ratio", aspect, kAspectLabels)) {
    d.aspectRatio = kAspectRatios[static_cast<size_t>(aspect)].id;
  }

  // The launcher's look: its own, that of the game launched last, one from an installed game, or one the
  // player made. The choice is kept while its game isn't installed.
  std::vector<std::string> styleLabels = {"SSX Universe", "Last game played"};
  const int firstListed = static_cast<int>(styleLabels.size());
  int style = launcherStyle == kLastGameStyle ? 1 : 0;
  for (const StyleChoice& choice : styles_) {
    if (choice.id == launcherStyle) style = static_cast<int>(styleLabels.size());
    styleLabels.push_back(choice.name);
  }
  if (ui::OptionRow(ui, c, theme_, ui::HashId("disp_style"), f.Row(3), "Launcher style", style, styleLabels)) {
    launcherStyle = style == 0 ? kDefaultStyle : style == 1 ? kLastGameStyle : styles_[static_cast<size_t>(style - firstListed)].id;
  }

  if (ui::ButtonRow(ui, c, theme_, ui::HashId("disp_reset"), f.Row(4), "Reset display settings", "Reset")) d = DisplaySettings{};
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(5), "Display changes apply immediately.");
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(5) + 40,
                   "Aspect ratio draws the picture in that shape with black bars around it. 4:3 is how these games looked on");
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(5) + 76, "the TVs of the PS2 and GameCube era.");
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(5) + 116, "Launcher style: games bring their own, made from your copy. \"Last game played\" follows the game you started last,");
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(5) + 152, "and on the main screen shows the look of the game you are on.");
  if (!ownStylesDir_.empty()) {
    detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(5) + 192, "Your own styles go here, a folder for each (docs/launcher-styles.md says how):");
    detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(5) + 228, ownStylesDir_);
  }
}

void SettingsScreen::DrawAudio(Frame& f, AudioSettings& a) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;

  ui::SliderRow(ui, c, theme_, ui::HashId("aud_master"), f.Row(0), "Master volume", a.master, 0, 100, 5, "%");
  ui::SliderRow(ui, c, theme_, ui::HashId("aud_music"), f.Row(1), "Music", a.music, 0, 100, 5, "%");
  ui::SliderRow(ui, c, theme_, ui::HashId("aud_effects"), f.Row(2), "Sound effects", a.effects, 0, 100, 5, "%");
  ui::SliderRow(ui, c, theme_, ui::HashId("aud_voice"), f.Row(3), "Voice", a.voice, 0, 100, 5, "%");
  ui::ToggleRow(ui, c, theme_, ui::HashId("aud_launcher_music"), f.Row(4), "Mute launcher background music", a.muteLauncherMusic);
  ui::ToggleRow(ui, c, theme_, ui::HashId("aud_lobby"), f.Row(5), "Mute online lobby sounds", a.muteLobby);
  ui::ToggleRow(ui, c, theme_, ui::HashId("aud_bg"), f.Row(6), "Mute when in background", a.muteInBackground);
  if (ui::ButtonRow(ui, c, theme_, ui::HashId("aud_reset"), f.Row(7), "Reset audio settings", "Reset")) a = AudioSettings{};

  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(8),
                   "Master is for everything. The others are for the launcher's menus and for games that keep their sounds apart.");
}

void SettingsScreen::DrawControls(Frame& f, ControlSettings& ctl, GameOptionValues& values) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;

  // The launcher's own, and a tab for each game that has controls to set.
  const GameEntry& tab = DrawGameTabs(f);
  std::vector<Line> lines;
  if (tab.id != kLauncherTab) {
    AddOptions(f, lines, tab, values, true);
    DrawLines(f, lines);
    return;
  }

  const ui::WidgetId deadzone = ui::HashId("ctl_deadzone"), swap = ui::HashId("ctl_swap"), prompts = ui::HashId("ctl_prompts"), touch = ui::HashId("ctl_touch"), reset = ui::HashId("ctl_reset");
  lines.push_back({kRowStep, deadzone, [&](const Rect& row, float) { ui::SliderRow(ui, c, theme_, deadzone, row, "Stick deadzone", ctl.stickDeadzone, 0, 50, 5, "%"); }});
  lines.push_back({kRowStep, swap, [&](const Rect& row, float) { ui::ToggleRow(ui, c, theme_, swap, row, "Swap confirm and back buttons", ctl.swapConfirmBack); }});
  lines.push_back({kRowStep, prompts, [&](const Rect& row, float) {
    static const std::vector<std::string> kLabels = [] {
      std::vector<std::string> v;
      for (const ButtonPromptPreset& p : kButtonPrompts) v.push_back(p.label);
      return v;
    }();
    int index = ButtonPromptIndex(ctl.buttonPrompts);
    if (ui::OptionRow(ui, c, theme_, prompts, row, "Button prompts", index, kLabels)) ctl.buttonPrompts = kButtonPrompts[static_cast<size_t>(index)].id;
  }});
  lines.push_back({kRowStep, touch, [&](const Rect& row, float) { ui::ToggleRow(ui, c, theme_, touch, row, "Touch screen controls in games", ctl.touchControls); }});
  for (int i = 0; i < kMenuActionCount; ++i) {
    const ui::WidgetId id = ui::HashId("ctl_key", i);
    lines.push_back({kRowStep, id, [&, i, id](const Rect& row, float) {
      platform::Key& key = ctl.menuKeys[static_cast<size_t>(i)];
      const platform::Key before = key;
      if (!ui::KeyBindRow(ui, c, theme_, id, row, MenuActionLabel(static_cast<MenuAction>(i)), key, capturing_)) return;
      // A key can only do one thing: the action that had it gets the old key.
      for (int j = 0; j < kMenuActionCount; ++j) {
        if (j != i && ctl.menuKeys[static_cast<size_t>(j)] == key) ctl.menuKeys[static_cast<size_t>(j)] = before;
      }
    }});
  }
  lines.push_back({kRowStep, reset, [&](const Rect& row, float) {
    if (ui::ButtonRow(ui, c, theme_, reset, row, "Reset control settings", "Reset")) ctl = ControlSettings{};
  }});
  DrawLines(f, lines);
}

ui::Interaction SettingsScreen::GameTab(Frame& f, const GameEntry& game, const Rect& rect, bool selected) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const ui::WidgetId id = GameTabId(game.id);
  const ui::Interaction ia = f.ui.Interact(id, rect);
  const float sel = f.ui.Animate(id ^ 0xA5A5A5A5u, selected ? 1.0f : 0.0f);
  const float hot = f.ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);

  c.FillRect(rect, theme_.RowFill(theme_.Ink(0.04f + 0.08f * sel + 0.06f * hot), hot), theme_.Round(10 * s));
  // Accent bar along the bottom of the selected tab.
  c.FillRect(Rect(rect.x + 14 * s, rect.y + rect.h - 6 * s, rect.w - 28 * s, 4 * s), theme_.accent.MulAlpha(sel), theme_.Round(2 * s));
  if (ia.focused && f.ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));

  // Name centred, shrunk to fit narrow tabs; installed games read brighter.
  float px = 28 * s;
  const float maxW = rect.w - 20 * s;
  const float w = c.MeasureText(theme_.fontSemiBold, px, game.name);
  if (w > maxW && w > 0.0f) px *= maxW / w;
  const float width = c.MeasureText(theme_.fontSemiBold, px, game.name);
  const bool installed = game.state != InstallState::NotInstalled;
  const Color color = theme_.OnRow(Color::Lerp(theme_.textDim, theme_.textPrimary, std::max({sel, hot * 0.8f, installed ? 0.45f : 0.0f})), hot);
  c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(rect.Center().x - width * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, rect.Center().y - 1 * s)),
                     color, game.name);
  return ia;
}

const GameEntry& SettingsScreen::DrawGameTabs(Frame& f) {
  ui::Context& ui = f.ui;
  // One tab per game across the top of the page, in place of the first row. Moving onto a
  // tab with a controller selects it, like the page tabs in the side bar. Opening settings
  // from the main screen starts on the game selected there.
  int index = 0;
  for (size_t i = 0; i < games_.size(); ++i) {
    if (games_[i].id == ShownTab()) index = static_cast<int>(i);
  }
  const Rect bar = f.Row(0);
  const float gap = 8 * f.s;
  const float tabW = (bar.w - gap * static_cast<float>(games_.size() - 1)) / static_cast<float>(games_.size());
  for (size_t i = 0; i < games_.size(); ++i) {
    const Rect rect(bar.x + static_cast<float>(i) * (tabW + gap), bar.y, tabW, bar.h);
    const ui::Interaction ia = GameTab(f, games_[i], rect, static_cast<int>(i) == index);
    if (ia.clicked || (ia.focused && ui.UsingNav())) index = static_cast<int>(i);
    // From tab to tab: the row below can be nearer than the next one.
    ui.LinkNav(GameTabId(games_[i].id), ui::NavDirection::Right, GameTabId(games_[std::min(i + 1, games_.size() - 1)].id));
    if (i > 0) ui.LinkNav(GameTabId(games_[i].id), ui::NavDirection::Left, GameTabId(games_[i - 1].id));
  }
  ShownTab() = games_[static_cast<size_t>(index)].id;
  return games_[static_cast<size_t>(index)];
}

// SSX Online's own settings, which have nothing to do with those of the games beside it.
void SettingsScreen::DrawOnline(Frame& f, OnlineSettings& online) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const auto row = [&](OnlineRow r) { return f.Row(1 + static_cast<int>(r)); };
  int distance = 0;
  for (size_t i = 0; i < kRenderDistances.size(); ++i) {
    if (kRenderDistances[i] == online.renderDistance) distance = static_cast<int>(i);
  }
  if (ui::OptionRow(ui, c, theme_, OnlineRowId(OnlineRow::RenderDistance), row(OnlineRow::RenderDistance), "Render distance", distance,
                    {"Original", "Far", "Very far", "Maximum"})) {
    online.renderDistance = kRenderDistances[static_cast<size_t>(distance)];
  }
  int detail = online.fullRiderDetail ? 1 : 0;
  if (ui::OptionRow(ui, c, theme_, OnlineRowId(OnlineRow::RiderDetail), row(OnlineRow::RiderDetail), "Rider detail", detail, {"Original", "High"})) {
    online.fullRiderDetail = detail == 1;
  }
  ui::ToggleRow(ui, c, theme_, OnlineRowId(OnlineRow::Names), row(OnlineRow::Names), "Show riders' names through things in front of them", online.namesShowThrough);
  int speed = online.metricSpeed ? 1 : 0;
  if (ui::OptionRow(ui, c, theme_, OnlineRowId(OnlineRow::Speed), row(OnlineRow::Speed), "Speed units", speed, {"mph", "km/h"})) {
    online.metricSpeed = speed == 1;
  }
  ui::ToggleRow(ui, c, theme_, OnlineRowId(OnlineRow::Vibration), row(OnlineRow::Vibration), "Vibration", online.vibration);
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(6), "These change only SSX Online's races, and take effect at once.");
  const ui::WidgetId first = OnlineRowId(OnlineRow::RenderDistance);
  for (const GameEntry& g : games_) ui.LinkNav(GameTabId(g.id), ui::NavDirection::Down, first);
  ui.LinkNav(first, ui::NavDirection::Up, GameTabId(gameId_));
}

platform::Key GameOptionKey(const GameOptionValues& values, std::string_view gameId, const GameOption& option) {
  const platform::Key key = platform::KeyFromId(GameOptionText(values, gameId, option.key, option.defaultChoice));
  return key != platform::Key::Unknown ? key : platform::KeyFromId(option.defaultChoice);
}

void SettingsScreen::DrawGames(Frame& f, GameOptionValues& values, OnlineSettings& online) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;

  if (games_.empty()) {
    detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(0), "No games are available.");
    return;
  }
  const GameEntry& game = DrawGameTabs(f);
  if (game.kind == EntryKind::Online) {
    scrolledTab_.clear();
    DrawOnline(f, online);
    return;
  }

  // The installed version, the game's own options (from its module) and Uninstall.
  const bool installed = game.state == InstallState::Installed;
  std::vector<Line> lines;
  lines.push_back({kRowStep, ui::kNoWidget, [&](const Rect& row, float) {
    std::string version = "Not installed";
    switch (game.state) {
      case InstallState::Installed: version = game.versionLabel.empty() ? std::string("Installed") : game.versionLabel; break;
      case InstallState::Copying:
      case InstallState::Unpacking: version = "Installing"; break;
      case InstallState::Removing: version = "Uninstalling"; break;
      case InstallState::NotInstalled: break;
    }
    ui::InfoRow(ui, c, theme_, row, "Installed version", version);
  }});
  const size_t before = lines.size();
  AddOptions(f, lines, game, values, false);
  const bool headings = std::any_of(lines.begin() + static_cast<std::ptrdiff_t>(before), lines.end(), [](const Line& l) { return l.heading; });
  if (installed) {
    if (headings) AddHeading(f, lines, "Installed game");
    lines.push_back({kRowStep, UninstallId(), [&](const Rect& row, float) {
      if (ui::ButtonRow(ui, c, theme_, UninstallId(), row, std::format("Uninstall {}", game.name), "Uninstall")) uninstallRequest_ = game.id;
    }});
  }
  lines.push_back({44.0f, ui::kNoWidget, [&](const Rect&, float y) {
    detail::DrawNote(f, theme_, f.contentLeft, y + 22,
                     OptionsOf(game.id) ? "Some of these take effect when the next race loads, or the next time the game starts."
                                        : "Settings for this game will appear here once its module offers them.");
  }});
  DrawLines(f, lines);
}

void SettingsScreen::AddHeading(Frame& f, std::vector<Line>& lines, std::string_view text) {
  lines.push_back({kPageHeadingHeight, ui::kNoWidget,
                   [this, &f, text = std::string(text)](const Rect&, float y) { detail::DrawHeading(f, theme_, f.contentLeft, y, f.contentWidth, text); }, true});
}

void SettingsScreen::AddOptions(Frame& f, std::vector<Line>& lines, const GameEntry& game, GameOptionValues& values, bool controls) {
  const GameOptionList* options = OptionsOf(game.id);
  if (!options) return;
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const auto addReset = [&] {
    lines.push_back({kRowStep, ResetKeysId(), [&, options](const Rect& row, float) {
      if (!ui::ButtonRow(ui, c, theme_, ResetKeysId(), row, "Reset keys", "Reset")) return;
      for (const GameOption& o : options->options) {
        if (o.isKey) values.erase(std::format("{}.{}", game.id, o.key));
      }
    }});
  };
  std::string_view category;
  bool keysBefore = false;
  for (const GameOption& o : options->options) {
    if (o.controls != controls) continue;
    if (keysBefore && !o.isKey) addReset();
    keysBefore = o.isKey;
    if (o.category != category) AddHeading(f, lines, o.category);
    category = o.category;
    const ui::WidgetId id = GameOptionId(game.id, o.key);
    // Saved now, installed or not, and read by the game when it runs.
    lines.push_back({kRowStep, id, [&, options, id](const Rect& row, float) {
      if (o.isKey) {
        const platform::Key before = GameOptionKey(values, game.id, o);
        platform::Key key = before;
        if (!ui::KeyBindRow(ui, c, theme_, id, row, o.label, key, capturing_, true)) return;
        // A key can only do one thing: what had it gets the old key.
        for (const GameOption& other : options->options) {
          if (other.isKey && other.key != o.key && GameOptionKey(values, game.id, other) == key) SetGameOptionText(values, game.id, other.key, platform::KeyId(before));
        }
        SetGameOptionText(values, game.id, o.key, platform::KeyId(key));
        return;
      }
      if (o.choices.empty()) {
        bool on = GameOptionValue(values, game.id, o.key, o.defaultValue);
        if (ui::ToggleRow(ui, c, theme_, id, row, o.label, on)) SetGameOptionValue(values, game.id, o.key, on);
        return;
      }
      // A stored choice the game no longer offers shows (and plays) as the default.
      const std::string current = GameOptionText(values, game.id, o.key, o.defaultChoice);
      std::vector<std::string> labels;
      int index = -1, fallback = 0;
      for (size_t i = 0; i < o.choices.size(); ++i) {
        labels.push_back(o.choices[i].label);
        if (o.choices[i].id == current) index = static_cast<int>(i);
        if (o.choices[i].id == o.defaultChoice) fallback = static_cast<int>(i);
      }
      if (index < 0) index = fallback;
      if (ui::OptionRow(ui, c, theme_, id, row, o.label, index, labels)) {
        SetGameOptionText(values, game.id, o.key, o.choices[static_cast<size_t>(index)].id);
      }
    }});
  }
  if (keysBefore) addReset();
}

void SettingsScreen::DrawLines(Frame& f, const std::vector<Line>& lines) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  if (const std::string tab = std::format("{}:{}", static_cast<int>(page_), ShownTab()); tab != scrolledTab_) {
    scrolledTab_ = tab;
    gamesScroll_ = 0;
  }
  std::vector<float> at;  // virtual units from the top of the list
  float end = 0.0f;
  size_t lastRow = 0;
  for (size_t i = 0; i < lines.size(); ++i) {
    at.push_back(end);
    end += lines[i].height;
    if (lines[i].id != ui::kNoWidget) lastRow = i;
  }

  const float top = kFirstRowY + kRowStep;
  const float viewH = f.H - top - 24.0f;
  const int maxScroll = std::max(0, static_cast<int>(std::ceil(end - viewH)));
  const Rect view = f.R(f.contentLeft - 8, top, f.contentWidth + 40, viewH);
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && view.Contains(in.mousePos)) {
    gamesScroll_ -= static_cast<int>(std::lround(in.wheel * kRowStep));
  }
  // A controller or the keyboard scrolls by moving the focus: its row is kept in view, with the
  // heading above it, or the top of the list for the first one.
  if (const ui::WidgetId focus = ui.FocusedId(); focus != gamesFocus_) {
    gamesFocus_ = focus;
    bool first = true;
    for (size_t i = 0; ui.UsingNav() && i < lines.size(); ++i) {
      if (lines[i].id == ui::kNoWidget) continue;
      if (lines[i].id == focus) {
        const float from = first ? 0.0f : lines[i - 1].heading ? at[i - 1] : at[i];
        const float to = i == lastRow ? end : at[i] + kRowStep;
        gamesScroll_ = std::clamp(gamesScroll_, static_cast<int>(std::ceil(to - viewH)), std::max(static_cast<int>(from), static_cast<int>(std::ceil(to - viewH))));
      }
      first = false;
    }
  }
  gamesScroll_ = std::clamp(gamesScroll_, 0, maxScroll);
  ui::ScrollBar(ui, c, theme_, ui::HashId("games_scroll"), f.R(f.contentLeft + f.contentWidth + 18, top, 8, viewH - 8), gamesScroll_,
                static_cast<int>(viewH), static_cast<int>(viewH) + maxScroll);

  ui::WidgetId first = ui::kNoWidget, last = ui::kNoWidget;
  c.PushClip(view);
  ui.SetPointerArea(view);
  for (size_t i = 0; i < lines.size(); ++i) {
    const float y = top + at[i] - static_cast<float>(gamesScroll_);
    const ui::WidgetId id = lines[i].id;
    if (first == ui::kNoWidget) first = id;
    if (id != ui::kNoWidget) {
      // From row to row: a tab can be as near as a row that is scrolled out of view.
      if (last != ui::kNoWidget) {
        ui.LinkNav(last, ui::NavDirection::Down, id);
        ui.LinkNav(id, ui::NavDirection::Up, last);
      }
      last = id;
    }
    lines[i].draw(f.R(f.contentLeft, y, f.contentWidth, kPageRowHeight), y);
  }
  ui.ClearPointerArea();
  c.PopClip();

  // Straight down from any tab, and back up to the selected game's tab rather than whichever tab happens to be nearest.
  // With nothing below the tabs, Down stays put instead of sliding diagonally into the side bar.
  for (const GameEntry& g : games_) ui.LinkNav(GameTabId(g.id), ui::NavDirection::Down, first != ui::kNoWidget ? first : GameTabId(g.id));
  if (first != ui::kNoWidget) ui.LinkNav(first, ui::NavDirection::Up, GameTabId(ShownTab()));
}

void SettingsScreen::DrawMods(Frame& f) {
  ui::Context& ui = f.ui;
  if (games_.empty()) {
    detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(0), "No games are available.");
    return;
  }
  const GameEntry& game = DrawGameTabs(f);
  ui::InfoRow(ui, f.canvas, theme_, f.Row(1), "Installed mods", "None");
  // Nothing focusable below the tabs yet: Down stays put.
  for (const GameEntry& g : games_) ui.LinkNav(GameTabId(g.id), ui::NavDirection::Down, GameTabId(g.id));
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(2), std::format("Mods for {} will be listed here, to turn on and off per game.", game.name));
  detail::DrawNote(f, theme_, f.contentLeft, f.BelowRow(2) + 36, "Mod support is not built yet.");
}

}  // namespace ssx::launcher
