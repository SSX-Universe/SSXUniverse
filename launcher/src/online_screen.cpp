#include "ssx/launcher/online_screen.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 64.0f;
constexpr float kOptionWidth = 620.0f;
constexpr float kOptionHeight = 92.0f;
constexpr float kOptionGap = 14.0f;
constexpr float kFieldWidth = 520.0f;
constexpr float kFieldHeight = 76.0f;
constexpr float kBackWidth = 260.0f;

constexpr int kModeCount = static_cast<int>(kOnlineMenu.size());

}  // namespace

const char* OnlineModeName(OnlineMode mode) {
  switch (mode) {
    case OnlineMode::SingleEvent: return "Single Event";
    case OnlineMode::Tournament: return "Tournament";
    case OnlineMode::Speedrun: return "Speedrun";
    case OnlineMode::Leaderboards: return "Leaderboards";
    case OnlineMode::OnlinePlay: return "Online Play";
    case OnlineMode::DirectConnect: return "Direct Connect";
    case OnlineMode::Count: break;
  }
  return "";
}

const char* OnlineModeDescription(OnlineMode mode) {
  switch (mode) {
    case OnlineMode::SingleEvent: return "One race or trick event on any course, with any rider and board.";
    case OnlineMode::Tournament: return "A series of events scored on points.";
    case OnlineMode::Speedrun: return "Timed runs with splits and recorded attempts.";
    case OnlineMode::Leaderboards: return "Your best runs on every map.";
    case OnlineMode::OnlinePlay: return "Find parties and players on the official server.";
    case OnlineMode::DirectConnect: return "Host a party yourself, or join one by its host's address.";
    case OnlineMode::Count: break;
  }
  return "";
}

ui::WidgetId OnlineScreen::ModeId(OnlineMode mode) { return ui::HashId("online_mode", static_cast<int>(mode)); }
ui::WidgetId OnlineScreen::UsernameId() { return ui::HashId("online_username"); }
ui::WidgetId OnlineScreen::BackId() { return ui::HashId("online_back"); }

OnlineResult OnlineScreen::Update(ui::Context& ui, render::Canvas& canvas, OnlineSettings& online) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  OnlineResult result;

  detail::DrawBackground(f, theme_, true);
  // Accept from a controller, which no key came with, gets letters to choose from; keys and the mouse type into the box.
  const bool enabled = ui.InteractionEnabled();
  if (enabled && editing_ == ui::kNoWidget && !keyboard_.IsOpen() && ui.AcceptedByNav(UsernameId()) && ui.RawInput().keyPressed == platform::Key::Unknown) {
    keyboard_.Open(online.username);
    ui.AddCue(ui::Cue::Accept);
    keyboardNew_ = true;  // from the next frame, so that this press doesn't type
  }
  const bool typing = keyboard_.IsOpen();
  if (typing) ui.SetInteractionEnabled(false);
  ui.SetDefaultFocus(ModeId(OnlineMode::OnlinePlay));  // the top option

  // --- Title ---
  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(80 * s, f.CapBaseline(theme_.fontBold, titlePx, 110 * s)),
                          theme_.textPrimary, "SSX ONLINE");
  canvas.FillRect(f.R(80, 160, 160, 6), theme_.accent, theme_.Round(3 * s));
  detail::DrawNote(f, theme_, 80, 200, "Preview: races on your games' courses, against the clock or with others over a network.");

  // --- Mode options, centred ---
  const float listH = kModeCount * kOptionHeight + (kModeCount - 1) * kOptionGap;
  const float x = (f.W - kOptionWidth) * 0.5f;
  const float top = (f.H - listH) * 0.5f - 20.0f;
  for (int i = 0; i < kModeCount; ++i) {
    const OnlineMode mode = kOnlineMenu[static_cast<size_t>(i)];
    const ui::WidgetId id = ModeId(mode);
    const float y = top + static_cast<float>(i) * (kOptionHeight + kOptionGap);
    const Rect rect = f.R(x, y, kOptionWidth, kOptionHeight);
    const ui::Interaction ia = ui.Interact(id, rect);
    if (ia.focused) lastFocused_ = mode;
    if (ia.clicked) result = {OnlineAction::Start, mode};

    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    canvas.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + 0.09f * hot), hot), theme_.Round(14 * s));
    canvas.FillRect(f.R(x, y + 22, 6, kOptionHeight - 44), theme_.accent.MulAlpha(hot), theme_.Round(3 * s));
    if (ia.focused && ui.UsingNav()) canvas.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(14 * s));

    const float px = 48 * s;
    const char* name = OnlineModeName(mode);
    const float w = canvas.MeasureText(theme_.fontBold, px, name);
    canvas.DrawTextBaseline(theme_.fontBold, px, Vec2(rect.Center().x - w * 0.5f, f.CapBaseline(theme_.fontBold, px, rect.Center().y)),
                            theme_.OnRow(Color::Lerp(theme_.textDim, theme_.textPrimary, 0.6f + 0.4f * hot), hot), name);
  }

  // Description of the focused mode, under the list.
  {
    const float px = 30 * s;
    const char* desc = OnlineModeDescription(lastFocused_);
    const float w = canvas.MeasureText(theme_.fontSemiBold, px, desc);
    canvas.DrawTextBaseline(theme_.fontSemiBold, px,
                            Vec2(f.W * 0.5f * s - w * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, (top + listH + 48) * s)),
                            theme_.textDim, desc);
  }

  // --- Username, bottom left ---
  const float fieldY = f.H - kMargin - kFieldHeight;
  {
    const float px = 24 * s;
    canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * s, f.CapBaseline(theme_.fontSemiBold, px, (fieldY - 22) * s)),
                            theme_.textDim, "USERNAME");
  }
  const bool wasEditing = editing_ != ui::kNoWidget;
  ui::TextField(ui, canvas, theme_, UsernameId(), f.R(kMargin, fieldY, kFieldWidth, kFieldHeight), online.username,
                "Enter a username", kUsernameMaxChars, editing_);
  if (wasEditing && editing_ == ui::kNoWidget) online.username = SanitizeUsername(online.username);

  // --- Back, bottom right ---
  if (ui::Button(ui, canvas, theme_, BackId(), f.R(f.W - kMargin - kBackWidth, fieldY, kBackWidth, kFieldHeight), "Back", false)) {
    result.action = OnlineAction::Back;
  }
  if (ui.Input().navCancel && !typing) result.action = OnlineAction::Back;  // withheld while typing

  // The corners are too far off-axis for spatial navigation, so link them explicitly.
  const ui::WidgetId last = ModeId(kOnlineMenu.back());
  ui.LinkNav(last, ui::NavDirection::Down, UsernameId());
  ui.LinkNav(UsernameId(), ui::NavDirection::Up, last);
  ui.LinkNav(UsernameId(), ui::NavDirection::Right, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Left, UsernameId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, last);

  if (typing) {
    ui.SetInteractionEnabled(enabled);
    if (keyboardNew_) {
      keyboardNew_ = false;
    } else if (enabled && !keyboard_.Update(ui, canvas, theme_, "Username", online.username, kUsernameMaxChars)) {
      online.username = SanitizeUsername(online.username);
      ui.SetFocus(UsernameId());
    }
  }
  if (result.action == OnlineAction::Back && editing_ != ui::kNoWidget) {
    editing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
    ui.SetTextInput(false);
    online.username = SanitizeUsername(online.username);
  }
  return result;
}

}  // namespace ssx::launcher
