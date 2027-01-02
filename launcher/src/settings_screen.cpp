#include "ssx/launcher/settings_screen.h"

#include "screen_common.h"
#include "ssx/launcher/style.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <charconv>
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

constexpr float kTabGap = 8.0f, kLeastTab = 190.0f;  // of the strip of games: when they no longer fit, it scrolls
constexpr float kTabFade = 90.0f, kTabPeek = 80.0f;  // towards its ends, and how much of the next one is always seen there
constexpr float kApartGap = 24.0f;
constexpr const char* kLookCategory = "Look and sound";

constexpr float kAboutHeight = 140.0f;  // under the rows, for what the chosen one is about
constexpr double kListenSeconds = 6.0;  // for a controller's button: with nothing else at hand, waiting is how to call it off

constexpr const char* kPageNames[] = {"Games", "Display", "Graphics", "Audio", "Controls", "Mods", "Launcher"};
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

std::string PercentText(int v) { return std::format("{}%", v); }

const char* OnOff(bool on) { return on ? "On" : "Off"; }

// Where it is kept which of a game's layouts the Custom one is built on.
std::string LayoutBaseKey(const GameOption& layout) { return layout.key + "_base"; }

// What a control does under one of the game's layouts.
const std::string& LabelUnder(const GameOption& control, std::string_view layout) {
  for (const GameOptionChoice& c : control.labels) {
    if (c.id == layout) return c.label;
  }
  return control.label;
}

constexpr const char* kOnlineLayoutKey = "online_controls";
constexpr const char* kMatchGame = "match";

// Whether SSX Online's controls are as the game has them.
bool MatchesGame(const GameOptionValues& values, const GameOptionList& list);

// Whether a player has buttons of their own, chosen or not, and the end of them. In SSX Online keys belong to a Custom layout too.
bool HasOwnButtons(const GameOptionValues& values, const GameOptionList& list, int player) {
  if (list.game && (values.contains(std::format("{}.{}_base", list.gameId, kOnlineLayoutKey)) ||
                    std::any_of(list.options.begin(), list.options.end(), [&](const GameOption& o) { return o.isKey && values.contains(std::format("{}.{}", list.gameId, o.key)); }))) {
    return true;
  }
  return std::any_of(list.options.begin(), list.options.end(), [&](const GameOption& o) {
    return o.isKey && values.contains(std::format("{}.{}", list.gameId, PadOptionKey(o, player)));
  });
}

void ForgetButtons(GameOptionValues& values, const GameOptionList& list, int player) {
  for (const GameOption& o : list.options) {
    if (o.isKey) values.erase(std::format("{}.{}", list.gameId, PadOptionKey(o, player)));
  }
}

void ForgetKeys(GameOptionValues& values, const GameOptionList& list) {
  for (const GameOption& o : list.options) {
    if (o.isKey) values.erase(std::format("{}.{}", list.gameId, o.key));
  }
}

bool MatchesGame(const GameOptionValues& values, const GameOptionList& list) {
  if (!list.game) return false;
  const std::string chosen = GameOptionText(values, list.gameId, kOnlineLayoutKey, "");
  // Who moved something before there was a choice keeps it.
  return chosen.empty() ? !HasOwnButtons(values, list, 1) : chosen != kCustomLayout;
}

void ForgetOnlineControls(GameOptionValues& values, const GameOptionList& list) {
  ForgetButtons(values, list, 1);
  ForgetKeys(values, list);
  for (const char* end : {"", "_base"}) values.erase(std::format("{}.{}{}", list.gameId, kOnlineLayoutKey, end));
}

// SSX Online's Custom controls, starting as the game's are now.
void CopyGameControls(GameOptionValues& values, const GameOptionList& list) {
  const GameOptionValues before = values;
  ForgetOnlineControls(values, list);
  SetGameOptionText(values, list.gameId, std::string(kOnlineLayoutKey) + "_base", GameLayout(before, *list.game, 1).own);
  SetGameOptionText(values, list.gameId, kOnlineLayoutKey, kCustomLayout);
  GameOptionValues match = before;
  SetGameOptionText(match, list.gameId, kOnlineLayoutKey, kMatchGame);
  for (const GameOption& o : list.options) {
    if (!o.isKey) continue;
    if (const platform::PadInput input = GamePadInput(match, list, o, 1); input != o.plays) SetGameOptionText(values, list.gameId, PadOptionKey(o, 1), platform::PadInputId(input));
    if (const char* key = platform::KeyId(GameOptionKey(match, list, o)); key != o.defaultChoice) SetGameOptionText(values, list.gameId, o.key, key);
  }
}

}  // namespace

struct SettingsScreen::Frame : detail::ScreenFrame {
  float contentLeft = 0.0f;
  float contentWidth = 0.0f;

  // Rect of the i-th row on a page, in pixels.
  Rect Row(int i) const {
    return R(contentLeft, kFirstRowY + static_cast<float>(i) * (kPageRowHeight + kPageRowGap), contentWidth, kPageRowHeight);
  }
};

// A page's rows. Each says what it is about, and what it is at first once it was changed. What is given by reference has
// to stay until the page is drawn.
struct SettingsScreen::PageRows {
  SettingsScreen& screen;
  Frame& f;
  std::string about;  // of the page, while none of its rows has the focus
  std::vector<Line> lines = {};
  int category = -1;  // the heading that rows go under, in `lines`

  // What is in a closed category is left out.
  void Push(Line line) {
    if (category >= 0 && !lines[static_cast<size_t>(category)].open) {
      lines[static_cast<size_t>(category)].changed |= line.changed;
      return;
    }
    lines.push_back(std::move(line));
  }
  using Row = std::function<void(const Rect& row)>;
  void Add(ui::WidgetId id, std::string what, bool changed, const std::string& first, Row draw) {
    if (changed && !first.empty()) what += std::format(" Default: {}.", first);
    Push({kRowStep, id, [draw = std::move(draw)](const Rect& row, float) { draw(row); }, false, std::move(what), changed});
  }
  void Heading(std::string_view text, std::string what = {}) {
    Line line{kPageHeadingHeight};
    line.heading = true;
    line.title = text;
    line.key = CategoryKey(screen.page_, screen.HasTabStrip() ? screen.ShownTab() : std::string(), text);
    line.id = ui::HashId("settings_category:" + line.key);
    line.about = what.empty() ? about : std::move(what);
    line.open = screen.IsOpen(line.key);
    category = static_cast<int>(lines.size());
    lines.push_back(std::move(line));
  }
  // What follows belongs to the whole page again.
  void Apart() {
    category = -1;
    lines.push_back({kApartGap, ui::kNoWidget, [](const Rect&, float) {}});
  }
  void Info(std::string label, std::string value) {
    Push({kRowStep, ui::kNoWidget, [this, label = std::move(label), value = std::move(value)](const Rect& row, float) {
      ui::InfoRow(f.ui, f.canvas, screen.theme_, row, label, value);
    }});
  }
  void Toggle(ui::WidgetId id, std::string label, bool on, bool first, std::string what, std::function<void(bool)> set) {
    Add(id, std::move(what), on != first, OnOff(first), [this, id, label = std::move(label), on, set = std::move(set)](const Rect& row) {
      bool now = on;
      if (ui::ToggleRow(f.ui, f.canvas, screen.theme_, id, row, label, now)) set(now);
    });
  }
  void Slider(ui::WidgetId id, std::string label, int& value, int first, int most, std::string what, int least = 0) {
    Add(id, std::move(what), value != first, PercentText(first), [this, id, label = std::move(label), &value, least, most](const Rect& row) {
      ui::SliderRow(f.ui, f.canvas, screen.theme_, id, row, label, value, least, most, 5, "%");
    });
  }
  // The same for a value that is kept elsewhere.
  void Slider(ui::WidgetId id, std::string label, int value, int first, int least, int most, std::string what, std::function<void(int)> set) {
    Add(id, std::move(what), value != first, PercentText(first), [this, id, label = std::move(label), value, least, most, set = std::move(set)](const Rect& row) {
      int now = value;
      if (ui::SliderRow(f.ui, f.canvas, screen.theme_, id, row, label, now, least, most, 5, "%")) set(now);
    });
  }
  // `first` is the choice it has at first; -1 where that depends on the machine.
  void Choice(ui::WidgetId id, std::string label, std::vector<std::string> choices, int index, int first, std::string what, std::function<void(int)> set) {
    const std::string firstName = first >= 0 && first < static_cast<int>(choices.size()) ? choices[static_cast<size_t>(first)] : std::string();
    Add(id, std::move(what), first >= 0 && index != first, firstName, [this, id, label = std::move(label), choices = std::move(choices), index, set = std::move(set)](const Rect& row) {
      int now = index;
      if (ui::OptionRow(f.ui, f.canvas, screen.theme_, id, row, label, now, choices)) set(now);
    });
  }
  // `hint` is what it says at its end.
  void Button(ui::WidgetId id, std::string label, std::string hint, std::string what, std::function<void()> press, bool changed = false) {
    Add(id, std::move(what), changed, {}, [this, id, label = std::move(label), hint = std::move(hint), press = std::move(press)](const Rect& row) {
      if (ui::ButtonRow(f.ui, f.canvas, screen.theme_, id, row, label, hint)) press();
    });
  }
  void Reset(std::string label, std::string what, std::function<void()> reset) {
    Add(ResetId(), std::move(what), false, {}, [this, label = std::move(label), reset = std::move(reset)](const Rect& row) {
      const bool pressed = ui::ButtonRow(f.ui, f.canvas, screen.theme_, ResetId(), row, label, screen.asked_ == ResetId() ? "Press again to reset" : "Reset");
      if (screen.Sure(f.ui, ResetId(), pressed)) reset();
    });
  }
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
    if (page_ == SettingsPage::Mods && e.kind == EntryKind::Game && e.state == InstallState::NotInstalled) continue;
    if (controls && e.kind == EntryKind::Game) {
      const GameOptionList* options = OptionsOf(e.id);
      if (options && std::any_of(options->options.begin(), options->options.end(), [](const GameOption& o) { return o.controls; })) games_.push_back(e);
    } else if (e.kind == EntryKind::Game || e.kind == EntryKind::Online) {
      games_.push_back(e);
    }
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
  modsTab_ = gameId;
  for (const GameEntry& g : entries_) {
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
    case SettingsPage::Games: return GameTabId(gameId_);  // the selected game's tab
    case SettingsPage::Display: return ui::HashId("disp_mode");
    case SettingsPage::Graphics: return ui::HashId("gfx_scale");
    case SettingsPage::Audio: return ui::HashId("aud_master");
    case SettingsPage::Controls: return GameTabId(controlsTab_);
    case SettingsPage::Mods: return games_.empty() ? WorkshopId() : GameTabId(modsTab_);
    case SettingsPage::Launcher: return CategoryId(page, {}, kLookCategory);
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
  closed_ = &settings.closedCategories;
  f.contentLeft = kBarWidth + kContentLeftGap;
  f.contentWidth = std::min(kContentMaxWidth, f.W - f.contentLeft - kContentRightMargin);

  // A window has everything to itself: the page is only drawn behind it. One that was open as the settings were left, or
  // whose page or tab was changed from outside, is gone.
  if (window_ != Window::None && page_ != SettingsPage::Controls) window_ = Window::None;
  const bool enabled = ui.InteractionEnabled();
  const bool window = window_ != Window::None;
  if (window) ui.SetInteractionEnabled(false);

  // Moving between the side bar and the page with a controller should be predictable,
  // not whatever happens to be level: entering a page lands on its first row, and
  // leaving it returns to the current page's tab (never switching pages by accident).
  const ui::WidgetId focus = ui.FocusedId();
  if (!window && ui.UsingNav() && focus != lastFocus_ && lastFocus_ != ui::kNoWidget && focus != ui::kNoWidget) {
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
  ui.LinkWrap(TabId(SettingsPage{}), ui::NavDirection::Up, ui::HashId("settings_back"));
  ui.LinkWrap(ui::HashId("settings_back"), ui::NavDirection::Down, TabId(SettingsPage{}));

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
    case SettingsPage::Games: DrawGames(f, settings); break;
    case SettingsPage::Display: DrawDisplay(f, settings); break;
    case SettingsPage::Graphics: DrawGraphics(f, settings.graphics); break;
    case SettingsPage::Audio: DrawAudio(f, settings.audio); break;
    case SettingsPage::Controls: DrawControls(f, settings); break;
    case SettingsPage::Mods: DrawMods(f); break;
    case SettingsPage::Launcher: DrawLauncher(f, settings); break;
    case SettingsPage::Count: break;
  }
  if (window) {
    ui.SetInteractionEnabled(enabled);
    DrawWindow(f, settings);
  }
  if (asked_ != ui.FocusedId()) asked_ = ui::kNoWidget;

  if (leave && capturing_ != ui::kNoWidget) {
    capturing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
  }
  lastFocus_ = leave ? ui::kNoWidget : ui.FocusedId();
  return leave;
}

bool SettingsScreen::Sure(ui::Context& ui, ui::WidgetId id, bool pressed) {
  if (!pressed) return false;
  const bool sure = asked_ == id;
  asked_ = sure ? ui::kNoWidget : id;
  ui.SetFocus(id);
  return sure;
}

void SettingsScreen::DrawGraphics(Frame& f, GraphicsSettings& g) {
  PageRows page{*this, f, "How games are drawn."};
  const GraphicsSettings first;

  std::vector<std::string> scales;
  for (const int n : kRenderScales) scales.push_back(n == 0 ? std::string("Match display") : n == 1 ? std::string("1x (original)") : std::format("{}x", n));
  page.Choice(ui::HashId("gfx_scale"), "Game resolution", std::move(scales), IndexOf(kRenderScales, g.renderScale), IndexOf(kRenderScales, first.renderScale),
              "How finely games are drawn. Match display is as fine as your screen shows; the others are so many times the game's own. Higher needs a faster graphics card. SSX Online isn't changed by it.",
              [&g](int i) { g.renderScale = kRenderScales[static_cast<size_t>(i)]; });

  std::vector<std::string> filters;
  for (const int n : kAnisotropies) filters.push_back(n == 1 ? std::string("Original") : std::format("{}x", n));
  page.Choice(ui::HashId("gfx_filter"), "Texture filtering", std::move(filters), IndexOf(kAnisotropies, g.anisotropy), IndexOf(kAnisotropies, first.anisotropy),
              "Keeps snow, ice and signs sharp further away, where you look along them. Original blurs them as the consoles did. Changes games and SSX Online at once.",
              [&g](int i) { g.anisotropy = kAnisotropies[static_cast<size_t>(i)]; });

  page.Slider(ui::HashId("gfx_brightness"), "Brightness", g.brightness, first.brightness, kMostBrightness,
              "Lighter or darker, for every game and SSX Online. It takes the place of the games' own brightness options. Over 100% lifts the dark parts and leaves snow as it is.", kLeastBrightness);
  page.Slider(ui::HashId("gfx_sharpness"), "Sharpening", g.sharpness, first.sharpness, 100,
              "Makes edges clearer in games and SSX Online, most of all with a low game resolution. 0% leaves the picture as it is.");

  // Graphics API (SDL_GPU driver). Takes effect at the next start.
  std::vector<std::string> ids = {""}, names;
  for (const std::string& d : env_.gpuDrivers) ids.push_back(d);
  for (const std::string& id : ids) names.push_back(GpuDriverLabel(id));
  const auto at = std::find(ids.begin(), ids.end(), g.gpuDriver);
  page.Choice(ui::HashId("gfx_api"), "Graphics API", std::move(names), at == ids.end() ? 0 : static_cast<int>(at - ids.begin()), 0,
              "What SSX Universe talks to the graphics card with. Try another one if the picture has faults. Takes effect the next time it starts.",
              [&g, ids](int i) { g.gpuDriver = ids[static_cast<size_t>(i)]; });
  page.Info("Renderer in use", env_.renderer);
  page.Reset("Reset graphics settings", "Puts everything on this page back to how it was at first.", [&g, first] {
    g.renderScale = first.renderScale;
    g.anisotropy = first.anisotropy;
    g.brightness = first.brightness;
    g.sharpness = first.sharpness;
    g.gpuDriver = first.gpuDriver;
  });
  DrawLines(f, page);
}

void SettingsScreen::DrawDisplay(Frame& f, Settings& settings) {
  DisplaySettings& d = settings.display;
  GraphicsSettings& g = settings.graphics;
  const DisplaySettings first;
  const GraphicsSettings firstG;
  PageRows page{*this, f, "The window and what is shown in it. Everything here takes effect at once, also while a game runs."};

  page.Choice(ui::HashId("disp_mode"), "Window mode", {"Windowed", "Borderless", "Fullscreen"}, static_cast<int>(d.mode), static_cast<int>(first.mode),
              "Borderless covers the screen and lets you switch to other programs quickly. F11 changes between a window and the full screen.",
              [&d](int i) { d.mode = static_cast<platform::WindowMode>(i); });

  if (d.mode == platform::WindowMode::Borderless) {
    // Borderless always covers the desktop, so there is nothing to choose.
    page.lines.push_back({kRowStep, ui::kNoWidget, [&](const Rect& row, float) {
      int zero = 0;
      ui::OptionRow(f.ui, f.canvas, theme_, ui::HashId("disp_res"), row, "Resolution", zero, {Resolution(env_.desktopWidth, env_.desktopHeight) + "  (desktop)"}, false);
    }});
  } else {
    std::vector<std::pair<int, int>> sizes = {{d.width, d.height}};  // a size of the player's own stays selectable
    for (const platform::DisplayMode& m : env_.displayModes) {
      if (m.width >= 640 && m.height >= 360) sizes.emplace_back(m.width, m.height);
    }
    std::sort(sizes.begin(), sizes.end());  // smallest on the left
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    std::vector<std::string> labels;
    for (const auto& [w, h] : sizes) labels.push_back(Resolution(w, h));
    const int index = static_cast<int>(std::find(sizes.begin(), sizes.end(), std::make_pair(d.width, d.height)) - sizes.begin());
    page.Choice(ui::HashId("disp_res"), "Resolution", std::move(labels), index, -1,
                d.mode == platform::WindowMode::Fullscreen ? "The resolution of the screen in full screen." : "The size of the window.", [&d, sizes](int i) {
      d.width = sizes[static_cast<size_t>(i)].first;
      d.height = sizes[static_cast<size_t>(i)].second;
    });
  }

  std::vector<std::string> aspects;
  int aspect = 0;
  for (size_t i = 0; i < kAspectRatios.size(); ++i) {
    aspects.push_back(kAspectRatios[i].label);
    if (d.aspectRatio == kAspectRatios[i].id) aspect = static_cast<int>(i);
  }
  page.Choice(ui::HashId("disp_aspect"), "Aspect ratio", std::move(aspects), aspect, 0,
              "The shape of the picture, with black bars beside it where the window has another. 4:3 is how these games looked on the TVs of their time.",
              [&d](int i) { d.aspectRatio = kAspectRatios[static_cast<size_t>(i)].id; });

  std::vector<std::string> limits;
  for (const int fps : kFrameLimits) {
    limits.push_back(fps == 0 ? std::string("Match display") : fps == kUnlimitedFrameRate ? std::string("Unlimited (Not recommended)") : std::format("{} FPS", fps));
  }
  page.Choice(ui::HashId("gfx_limit"), "Frame rate", std::move(limits), IndexOf(kFrameLimits, g.frameLimit), IndexOf(kFrameLimits, firstG.frameLimit),
              "How many pictures a second the launcher and its games show at most. Unlimited turns VSync off for games.",
              [&g](int i) { g.frameLimit = kFrameLimits[static_cast<size_t>(i)]; });
  page.Toggle(ui::HashId("gfx_vsync"), "VSync", g.vsync, firstG.vsync, "Shows each picture whole, in time with the screen. Off can feel quicker, but pictures may tear.", [&g](bool on) { g.vsync = on; });
  page.Toggle(ui::HashId("gfx_fps"), "Show FPS counter", g.showFps, firstG.showFps, "Frames a second, in the corner of the picture. F3 switches it as well; pressed again it shows where each frame's time goes.", [&g](bool on) { g.showFps = on; });
  page.Reset("Reset display settings", "Puts everything on this page back to how it was at first, the window's size and mode too.", [&d, &g, first, firstG] {
    d = first;
    g.vsync = firstG.vsync;
    g.frameLimit = firstG.frameLimit;
    g.showFps = firstG.showFps;
  });
  DrawLines(f, page);
}

void SettingsScreen::DrawAudio(Frame& f, AudioSettings& a) {
  PageRows page{*this, f, "How loud everything is, in the launcher and in games."};
  const AudioSettings first;
  page.Slider(ui::HashId("aud_master"), "Master volume", a.master, first.master, 100, "How loud everything is.");
  page.Slider(ui::HashId("aud_music"), "Music", a.music, first.music, 100, "The music in games and behind the launcher's screens.");
  page.Slider(ui::HashId("aud_effects"), "Sound effects", a.effects, first.effects, 100, "Everything in games but music and voices, and the launcher's menu sounds.");
  page.Slider(ui::HashId("aud_voice"), "Voice", a.voice, first.voice, 100, "Announcers, and what riders say.");
  page.Toggle(ui::HashId("aud_bg"), "Sound in the background", !a.muteInBackground, !first.muteInBackground, "Keeps the sound on while you are in another window.",
              [&a](bool on) { a.muteInBackground = !on; });
  page.Toggle(ui::HashId("aud_lobby"), "Online lobby sounds", !a.muteLobby, !first.muteLobby, "What is heard of the place where an SSX Online party waits.",
              [&a](bool on) { a.muteLobby = !on; });
  page.Reset("Reset audio settings", "Puts everything on this page back to how it was at first.", [&a, first] {
    const bool launcherMusic = a.muteLauncherMusic;  // on the Launcher page
    a = first;
    a.muteLauncherMusic = launcherMusic;
  });
  DrawLines(f, page);
}

// Every game's mods, to switch on and off. What else there is to do with them is in the Workshop.
void SettingsScreen::DrawMods(Frame& f) {
  PageRows page{*this, f, std::string("They count from the next start of their game, or the next race in SSX Online.") +
                              (offersWorkshop_ ? " Add mods and change their order in the Workshop." : " Adding mods and their order are in the Workshop, on the main screen.")};
  const bool restarts = !modRestart_.first.empty() && modsTab_ == modRestart_.first;  // what runs has others than are on now
  if (restarts) page.about = modRestart_.second;
  if (games_.empty()) {
    DrawAbout(f, "Mods for a game show up here once it is installed.");
  } else {
    const std::string game = DrawGameTabs(f).id;
    for (const WorkshopMod& m : mods_ ? *mods_ : std::vector<WorkshopMod>{}) {
      if (m.gameId != game) continue;
      const ui::WidgetId id = ModId(m.gameId, m.id);
      if (!m.fault.empty()) {
        page.Button(id, m.name, "Can't be used", m.fault, [] {});
        continue;
      }
      const std::string by = (m.author.empty() ? std::string() : "By " + m.author + ". ") + m.about;
      page.Add(id, by.empty() ? page.about : by, false, {}, [this, &f, id, game, mod = m.id, name = m.name, on = m.enabled](const Rect& row) {
        bool now = on;
        if (ui::ToggleRow(f.ui, f.canvas, theme_, id, row, name, now)) modSwitch_ = ModSwitch{game, mod, now};
      });
    }
    if (page.lines.empty()) page.Info("No mods yet", "");
    DrawLines(f, page);
  }
  if (!offersWorkshop_ && !restarts) return;
  const float kWidth = restarts ? 250.0f : 170.0f, kHeight = 52.0f;  // beside the page's title
  const char* const says = !restarts ? "Workshop" : asked_ == WorkshopId() ? "Press again" : "Restart to apply";
  const bool pressed = ui::Button(f.ui, f.canvas, theme_, WorkshopId(), f.R(f.contentLeft + f.contentWidth - kWidth, kPageTitleY - kHeight * 0.5f, kWidth, kHeight), says, restarts);
  if (!restarts) workshopRequest_ = workshopRequest_ || pressed;
  else if (Sure(f.ui, WorkshopId(), pressed)) modRestartAsked_ = true;
  f.ui.LinkNav(WorkshopId(), ui::NavDirection::Left, TabId(page_));
  f.ui.LinkNav(WorkshopId(), ui::NavDirection::Down, games_.empty() ? WorkshopId() : GameTabId(modsTab_));
  for (const GameEntry& g : games_) f.ui.LinkNav(GameTabId(g.id), ui::NavDirection::Up, WorkshopId());
}

// The launcher's own looks and sounds.
void SettingsScreen::DrawLauncher(Frame& f, Settings& settings) {
  PageRows page{*this, f, "How the launcher itself looks and sounds."};
  const Settings first;
  page.Heading(kLookCategory);

  // Its own look, that of the game launched last, one from an installed game, or one the player made. The choice is kept
  // while its game isn't installed.
  std::vector<std::string> names = {"SSX Universe", "Last game played"};
  const int firstListed = static_cast<int>(names.size());
  int style = settings.launcherStyle == kLastGameStyle ? 1 : 0;
  for (const StyleChoice& choice : styles_) {
    if (choice.id == settings.launcherStyle) style = static_cast<int>(names.size());
    names.push_back(choice.name);
  }
  std::string about = style == 1 ? "Follows the game you started last, and on the main screen the one you are on."
                                 : "The launcher's look. Games bring their own, made from your copy.";
  if (!ownStylesDir_.empty()) about += std::format(" Your own styles go in {}", ownStylesDir_);
  page.Choice(ui::HashId("launcher_style"), "Launcher style", std::move(names), style, 1, std::move(about), [&settings, this, firstListed](int i) {
    settings.launcherStyle = i == 0 ? kDefaultStyle : i == 1 ? kLastGameStyle : styles_[static_cast<size_t>(i - firstListed)].id;
  });

  page.Toggle(ui::HashId("launcher_match"), "Match online game", settings.matchOnlineGame, first.matchOnlineGame,
              "SSX Online's menus take the look and music of the game you pick there. The rest keeps the style above.", [&settings](bool on) { settings.matchOnlineGame = on; });

  std::vector<std::string> scales;
  for (const int percent : kUiScales) scales.push_back(PercentText(percent));
  page.Choice(ui::HashId("launcher_scale"), "UI scale", std::move(scales), IndexOf(kUiScales, settings.graphics.uiScale), IndexOf(kUiScales, first.graphics.uiScale),
              "How large the launcher's menus are, those over a game too.", [&settings](int i) { settings.graphics.uiScale = kUiScales[static_cast<size_t>(i)]; });
  page.Toggle(ui::HashId("launcher_music"), "Launcher music", !settings.audio.muteLauncherMusic, !first.audio.muteLauncherMusic,
              "Music behind the launcher's own screens, for styles that have some. Games keep theirs.", [&settings](bool on) { settings.audio.muteLauncherMusic = !on; });
  page.Toggle(ui::HashId("launcher_version"), "Show version", settings.showVersion, first.showVersion,
              "The version of SSX Universe, in the bottom right corner. Useful when you report a fault.", [&settings](bool on) { settings.showVersion = on; });
  if (env_.discord) {
    page.Heading("Discord");
    page.Toggle(ui::HashId("launcher_discord"), "Discord activity", settings.discordActivity, first.discordActivity,
                "While Discord runs, your profile there shows the game you play, and the map and event in SSX Online.", [&settings](bool on) { settings.discordActivity = on; });
    if (settings.discordActivity) {
      page.Choice(ui::HashId("launcher_discord_join"), "Join through Discord", {"Off", "Ask first", "Friends"}, settings.discordJoin, first.discordJoin,
                  "For parties you create in Online Play. Ask first: you let each player in. Friends: yours on Discord can join at once.", [&settings](int choice) { settings.discordJoin = choice; });
    }
  }
  page.Heading("Pictures and logs");
  if (!env_.picturesFolder.empty()) {
    page.Button(ui::HashId("launcher_pictures"), "Pictures", "Open folder", std::format("F12 saves what is on the screen, here, in a game or in SSX Online. They go in {}", env_.picturesFolder),
                [this] { picturesRequest_ = true; });
  }
  page.Toggle(ui::HashId("launcher_log"), "Debug log", settings.debugLog, first.debugLog,
              "Writes what happens to a file, a new one each time. Send it along when you report a fault. A crash saves one even with this off. The key left of 1 shows the same on the screen.", [&settings](bool on) { settings.debugLog = on; });
  if (!env_.logsFolder.empty()) {
    page.Button(ui::HashId("launcher_logs"), "Log files", "Open folder", std::format("They go in {}", env_.logsFolder), [this] { logsRequest_ = true; });
  }
  page.Apart();
  page.Reset("Reset launcher settings", "Puts everything on this page back to how it was at first.", [&settings, first] {
    settings.launcherStyle = first.launcherStyle;
    settings.matchOnlineGame = first.matchOnlineGame;
    settings.graphics.uiScale = first.graphics.uiScale;
    settings.audio.muteLauncherMusic = first.audio.muteLauncherMusic;
    settings.showVersion = first.showVersion;
    settings.debugLog = first.debugLog;
    settings.discordActivity = first.discordActivity;
    settings.discordJoin = first.discordJoin;
  });
  DrawLines(f, page);
}

void SettingsScreen::DrawControls(Frame& f, Settings& settings) {
  // The launcher's own, and a tab for each game that has controls to set.
  const GameEntry tab = DrawGameTabs(f);
  if (tab.kind == EntryKind::Online) {
    PageRows page{*this, f, "Controls in SSX Online's races, for each game you play there. They are the game's own unless you make them Custom."};
    page.Heading("Controller");
    page.Toggle(OnlineRowId(OnlineRow::Vibration), "Vibration", settings.online.vibration, OnlineSettings{}.vibration,
                "Shakes the controller for landings, hits and falls.", [&settings](bool on) { settings.online.vibration = on; });
    GameOptionValues& values = settings.gameOptions;
    for (const GameOptionList& list : onlineControls_) {
      const auto named = std::find_if(entries_.begin(), entries_.end(), [&](const GameEntry& e) { return e.id == list.gameId; });
      if (!list.options.empty() && named != entries_.end()) AddOnlineControls(page, list, named->name, values);
    }
    page.Apart();
    page.Reset("Reset SSX Online's controls", "Puts everything on this tab back to how it was at first, the buttons and keys too.", [this, &settings, &values] {
      settings.online.vibration = OnlineSettings{}.vibration;
      for (const GameOptionList& list : onlineControls_) {
        ForgetOnlineControls(values, list);
      }
    });
    DrawLines(f, page);
    return;
  }
  if (tab.id != kLauncherTab) {
    PageRows page{*this, f, std::format("Controls in {}.", tab.name)};
    AddOptions(page, tab, settings.gameOptions, true);
    page.Apart();
    page.Reset(std::format("Reset {}'s controls", tab.name), "Puts all its controls back to how they were at first, the buttons and keys too.", [this, id = tab.id, &settings] {
      const GameOptionList* options = OptionsOf(id);
      for (const GameOption& o : options ? options->options : std::vector<GameOption>{}) {
        if (!o.controls) continue;
        settings.gameOptions.erase(std::format("{}.{}", id, o.key));
        for (const int player : {1, 2}) {
          if (o.isKey) settings.gameOptions.erase(std::format("{}.{}", id, PadOptionKey(o, player)));
        }
        if (o.layoutOf) settings.gameOptions.erase(std::format("{}.{}", id, LayoutBaseKey(o)));
      }
    });
    DrawLines(f, page);
    return;
  }

  ControlSettings& ctl = settings.controls;
  const ControlSettings first;
  PageRows page{*this, f, "The launcher's menus, and what holds for every game. Each game's own controls are on its tab."};
  page.Heading("Controller");
  std::vector<std::string> prompts;
  for (const ButtonPromptPreset& p : kButtonPrompts) prompts.push_back(p.label);
  page.Choice(ui::HashId("ctl_prompts"), "Button prompts", std::move(prompts), ButtonPromptIndex(ctl.buttonPrompts), ButtonPromptIndex(first.buttonPrompts),
              "Whose buttons the launcher and the games show. Original is each game's own pictures.", [&ctl](int i) { ctl.buttonPrompts = kButtonPrompts[static_cast<size_t>(i)].id; });
  std::vector<std::string> sensitivities;
  for (const int percent : kStickSensitivities) sensitivities.push_back(PercentText(percent));
  const auto sensitivityAt = [](int percent) { return static_cast<int>(std::find(kStickSensitivities.begin(), kStickSensitivities.end(), percent) - kStickSensitivities.begin()); };
  page.Choice(ui::HashId("ctl_sensitivity"), "Stick sensitivity", std::move(sensitivities), sensitivityAt(ctl.stickSensitivity), sensitivityAt(first.stickSensitivity),
              "In every game and SSX Online: more turns and spins harder, but a stick is all the way sooner. PCSX2 has 133%.",
              [&ctl](int i) { ctl.stickSensitivity = kStickSensitivities[static_cast<size_t>(i)]; });
  page.Toggle(ui::HashId("ctl_bg"), "Controller works in the background", ctl.inBackground, first.inBackground,
              "In games: the controller keeps playing while you are in another window. The launcher's menus don't listen then.", [&ctl](bool on) { ctl.inBackground = on; });
  page.Toggle(ui::HashId("ctl_swap"), "Swap confirm and back buttons", ctl.swapConfirmBack, first.swapConfirmBack,
              "In the launcher's menus: the right button confirms and the bottom one goes back, as on Nintendo's controllers.", [&ctl](bool on) { ctl.swapConfirmBack = on; });
  page.Slider(ui::HashId("ctl_deadzone"), "Stick deadzone", ctl.stickDeadzone, first.stickDeadzone, 50,
              "In the launcher's menus: how far a stick has to move before it counts. Raise it if the menus move by themselves.");
  if (env_.touchScreen) {
    page.Heading("Touch screen");
    page.Toggle(ui::HashId("ctl_touch"), "Touch screen controls in games", ctl.touchControls, first.touchControls,
                "Shows a controller on the touch screen while no real one is connected.", [&ctl](bool on) { ctl.touchControls = on; });
  }
  page.Heading("Keyboard");
  page.Button(KeyWindowId(), "Menu keys", "Open\xE2\x80\xA6", "The keys that move through the launcher's menus.",
              [this, &f] { OpenWindow(f.ui, Window::MenuKeys, KeyWindowId(), ui::HashId("ctl_key", 0)); }, ctl.menuKeys != first.menuKeys);
  page.Apart();
  page.Reset("Reset launcher controls", "Puts everything on this tab back to how it was at first, the keys too.", [&ctl, first] { ctl = first; });
  DrawLines(f, page);
}

void SettingsScreen::OpenWindow(ui::Context& ui, Window window, ui::WidgetId from, ui::WidgetId first) {
  window_ = window;
  windowFrom_ = from;
  windowOnline_.clear();
  ui.SetFocus(first);
}

const GameOptionList* SettingsScreen::WindowList() const {
  if (windowOnline_.empty()) return OptionsOf(controlsTab_);
  const auto list = std::find_if(onlineControls_.begin(), onlineControls_.end(), [&](const GameOptionList& l) { return l.gameId == windowOnline_; });
  return list != onlineControls_.end() ? &*list : nullptr;
}

void SettingsScreen::BindPad(Frame& f, const Rect& row, GameOptionValues& values, const GameOptionList& list, const GameOption& option) {
  const int player = windowPlayer_;
  const ui::WidgetId id = GameOptionId(list.gameId, PadOptionKey(option, player)), listening = capturing_;
  const platform::PadInput before = GamePadInput(values, list, option, player);
  const ControlLayout layout = GameLayout(values, list, player);
  platform::PadInput now = before;
  const render::PromptButton button = render::PromptButtonOf(before);
  const bool wide = button >= render::PromptButton::LeftShoulder && button <= render::PromptButton::RightTrigger;
  const bool none = !padPictures_ || (padSet_ == render::ButtonSet::GameCube && button == render::PromptButton::Back);
  const bool changed = ui::PadBindRow(f.ui, f.canvas, theme_, id, row, LabelUnder(option, layout.own), now, capturing_, render::PadInputName(padSet_, before), wide ? 50.0f : 34.0f,
                                      none ? std::function<void(const Rect&)>() : [&](const Rect& at) { padPictures_->Draw(f.canvas, button, at); });
  if (capturing_ == id && listening != id) {
    captureStart_ = f.ui.Time();
    // Changing one of the game's own layouts makes it the Custom one. If there is one already, that is asked first.
    if (!layout.custom && HasOwnButtons(values, list, player) && !Sure(f.ui, id, true)) {
      capturing_ = ui::kNoWidget;
      f.ui.SetKeyCapture(false);
    }
  }
  if (!changed) return;
  if (!windowOnline_.empty() && now == platform::PadInput::Start) return;  // always the menu's there
  if (MatchesGame(values, list)) {
    CopyGameControls(values, list);
  } else if (!layout.custom) {
    ForgetButtons(values, list, player);
    for (const GameOption& o : list.options) {
      if (o.layoutOf != player) continue;
      SetGameOptionText(values, list.gameId, o.key, kCustomLayout);
      SetGameOptionText(values, list.gameId, LayoutBaseKey(o), layout.own);
    }
  }
  // A button can only do one thing: what had it gets the old one.
  for (const GameOption& other : list.options) {
    if (other.isKey && other.key != option.key && GamePadInput(values, list, other, player) == now) SetGameOptionText(values, list.gameId, PadOptionKey(other, player), platform::PadInputId(before));
  }
  SetGameOptionText(values, list.gameId, PadOptionKey(option, player), platform::PadInputId(now));
}

void SettingsScreen::BindKey(Frame& f, const Rect& row, GameOptionValues& values, const GameOptionList& list, const GameOption& option) {
  const ui::WidgetId id = GameOptionId(list.gameId, option.key), listening = capturing_;
  const platform::Key before = GameOptionKey(values, list, option);
  platform::Key key = before;
  const bool changed = ui::KeyBindRow(f.ui, f.canvas, theme_, id, row, LabelUnder(option, GameLayout(values, list, 1).own), key, capturing_, true);
  const bool match = MatchesGame(values, list);
  if (match && capturing_ == id && listening != id && HasOwnButtons(values, list, 1) && !Sure(f.ui, id, true)) {  // as in BindPad
    capturing_ = ui::kNoWidget;
    f.ui.SetKeyCapture(false);
  }
  if (!changed) return;
  if (match) CopyGameControls(values, list);
  // A key can only do one thing: what had it gets the old key.
  for (const GameOption& other : list.options) {
    if (other.isKey && other.key != option.key && GameOptionKey(values, list, other) == key) SetGameOptionText(values, list.gameId, other.key, platform::KeyId(before));
  }
  SetGameOptionText(values, list.gameId, option.key, platform::KeyId(key));
}

void SettingsScreen::BindMenuKey(Frame& f, const Rect& row, ControlSettings& ctl, int action) {
  platform::Key& key = ctl.menuKeys[static_cast<size_t>(action)];
  const platform::Key before = key;
  if (!ui::KeyBindRow(f.ui, f.canvas, theme_, ui::HashId("ctl_key", action), row, MenuActionLabel(static_cast<MenuAction>(action)), key, capturing_)) return;
  // A key can only do one thing: the action that had it gets the old key.
  for (int j = 0; j < kMenuActionCount; ++j) {
    if (j != action && ctl.menuKeys[static_cast<size_t>(j)] == key) ctl.menuKeys[static_cast<size_t>(j)] = before;
  }
}

void SettingsScreen::DrawWindow(Frame& f, Settings& settings) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  GameOptionValues& values = settings.gameOptions;
  const float s = f.s;

  // What is in it: the rows, whether each was changed, and what puts them back.
  struct Item {
    ui::WidgetId id;
    bool changed;
    std::function<void(const Rect&)> draw;
  };
  std::vector<Item> items;
  std::string title, about;
  std::function<void()> reset;
  if (window_ == Window::MenuKeys) {
    title = "Menu keys";
    about = "Choose one, then press the key for it. Esc keeps the one it has.";
    const ControlSettings first;
    for (int i = 0; i < kMenuActionCount; ++i) {
      items.push_back({ui::HashId("ctl_key", i), settings.controls.menuKeys[static_cast<size_t>(i)] != first.menuKeys[static_cast<size_t>(i)],
                       [&, i](const Rect& row) { BindMenuKey(f, row, settings.controls, i); }});
    }
    reset = [&settings] { settings.controls.menuKeys = ControlSettings::DefaultMenuKeys(); };
  } else if (const GameOptionList* list = WindowList()) {
    const bool pad = window_ == Window::Pad;
    const auto game = std::find_if(entries_.begin(), entries_.end(), [&](const GameEntry& g) { return g.id == list->gameId; });
    const int player = windowPlayer_;
    const ControlLayout layout = GameLayout(values, *list, player);
    title = std::format("{}{}: {}", game == entries_.end() ? list->gameId : game->name, windowOnline_.empty() ? "" : " in SSX Online", pad ? "controller buttons" : "keyboard and mouse");
    about = pad ? "Choose one, then press the button for it, or push a stick or trigger. To keep the one it has, press Esc or wait."
                : "Choose one, then press the key or mouse button for it, or turn the wheel. Esc keeps the one it has.";
    const auto choice = std::find_if(list->options.begin(), list->options.end(), [&](const GameOption& o) { return o.layoutOf == player; });
    const bool match = MatchesGame(values, *list);
    if (list->game) {
      title += match ? ", as in the game" : ", Custom";
      if (match && asked_ != ui::kNoWidget && asked_ == ui.FocusedId()) about = "This replaces your Custom controls with ones that start from the game's. Press again to go on.";
      else if (match) about = std::format("These are the game's own. Change one here and SSX Online's become Custom; the game keeps its own. {}", pad ? "Esc or waiting calls it off." : "Esc calls it off.");
    } else if (pad && choice != list->options.end()) {
      std::string own;
      for (const GameOptionChoice& c : choice->choices) {
        if (c.id == layout.own) own = c.label;
      }
      title += std::format(", {}{}", layout.custom ? "Custom" : own, player == 2 ? " (player 2)" : "");
      const bool asking = asked_ != ui::kNoWidget && asked_ == ui.FocusedId() && asked_ != WindowResetId();
      if (asking) about = std::format("This replaces your Custom layout with one that starts from {}. Press again to go on.", own);
      else if (layout.custom) about += std::format(" The rest is as in {}.", own);
      else about = std::format("This is the game's {} layout. Change a button and it becomes your Custom one: choose it, then press the new button. Esc or waiting keeps it.", own);
    }
    for (const GameOption& o : list->options) {
      if (!o.isKey) continue;
      const ui::WidgetId id = GameOptionId(list->gameId, pad ? PadOptionKey(o, player) : o.key);
      const bool changed = !match && (pad ? GamePadInput(values, *list, o, player) != o.plays : GameOptionKey(values, *list, o) != platform::KeyFromId(o.defaultChoice));
      items.push_back({id, changed, [this, &f, &values, list, &o, pad](const Rect& row) { pad ? BindPad(f, row, values, *list, o) : BindKey(f, row, values, *list, o); }});
    }
    if (pad && layout.custom) reset = [&values, list, player] { ForgetButtons(values, *list, player); };
    if (!pad && !match) reset = [&values, list] { ForgetKeys(values, *list); };
  }

  // The focus stays in it, whatever was pressed just as it opened.
  const ui::WidgetId at = ui.FocusedId();
  const bool inside = at == WindowResetId() || at == WindowDoneId() || std::any_of(items.begin(), items.end(), [&](const Item& i) { return i.id == at; });
  if (!inside && !items.empty()) ui.SetFocus(items.front().id);

  // Everything has to fit, so rows get lower where the screen is (a large UI scale).
  const int half = static_cast<int>(items.size() + 1) / 2;
  const float wide = std::min(1500.0f, f.W - 60.0f), pad = 48.0f, buttonH = 64.0f, top = 142.0f, under = 24.0f;
  const float most = f.H - 24.0f - 70.0f;  // the hints go below
  const float step = std::clamp((most - top - under - buttonH - 32.0f) / static_cast<float>(std::max(half, 1)), 30.0f, 66.0f);
  const float high = top + step * static_cast<float>(half) + under + buttonH + 32.0f;
  const float x = (f.W - wide) * 0.5f, y = 24.0f + (most - high) * 0.5f;
  windowHints_ = Vec2(x + 8.0f, y + high + 36.0f);

  c.FillRect(Rect(0, 0, f.W * s, f.H * s), Color(0, 0, 0, 0.6f));
  c.FillRect(f.R(x, y, wide, high), theme_.panel, theme_.Round(18 * s));
  c.StrokeRect(f.R(x, y, wide, high), theme_.Ink(0.10f), 1.5f * s, theme_.Round(18 * s));
  float titlePx = 48 * s;
  if (const float w = c.MeasureText(theme_.fontBold, titlePx, title); w > (wide - 2 * pad) * s) titlePx *= (wide - 2 * pad) * s / w;
  c.DrawTextBaseline(theme_.fontBold, titlePx, Vec2((x + pad) * s, f.CapBaseline(theme_.fontBold, titlePx, (y + 54) * s)), theme_.textPrimary, title);
  float aboutPx = 26 * s;
  if (const float w = c.MeasureText(theme_.fontRegular, aboutPx, about); w > (wide - 2 * pad) * s) aboutPx *= (wide - 2 * pad) * s / w;
  c.DrawTextBaseline(theme_.fontRegular, aboutPx, Vec2((x + pad) * s, f.CapBaseline(theme_.fontRegular, aboutPx, (y + 106) * s)), theme_.textDim, about);

  // Waiting for a button ends by itself, as a controller has no other way to call it off.
  if (window_ == Window::Pad && capturing_ != ui::kNoWidget && ui.Time() - captureStart_ > kListenSeconds) {
    capturing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
  }
  const float gap = 28.0f, column = (wide - 2 * pad - gap) * 0.5f;
  for (int i = 0; i < static_cast<int>(items.size()); ++i) {
    const Item& item = items[static_cast<size_t>(i)];
    const bool second = i >= half;
    const Rect row = f.R(x + pad + (second ? column + gap : 0.0f), y + top + step * static_cast<float>(i % half), column, step - 6.0f);
    item.draw(row);
    if (item.changed) c.FillCircle(Vec2(row.x + 14 * s, row.Center().y), 4 * s, theme_.OnRow(theme_.accent, ui.FocusedId() == item.id ? 1.0f : 0.0f));
  }

  const float by = y + high - 32.0f - buttonH, bw = 340.0f;
  const bool asked = asked_ == WindowResetId();
  const bool resetPressed = reset && ui::Button(ui, c, theme_, WindowResetId(), f.R(x + pad, by, bw, buttonH), asked ? "Press again to reset" : "Reset", false);
  const bool done = ui::Button(ui, c, theme_, WindowDoneId(), f.R(x + wide - pad - bw, by, bw, buttonH), "Done", true);
  if (Sure(ui, WindowResetId(), resetPressed)) reset();
  if (!items.empty()) {
    // They are too far to the side of the columns' ends to be found by themselves.
    const ui::WidgetId left = items[static_cast<size_t>(half - 1)].id, right = items.back().id;
    ui.LinkNav(left, ui::NavDirection::Down, reset ? WindowResetId() : WindowDoneId());  // one of the game's own has nothing to reset
    ui.LinkNav(WindowResetId(), ui::NavDirection::Up, left);
    ui.LinkNav(right, ui::NavDirection::Down, WindowDoneId());
    ui.LinkNav(WindowDoneId(), ui::NavDirection::Up, right);
    ui.LinkNav(WindowResetId(), ui::NavDirection::Right, WindowDoneId());
    if (reset) ui.LinkNav(WindowDoneId(), ui::NavDirection::Left, WindowResetId());
  }
  if (items.empty() || done || (ui.Input().navCancel && ui.InteractionEnabled())) {
    window_ = Window::None;
    capturing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
    ui.SetFocus(windowFrom_);
  }
}

void SettingsScreen::GameTab(Frame& f, const GameEntry& game, const Rect& rect, float sel, float hot, bool outlined, float opacity) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  c.FillRect(rect, theme_.RowFill(theme_.Ink(0.04f + 0.08f * sel + 0.06f * hot), hot).MulAlpha(opacity), theme_.Round(10 * s));
  // Accent bar along the bottom of the selected tab.
  c.FillRect(Rect(rect.x + 14 * s, rect.y + rect.h - 6 * s, rect.w - 28 * s, 4 * s), theme_.accent.MulAlpha(sel * opacity), theme_.Round(2 * s));
  if (outlined) c.StrokeRect(rect, theme_.accent.MulAlpha(opacity), 2 * s, theme_.Round(10 * s));

  // Name centred, shrunk to fit narrow tabs; installed games read brighter.
  float px = 28 * s;
  const float maxW = rect.w - 20 * s;
  const float w = c.MeasureText(theme_.fontSemiBold, px, game.name);
  if (w > maxW && w > 0.0f) px *= maxW / w;
  const float width = c.MeasureText(theme_.fontSemiBold, px, game.name);
  const bool installed = game.state != InstallState::NotInstalled;
  const Color color = theme_.OnRow(Color::Lerp(theme_.textDim, theme_.textPrimary, std::max({sel, hot * 0.8f, installed ? 0.45f : 0.0f})), hot);
  c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(rect.Center().x - width * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, rect.Center().y - 1 * s)),
                     color.MulAlpha(opacity), game.name);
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
  const float count = static_cast<float>(games_.size());
  const float tabW = std::max((f.contentWidth - kTabGap * (count - 1)) / count, kLeastTab), step = tabW + kTabGap;
  // More of them than there is room for: the strip scrolls, with the shown one in view and a part of its neighbours, and fades
  // out where it goes on.
  const float most = std::max(step * count - kTabGap - f.contentWidth, 0.0f);
  const std::string shown = std::format("{}:{}", static_cast<int>(page_), games_[static_cast<size_t>(index)].id);
  if (shown != tabsShown_) {
    const bool otherPage = tabsShown_.empty() || tabsShown_[0] != shown[0];
    const float at = step * static_cast<float>(index), least = at + tabW + kTabPeek - f.contentWidth;
    tabsTarget_ = std::clamp(tabsTarget_, least, std::max(at - kTabPeek, least));
    if (otherPage) tabsScroll_ = std::clamp(tabsTarget_, 0.0f, most);
    tabsShown_ = shown;
  }
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && bar.Contains(in.mousePos)) tabsTarget_ -= in.wheel * step * 0.5f;
  tabsTarget_ = std::clamp(tabsTarget_, 0.0f, most);
  tabsScroll_ += (tabsTarget_ - tabsScroll_) * (1.0f - std::exp(-16.0f * ui.DeltaTime()));
  if (std::abs(tabsTarget_ - tabsScroll_) < 0.5f) tabsScroll_ = tabsTarget_;
  tabsScroll_ = std::clamp(tabsScroll_, 0.0f, most);
  const float fadeLeft = std::min(tabsScroll_ / 40.0f, 1.0f), fadeRight = std::min((most - tabsScroll_) / 40.0f, 1.0f);
  const auto draw = [&](size_t i, const Rect& rect, float sel, float hot, bool outlined) {
    const auto part = [&](float from, float to, float opacity) {  // of the strip, in virtual units from its left
      const float left = std::round(bar.x + from * f.s), right = std::round(bar.x + to * f.s);
      if (rect.Right() <= left || rect.x >= right) return;
      f.canvas.PushClip(Rect(left, bar.y - 4 * f.s, right - left, bar.h + 8 * f.s));
      GameTab(f, games_[i], rect, sel, hot, outlined, opacity);
      f.canvas.PopClip();
    };
    if (most <= 0.0f) return GameTab(f, games_[i], rect, sel, hot, outlined, 1.0f);
    constexpr int kSlices = 30;
    constexpr float kSlice = kTabFade / kSlices;
    for (int n = 0; n < kSlices; ++n) {
      const float from = static_cast<float>(n) * kSlice, in = (static_cast<float>(n) + 0.5f) / kSlices;
      part(from, from + kSlice, 1.0f - fadeLeft * (1.0f - in));
      part(f.contentWidth - from - kSlice, f.contentWidth - from, 1.0f - fadeRight * (1.0f - in));
    }
    part(kTabFade, f.contentWidth - kTabFade, 1.0f);
  };
  ui.SetPointerArea(bar);
  for (size_t i = 0; i < games_.size(); ++i) {
    const Rect rect(bar.x + (static_cast<float>(i) * step - tabsScroll_) * f.s, bar.y, tabW * f.s, bar.h);
    const ui::WidgetId id = GameTabId(games_[i].id);
    const ui::Interaction ia = ui.Interact(id, rect);
    draw(i, rect, ui.Animate(id ^ 0xA5A5A5A5u, static_cast<int>(i) == index ? 1.0f : 0.0f), ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f), ia.focused && ui.UsingNav());
    if (ia.clicked || (ia.focused && ui.UsingNav())) index = static_cast<int>(i);
    // From tab to tab: the row below can be nearer than the next one.
    ui.LinkNav(GameTabId(games_[i].id), ui::NavDirection::Right, GameTabId(games_[std::min(i + 1, games_.size() - 1)].id));
    if (i > 0) ui.LinkNav(GameTabId(games_[i].id), ui::NavDirection::Left, GameTabId(games_[i - 1].id));
  }
  ui.ClearPointerArea();
  ShownTab() = games_[static_cast<size_t>(index)].id;
  return games_[static_cast<size_t>(index)];
}

platform::Key GameOptionKey(const GameOptionValues& values, std::string_view gameId, const GameOption& option) {
  const platform::Key key = platform::KeyFromId(GameOptionText(values, gameId, option.key, option.defaultChoice));
  return key != platform::Key::Unknown ? key : platform::KeyFromId(option.defaultChoice);
}

void FollowGameControls(GameOptionList& online, const GameOptionList& game) {
  online.game = std::make_shared<GameOptionList>(game);
  const auto layout = std::find_if(game.options.begin(), game.options.end(), [](const GameOption& o) { return o.layoutOf == 1; });
  GameOption choice;
  choice.key = kOnlineLayoutKey, choice.label = "Control layout", choice.controls = true, choice.layoutOf = 1;
  if (layout != game.options.end()) choice.choices = layout->choices, choice.defaultChoice = layout->defaultChoice;
  online.options.insert(online.options.begin(), std::move(choice));
}

// The game's control that does what one of SSX Online's does.
static const GameOption* GamesOwn(const GameOptionList& list, platform::PadInput plays) {
  const auto o = std::find_if(list.game->options.begin(), list.game->options.end(), [&](const GameOption& g) { return g.isKey && g.plays == plays; });
  return o != list.game->options.end() ? &*o : nullptr;
}

platform::Key GameOptionKey(const GameOptionValues& values, const GameOptionList& list, const GameOption& option) {
  if (MatchesGame(values, list)) {
    if (const GameOption* own = GamesOwn(list, option.plays)) return GameOptionKey(values, list.gameId, *own);
  }
  return GameOptionKey(values, list.gameId, option);
}

std::string PadOptionKey(const GameOption& option, int player) {
  const std::string_view key = option.key;
  return (player == 2 ? "pad2_" : "pad_") + std::string(key.starts_with("key_") ? key.substr(4) : key);
}

ControlLayout GameLayout(const GameOptionValues& values, const GameOptionList& list, int player) {
  const bool match = MatchesGame(values, list);
  if (match) return {GameLayout(values, *list.game, player).own, false};
  const auto option = std::find_if(list.options.begin(), list.options.end(), [&](const GameOption& o) { return o.layoutOf == player; });
  if (option == list.options.end()) return {"", true};  // a game with one layout, which can be changed as it is
  const auto known = [&](const std::string& id) {
    return std::any_of(option->choices.begin(), option->choices.end(), [&](const GameOptionChoice& c) { return c.id == id; }) ? id : option->defaultChoice;
  };
  const std::string chosen = GameOptionText(values, list.gameId, option->key, option->defaultChoice);
  if (chosen != kCustomLayout && !list.game) return {known(chosen), false};
  return {known(GameOptionText(values, list.gameId, LayoutBaseKey(*option), option->defaultChoice)), true};
}

platform::PadInput GamePadInput(const GameOptionValues& values, const GameOptionList& list, const GameOption& option, int player) {
  if (MatchesGame(values, list)) {
    const GameOption* own = GamesOwn(list, option.plays);
    if (!own) return option.plays;
    const platform::PadInput input = GamePadInput(values, *list.game, *own, player);
    if (input != platform::PadInput::Start) return input;
    // Start is always the menu's in SSX Online, so this gets what the game has for its own.
    const GameOption* pause = GamesOwn(list, platform::PadInput::Start);
    return pause ? GamePadInput(values, *list.game, *pause, player) : option.plays;
  }
  if (!GameLayout(values, list, player).custom) return option.plays;
  const platform::PadInput input = platform::PadInputFromId(GameOptionText(values, list.gameId, PadOptionKey(option, player), ""));
  return input != platform::PadInput::Unknown ? input : option.plays;
}

void SettingsScreen::DrawGames(Frame& f, Settings& settings) {
  if (games_.empty()) {
    DrawAbout(f, "No games are available.");
    return;
  }
  const GameEntry game = DrawGameTabs(f);
  if (game.kind == EntryKind::Online) {  // its own, which have nothing to do with those of the games beside it
    OnlineSettings& online = settings.online;
    const OnlineSettings first;
    PageRows page{*this, f, "These change only SSX Online's races, and take effect at once."};
    page.Heading("Graphics");
    page.Choice(OnlineRowId(OnlineRow::RenderDistance), "Render distance", {"Original", "Far", "Very far", "Maximum"}, IndexOf(kRenderDistances, online.renderDistance), IndexOf(kRenderDistances, OnlineSettings{}.renderDistance),
                "How far away the course is drawn. Original is as far as its own game does; the others are 2, 4 and 8 times as far. Three or four players on one screen always have Original.",
                [&online](int i) { online.renderDistance = kRenderDistances[static_cast<size_t>(i)]; });
    page.Choice(OnlineRowId(OnlineRow::RiderDetail), "Rider detail", {"Original", "High"}, online.fullRiderDetail ? 1 : 0, first.fullRiderDetail ? 1 : 0,
                "High keeps riders at their best model however far away they are. Original swaps in simpler ones, as their game did, which three or four players on one screen always have.",
                [&online](int i) { online.fullRiderDetail = i == 1; });
    page.Heading("Events");
    page.Toggle(OnlineRowId(OnlineRow::Ghost), "Ghost", online.ghost, first.ghost,
                "Race against your best run of Single Event, there and in a party, where only you see it. In Single Event's lobby you can pick another one.", [&online](bool on) { online.ghost = on; });
    page.Choice(OnlineRowId(OnlineRow::SendRuns), "Send best runs", {"Off", "Ask", "On"}, online.sendRuns, first.sendRuns,
                "Your best runs go to the server's leaderboards while you are signed in; from a party with how the others rode, without names. Ask does so when you open Online Play signed in, or after your next best run.", [&online](int i) { online.sendRuns = i; });
    page.Toggle(OnlineRowId(OnlineRow::Chat), "Lobby chat", online.chat, first.chat,
                "Read what the others in a party's lobby write, and write to them. Swearing, links and phone numbers are starred out. Room settings in the lobby can mute somebody.",
                [&online](bool on) { online.chat = on; });
    page.Choice(OnlineRowId(OnlineRow::ShareOutfits), "Share modded outfits", {"Off", "Ask", "On"}, online.shareOutfits, first.shareOutfits,
                "Players of a party who both share see each other's modded outfits and boards: in Direct Connect, and in Online Play when signed in. Nobody checks the pictures first, but you can report one in Online Play under Room settings.",
                [&online](int i) { online.shareOutfits = i; });
    page.Choice(OnlineRowId(OnlineRow::Direct), "Rooms on players' PCs", {"Ask", "Join"}, online.joinDirect ? 1 : 0, first.joinDirect ? 1 : 0,
                "Rooms marked Direct in Online Play run on a player's own PC. Whoever runs one sees your internet address, and you theirs. Ask does so before you join one.", [&online](int i) { online.joinDirect = i == 1; });
    page.Toggle(OnlineRowId(OnlineRow::GoOn), "Go on if the host leaves", online.goOnWithoutHost, first.goOnWithoutHost,
                "In Direct Connect, another player's PC becomes the host. Only players who have this on go on, and their PCs are told each other's internet address for it.",
                [&online](bool on) { online.goOnWithoutHost = on; });
    page.Heading("HUD and camera");
    page.Choice(OnlineRowId(OnlineRow::Speed), "Speed units", {"mph", "km/h"}, online.metricSpeed ? 1 : 0, first.metricSpeed ? 1 : 0, "What the speed in the HUD is shown in.",
                [&online](int i) { online.metricSpeed = i == 1; });
    page.Slider(OnlineRowId(OnlineRow::FieldOfView), "Field of view", online.fieldOfView, first.fieldOfView, kMostFieldOfView,
                "How much of the course the camera sees, as a share of what the game you play as shows. Higher makes everything look smaller and faster.", kLeastFieldOfView);
    page.Toggle(OnlineRowId(OnlineRow::Names), "Names show through things", online.namesShowThrough, first.namesShowThrough,
                "Riders' names can be seen through whatever is in front of them.", [&online](bool on) { online.namesShowThrough = on; });
    page.Choice(OnlineRowId(OnlineRow::SideBySide), "Split screen for two", {"Top and bottom", "Side by side"}, online.sideBySide ? 1 : 0, first.sideBySide ? 1 : 0,
                "How two players share the screen. Three and four have a quarter each.", [&online](int i) { online.sideBySide = i == 1; });
    GameOptionValues& values = settings.gameOptions;
    for (const GameOptionList& list : onlineLooks_) {
      const auto named = std::find_if(entries_.begin(), entries_.end(), [&](const GameEntry& e) { return e.id == list.gameId; });
      if (list.options.empty() || named == entries_.end()) continue;
      page.Heading(std::format("When {} is played", named->name));
      for (const GameOption& o : list.options) AddGameOption(page, list.gameId, o, OnlineLookKey(o.key), values);
    }
    page.Apart();
    page.Reset("Reset SSX Online's settings", "Puts everything on this tab back to how it was at first. Your name, characters and outfits stay.", [this, &values, &online, first] {
      for (const GameOptionList& list : onlineLooks_) {
        for (const GameOption& o : list.options) values.erase(std::format("{}.{}", list.gameId, OnlineLookKey(o.key)));
      }
      online.renderDistance = first.renderDistance;
      online.fieldOfView = first.fieldOfView;
      online.fullRiderDetail = first.fullRiderDetail;
      online.namesShowThrough = first.namesShowThrough;
      online.metricSpeed = first.metricSpeed;
      online.sideBySide = first.sideBySide;
      online.ghost = first.ghost;
      online.shareOutfits = first.shareOutfits;
      online.sendRuns = first.sendRuns;
      online.chat = first.chat;
      online.joinDirect = first.joinDirect;
      online.goOnWithoutHost = first.goOnWithoutHost;
    });
    DrawLines(f, page);
    return;
  }

  // The installed version, the game's own options (from its module) and Uninstall.
  const GameOptionList* options = OptionsOf(game.id);
  PageRows page{*this, f, options ? std::format("{}'s own settings. They take effect at once unless they say otherwise.", game.name)
                              : std::string("Settings for this game will appear here once it can be played.")};
  const char* state = "Not installed";
  switch (game.state) {
    case InstallState::Installed: state = game.versionLabel.empty() ? "Installed" : game.versionLabel.c_str(); break;
    case InstallState::Queued: state = "Waiting to unpack"; break;
    case InstallState::Copying:
    case InstallState::Unpacking: state = "Installing"; break;
    case InstallState::Removing: state = "Uninstalling"; break;
    case InstallState::NotInstalled: break;
  }
  page.Info("Installed version", state);
  const size_t before = page.lines.size();
  AddOptions(page, game, settings.gameOptions, false);
  const bool any = page.lines.size() > before, installed = game.state == InstallState::Installed;
  if (any) {
    page.Heading("This game");
    page.Reset(std::format("Reset {}'s settings", game.name), "Puts everything on this tab back to how it was at first. Saves and controls stay.", [this, id = game.id, &settings] {
      const GameOptionList* list = OptionsOf(id);
      for (const GameOption& o : list ? list->options : std::vector<GameOption>{}) {
        if (!o.controls) settings.gameOptions.erase(std::format("{}.{}", id, o.key));
      }
    });
  }
  if (installed && game.keptImageBytes > 0) {
    page.Button(ClearImageId(), "Clear kept disc image", std::format("Free {:.1f} GB", static_cast<double>(game.keptImageBytes) / 1e9),
                "The game plays without it. A later version of SSX Universe that has to unpack the game again needs your disc or image then.",
                [this, id = game.id] { clearImageRequest_ = id; });
  }
  if (installed) {
    page.Button(UninstallId(), std::format("Uninstall {}", game.name), "Uninstall", "Deletes the game from the library, after asking. Your own disc or image is not touched, and saves stay.",
                [this, id = game.id] { uninstallRequest_ = id; });
  }
  DrawLines(f, page);
}

// How the controls are laid out: the game's ways and the player's own, and which of the game's that one starts from.
void SettingsScreen::AddLayout(PageRows& page, const GameOptionList& list, const GameOption& o, GameOptionValues& values) {
  const ControlLayout layout = GameLayout(values, list, o.layoutOf);
  std::vector<std::string> labels;
  int own = 0, first = 0;
  for (size_t i = 0; i < o.choices.size(); ++i) {
    labels.push_back(o.choices[i].label);
    if (o.choices[i].id == layout.own) own = static_cast<int>(i);
    if (o.choices[i].id == o.defaultChoice) first = static_cast<int>(i);
  }
  std::vector<std::string> all = labels;
  all.push_back("Custom");
  page.Choice(GameOptionId(list.gameId, o.key), o.label, std::move(all), layout.custom ? static_cast<int>(labels.size()) : own, first, o.about,
              [&values, game = list.gameId, key = o.key, choices = o.choices](int i) {
                SetGameOptionText(values, game, key, static_cast<size_t>(i) < choices.size() ? choices[static_cast<size_t>(i)].id : std::string(kCustomLayout));
              });
  if (!layout.custom) return;
  page.Choice(GameOptionId(list.gameId, LayoutBaseKey(o)), "Custom starts from", std::move(labels), own, first,
              "The game's layout that your Custom one is built on. It decides what the stick and the d-pad do. Your changed buttons stay.",
              [&values, game = list.gameId, key = LayoutBaseKey(o), choices = o.choices](int i) { SetGameOptionText(values, game, key, choices[static_cast<size_t>(i)].id); });
}

// The row that opens the window with a player's buttons.
void SettingsScreen::AddPadWindow(PageRows& page, const GameEntry& game, const GameOptionList& list, const GameOptionValues& values, int player) {
  const auto first = std::find_if(list.options.begin(), list.options.end(), [](const GameOption& o) { return o.isKey; });
  if (first == list.options.end()) return;
  const bool changed = std::any_of(first, list.options.end(), [&](const GameOption& o) { return o.isKey && GamePadInput(values, list, o, player) != o.plays; });
  page.Button(PadWindowId(player), "Controller buttons", "Open\xE2\x80\xA6",
              std::format("What each button, stick and trigger does in {}{}. Changing one makes the layout Custom.", game.name, player == 2 ? " for player 2" : ""),
              [this, &ui = page.f.ui, player, id = GameOptionId(list.gameId, PadOptionKey(*first, player))] {
                windowPlayer_ = player;
                OpenWindow(ui, Window::Pad, PadWindowId(player), id);
              }, changed);
}

// What one of SSX Online's games has to do: as in the game or the player's own, and the two windows.
void SettingsScreen::AddOnlineControls(PageRows& page, const GameOptionList& list, const std::string& name, GameOptionValues& values) {
  page.Heading(std::format("When {} is played", name));
  const bool match = MatchesGame(values, list);
  const auto layout = std::find_if(list.options.begin(), list.options.end(), [](const GameOption& o) { return o.layoutOf == 1; });
  if (list.game && layout != list.options.end()) {
    page.Choice(GameOptionId(list.gameId, layout->key), layout->label, {"Match game", "Custom"}, match ? 0 : 1, 0,
                std::format("Match game has {}'s own layout, buttons and keys, and changes with them. Custom is apart from them, and starts as they are.", name), [&values, &list](int i) {
                  if (i == 0) {
                    // Custom ones that are still as they started are nothing to keep.
                    GameOptionValues copy = values;
                    CopyGameControls(copy, list);
                    if (copy == values) ForgetOnlineControls(values, list);
                    else SetGameOptionText(values, list.gameId, kOnlineLayoutKey, kMatchGame);
                  } else if (HasOwnButtons(values, list, 1)) {
                    SetGameOptionText(values, list.gameId, kOnlineLayoutKey, kCustomLayout);
                  } else {
                    CopyGameControls(values, list);
                  }
                });
    if (!match && layout->choices.size() > 1) {
      const std::string own = GameLayout(values, list, 1).own;
      std::vector<std::string> labels;
      int at = 0, first = 0;
      for (size_t i = 0; i < layout->choices.size(); ++i) {
        labels.push_back(layout->choices[i].label);
        if (layout->choices[i].id == own) at = static_cast<int>(i);
        if (layout->choices[i].id == layout->defaultChoice) first = static_cast<int>(i);
      }
      page.Choice(GameOptionId(list.gameId, LayoutBaseKey(*layout)), "Custom starts from", std::move(labels), at, first,
                  "The game's layout that your Custom one is built on. It decides what the stick and the d-pad do. Your changed buttons stay.",
                  [&values, game = list.gameId, key = LayoutBaseKey(*layout), choices = layout->choices](int i) { SetGameOptionText(values, game, key, choices[static_cast<size_t>(i)].id); });
    }
  }
  const auto open = [&, this](Window window, ui::WidgetId from, const std::string& first) {
    return [this, &ui = page.f.ui, window, from, first = GameOptionId(list.gameId, first), id = list.gameId] {
      windowPlayer_ = 1;
      OpenWindow(ui, window, from, first);
      windowOnline_ = id;
    };
  };
  const auto key = std::find_if(list.options.begin(), list.options.end(), [](const GameOption& o) { return o.isKey; });
  if (key == list.options.end()) return;
  const GameOption& first = *key;
  const auto any = [&](auto&& changed) { return !match && std::any_of(key, list.options.end(), changed); };
  page.Button(OnlinePadWindowId(list.gameId), "Controller buttons", "Open\xE2\x80\xA6", std::format("What each button, stick and trigger does when you ride as {}. Start is always the menu.", name),
              open(Window::Pad, OnlinePadWindowId(list.gameId), PadOptionKey(first, 1)), any([&](const GameOption& o) { return GamePadInput(values, list, o, 1) != o.plays; }));
  page.Button(OnlineKeyWindowId(list.gameId), "Keys and mouse buttons", "Open\xE2\x80\xA6", std::format("What each key and mouse button does when you ride as {}. Escape is always the menu.", name),
              open(Window::Keys, OnlineKeyWindowId(list.gameId), first.key), any([&](const GameOption& o) { return GameOptionKey(values, list, o) != platform::KeyFromId(o.defaultChoice); }));
}

void SettingsScreen::AddOptions(PageRows& page, const GameEntry& game, GameOptionValues& values, bool controls) {
  const GameOptionList* options = OptionsOf(game.id);
  if (!options) return;
  Frame& f = page.f;
  const auto& all = options->options;
  std::string_view category;
  bool keys = false;
  // The buttons are the launcher's doing, so a game doesn't list them: they come after its choice of layout, or first.
  if (controls && std::none_of(all.begin(), all.end(), [](const GameOption& o) { return o.layoutOf == 1; }) &&
      std::any_of(all.begin(), all.end(), [](const GameOption& o) { return o.isKey; })) {
    category = "Controller";
    page.Heading(category);
    AddPadWindow(page, game, *options, values, 1);
  }
  for (const GameOption& o : all) {
    if (o.controls != controls || (o.isKey && keys)) continue;
    if (o.category != category) page.Heading(o.category);
    category = o.category;
    if (o.isKey) {  // all of them in a window
      keys = true;
      const bool changed = std::any_of(all.begin(), all.end(), [&](const GameOption& k) { return k.isKey && GameOptionKey(values, game.id, k) != platform::KeyFromId(k.defaultChoice); });
      page.Button(KeyWindowId(), "Keys and mouse buttons", "Open\xE2\x80\xA6", std::format("What each key and mouse button does in {}, for player 1. They follow player 1's layout.", game.name),
                  [this, &f, id = GameOptionId(game.id, o.key)] { OpenWindow(f.ui, Window::Keys, KeyWindowId(), id); }, changed);
      continue;
    }
    const ui::WidgetId id = GameOptionId(game.id, o.key);
    if (o.layoutOf) {
      AddLayout(page, *options, o, values);
      AddPadWindow(page, game, *options, values, o.layoutOf);
      continue;
    }
    AddGameOption(page, game.id, o, o.key, values);  // saved now, installed or not, and read by the game when it runs
  }
}

// One of a game's options, on or off, a slider or one of its choices, saved under `key`.
void SettingsScreen::AddGameOption(PageRows& page, const std::string& gameId, const GameOption& o, const std::string& key, GameOptionValues& values) {
  const ui::WidgetId id = GameOptionId(gameId, key);
  if (o.most > 0) {
    const auto number = [&o](const std::string& text) {
      int n = o.least;
      std::from_chars(text.data(), text.data() + text.size(), n);
      return std::clamp(n, o.least, o.most);
    };
    page.Slider(id, o.label, number(GameOptionText(values, gameId, key, o.defaultChoice)), number(o.defaultChoice), o.least, o.most, o.about,
                [&values, gameId, key](int n) { SetGameOptionText(values, gameId, key, std::to_string(n)); });
    return;
  }
  if (o.choices.empty()) {
    page.Toggle(id, o.label, GameOptionValue(values, gameId, key, o.defaultValue), o.defaultValue, o.about, [&values, gameId, key](bool on) { SetGameOptionValue(values, gameId, key, on); });
    return;
  }
  // A stored choice the game no longer offers shows (and plays) as the default.
  const std::string current = GameOptionText(values, gameId, key, o.defaultChoice);
  std::vector<std::string> labels;
  int index = -1, first = 0;
  for (size_t i = 0; i < o.choices.size(); ++i) {
    labels.push_back(o.choices[i].label);
    if (o.choices[i].id == current) index = static_cast<int>(i);
    if (o.choices[i].id == o.defaultChoice) first = static_cast<int>(i);
  }
  page.Choice(id, o.label, std::move(labels), index < 0 ? first : index, first, o.about,
              [&values, gameId, key, choices = o.choices](int i) { SetGameOptionText(values, gameId, key, choices[static_cast<size_t>(i)].id); });
}

// In words of up to three lines, below the page's rows.
void SettingsScreen::DrawAbout(Frame& f, std::string_view text) {
  const float top = f.H - kAboutHeight + 20.0f, px = 27 * f.s, room = f.contentWidth * f.s;
  f.canvas.FillRect(f.R(f.contentLeft, top - 14.0f, f.contentWidth, 2.0f), theme_.Ink(0.12f));
  std::vector<std::string> lines(1);
  while (!text.empty()) {
    const size_t end = std::min(text.find(' '), text.size());
    const std::string word(text.substr(0, end));
    text.remove_prefix(std::min(end + 1, text.size()));
    const std::string longer = lines.back().empty() ? word : lines.back() + " " + word;
    if (lines.back().empty() || f.canvas.MeasureText(theme_.fontRegular, px, longer) <= room) lines.back() = longer;
    else lines.push_back(word);
  }
  // More than three lines (a long folder name on a narrow screen) are made smaller together.
  const float step = lines.size() <= 3 ? 34.0f : 102.0f / static_cast<float>(lines.size());
  for (size_t i = 0; i < lines.size(); ++i) {
    float size = std::min(px, step * 0.8f * f.s);
    if (const float w = f.canvas.MeasureText(theme_.fontRegular, size, lines[i]); w > room && w > 0.0f) size *= room / w;
    const float y = top + 16.0f + step * static_cast<float>(i);
    f.canvas.DrawTextBaseline(theme_.fontRegular, size, Vec2(f.contentLeft * f.s, f.CapBaseline(theme_.fontRegular, size, y * f.s)), theme_.textPrimary.MulAlpha(0.85f), lines[i]);
  }
}

std::string SettingsScreen::CategoryKey(SettingsPage page, std::string_view tab, std::string_view title) {
  std::string key = kPageNames[static_cast<size_t>(page)];
  if (!tab.empty()) key += "." + std::string(tab);
  key += "." + std::string(title);
  for (char& c : key) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    else if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.')) c = '_';
  }
  return key;
}

bool SettingsScreen::IsOpen(const std::string& key) const { return std::find(closed_->begin(), closed_->end(), key) == closed_->end(); }

// A heading, which opens and closes what is under it.
void SettingsScreen::DrawCategory(Frame& f, const Line& line, float y) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, centre = y + kPageHeadingHeight - 26.0f;
  const Rect rect = f.R(f.contentLeft, centre - 24.0f, f.contentWidth, 48.0f);
  const ui::Interaction ia = ui.Interact(line.id, rect);
  const float hot = ui.Animate(line.id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f), open = ui.Animate(line.id ^ 0xA5A5A5A5u, line.open ? 1.0f : 0.0f);
  if (hot > 0.01f) c.FillRect(rect, theme_.RowFill(theme_.Ink(0.08f * hot), hot), theme_.Round(10 * s));
  if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
  const Color colour = theme_.OnRow(theme_.accent, hot);
  // An arrow that points at the title while closed, and down while open.
  const float angle = open * 1.5707964f, px = 30 * s;
  const Vec2 middle((f.contentLeft + 18.0f) * s, centre * s), along(std::cos(angle), std::sin(angle)), across(-along.y, along.x);
  const Vec2 tip = middle + along * (5 * s), back = middle - along * (4 * s);
  c.DrawLine(back + across * (8 * s), tip, 3.5f * s, colour);
  c.DrawLine(back - across * (8 * s), tip, 3.5f * s, colour);
  const std::string title = Upper(line.title);
  const float left = (f.contentLeft + 38.0f) * s;
  c.DrawTextBaseline(theme_.fontBold, px, Vec2(left, f.CapBaseline(theme_.fontBold, px, centre * s)), colour, title);
  float end = left + c.MeasureText(theme_.fontBold, px, title) + 16 * s;
  if (line.changed) c.FillCircle(Vec2(end + 2 * s, centre * s), 4 * s, colour), end += 20 * s;
  c.FillRect(Rect(end, (centre - 1.0f) * s, rect.Right() - 12 * s - end, 2 * s), theme_.Ink(0.12f));
  if (ia.clicked) {
    if (line.open) closed_->push_back(line.key);
    else std::erase(*closed_, line.key);
  }
}

void SettingsScreen::DrawLines(Frame& f, const PageRows& page) {
  const std::vector<Line>& lines = page.lines;
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  if (const std::string tab = std::format("{}:{}", static_cast<int>(page_), ShownTab()); tab != scrolledTab_) {
    scrolledTab_ = tab;
    gamesScroll_ = 0;
  }
  if (!played_.empty() && page_ == SettingsPage::Games) {
    const auto name = std::find_if(entries_.begin(), entries_.end(), [&](const GameEntry& e) { return e.id == played_; });
    const std::string key = name == entries_.end() ? std::string() : CategoryKey(page_, ShownTab(), std::format("When {} is played", name->name));
    float y = 0.0f;
    bool opens = false;
    for (const Line& line : lines) {
      if (line.heading && line.key == key) {
        gamesScroll_ = static_cast<int>(y);
        gamesFocus_ = line.id;
        ui.SetFocus(line.id);
        opens = !line.open;
      }
      y += line.height;
    }
    std::erase(*closed_, key);
    if (!opens) played_.clear();  // otherwise once more in the next frame, when its rows are there
  }
  std::vector<float> at;  // virtual units from the top of the list
  float end = 0.0f;
  size_t lastRow = 0;
  for (size_t i = 0; i < lines.size(); ++i) {
    at.push_back(end);
    end += lines[i].height;
    if (lines[i].id != ui::kNoWidget) lastRow = i;
  }

  const float top = kFirstRowY + (HasTabStrip() ? kRowStep : 0.0f);
  const float viewH = f.H - top - kAboutHeight;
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
    const Rect row = f.R(f.contentLeft, y, f.contentWidth, kPageRowHeight);
    if (lines[i].heading) {
      DrawCategory(f, lines[i], y);
      continue;
    }
    lines[i].draw(row, y);
    if (lines[i].changed) c.FillCircle(Vec2(row.x + 14 * f.s, row.Center().y), 4 * f.s, theme_.OnRow(theme_.accent, ui.FocusedId() == id ? 1.0f : 0.0f));
  }
  ui.ClearPointerArea();
  c.PopClip();

  if (last != ui::kNoWidget) ui.LinkNav(last, ui::NavDirection::Down, last);  // not into the side bar
  if (HasTabStrip()) {
    // Straight down from any tab, and back up to the selected game's tab rather than whichever tab happens to be nearest.
    // With nothing below the tabs, Down stays put instead of sliding diagonally into the side bar.
    for (const GameEntry& g : games_) ui.LinkNav(GameTabId(g.id), ui::NavDirection::Down, first != ui::kNoWidget ? first : GameTabId(g.id));
    if (first != ui::kNoWidget) ui.LinkNav(first, ui::NavDirection::Up, GameTabId(ShownTab()));
  }

  // What the focus is on, or the page.
  const auto chosen = std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return l.id != ui::kNoWidget && l.id == ui.FocusedId(); });
  DrawAbout(f, chosen == lines.end() ? page.about : chosen->about);
}

}  // namespace ssx::launcher
