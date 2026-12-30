#include "ssx/launcher/replay_screen.h"

#include "room_row.h"
#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kTop = 220.0f;
constexpr float kRow = 84.0f, kRowGap = 6.0f;
constexpr float kButton = 76.0f, kGap = 14.0f;
constexpr const char* kDot = "  \xC2\xB7  ";

std::string When(i64 unix) {
  const std::chrono::sys_seconds at{std::chrono::seconds(unix)};
  const auto day = std::chrono::floor<std::chrono::days>(at);
  const std::chrono::year_month_day date(day);
  constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  return std::format("{} {} {}", static_cast<unsigned>(date.day()), kMonths[(static_cast<unsigned>(date.month()) + 11) % 12], static_cast<int>(date.year()));
}

std::string Place(int place) {
  const char* ending = place == 1 ? "st" : place == 2 ? "nd" : place == 3 ? "rd" : "th";  // there are never more than seven
  return std::format("{}{}", place, ending);
}

}  // namespace

ui::WidgetId ReplayScreen::ReplayId(int index) { return ui::HashId("replay", index); }
ui::WidgetId ReplayScreen::WatchId() { return ui::HashId("replay_watch"); }
ui::WidgetId ReplayScreen::KeepId() { return ui::HashId("replay_keep"); }
ui::WidgetId ReplayScreen::RemoveId() { return ui::HashId("replay_remove"); }
ui::WidgetId ReplayScreen::BackId() { return ui::HashId("replay_back"); }

bool ReplayScreen::Update(ui::Context& ui, render::Canvas& canvas, const LobbyContent& content) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  detail::DrawBackground(f, theme_, true);
  // Shrunk if there is no room for all of it. `align`: 0 from `x` on, 1 up to it.
  const auto say = [&](render::FontId font, float px, float x, float y, float room, Color colour, const std::string& text, float align = 0.0f) {
    px *= s;
    float w = canvas.MeasureText(font, px, text);
    if (w > room * s && w > 0.0f) px *= std::max(0.0f, room * s) / w, w = room * s;
    canvas.DrawTextBaseline(font, px, Vec2(x * s - w * align, f.CapBaseline(font, px, y * s)), colour, text);
  };
  say(theme_.fontBold, 80, kMargin, 110, f.W * 0.6f, theme_.textPrimary, "REPLAYS");
  canvas.FillRect(f.R(kMargin, 160, 160, 6), theme_.accent, theme_.Round(3 * s));

  if (!listed_) return true;  // until they have been looked up, in a frame or so
  const int count = static_cast<int>(replays_.size());
  if (enter_) ui.SetFocus(count > 0 ? ReplayId(0) : BackId()), enter_ = false;
  if (focusNext_ != ui::kNoWidget) ui.SetFocus(std::exchange(focusNext_, ui::kNoWidget));  // not at once: the same press would go on to it
  ui.SetDefaultFocus(count > 0 ? ReplayId(0) : BackId());
  const Rect back = f.R(f.W - 64.0f - 260.0f, f.H - 64.0f - kButton, 260.0f, kButton);
  bool stays = !(ui::Button(ui, canvas, theme_, BackId(), back, "Back", false) || ui.Input().navCancel);
  if (count == 0) {
    say(theme_.fontBold, 40, kMargin, kTop + 30, f.W - 2 * kMargin, theme_.textPrimary, "No replays yet");
    say(theme_.fontSemiBold, 28, kMargin, kTop + 86, f.W - 2 * kMargin, theme_.textDim, "Finish a race with up to 6 others in Online Play or Direct Connect, and you can watch it again here.");
    return stays;
  }

  // --- The races, on the left ---
  const float bottom = f.H - 64.0f - kButton - 24.0f, right = std::min(660.0f, f.W * 0.38f), listW = f.W - 2 * kMargin - right - 48.0f, listH = bottom - kTop;
  const int visible = std::max(1, static_cast<int>((listH + kRowGap) / (kRow + kRowGap)));
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(kMargin, kTop, listW, listH).Contains(in.mousePos)) scroll_ -= static_cast<int>(std::lround(in.wheel));
  if (const ui::WidgetId focus = ui.FocusedId(); focus != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (focus == ReplayId(i)) shown_ = i, scroll_ = std::clamp(scroll_, i - visible + 1, i);
    }
    if (focus != RemoveId()) sure_ = false;
    for (int i = count; i < count + 2; ++i) {
      if (focus == ReplayId(i)) ui.SetFocus(ReplayId(count - 1));  // the last one was removed
    }
    lastFocus_ = ui.FocusedId();
  }
  shown_ = std::clamp(shown_, 0, count - 1);
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));
  const bool scrolls = count > visible;
  canvas.PushClip(f.R(kMargin - 4, kTop - 4, listW + 8, listH + 8));
  for (int i = std::max(0, scroll_ - 1); i <= std::min(count - 1, scroll_ + visible); ++i) {
    const ReplayEntry& r = replays_[static_cast<size_t>(i)];
    const float x = kMargin, y = kTop + static_cast<float>(i - scroll_) * (kRow + kRowGap), width = listW - (scrolls ? 20.0f : 0.0f), middle = y + kRow * 0.5f;
    const Rect rect = f.R(x, y, width, kRow);
    const ui::Interaction ia = ui.Interact(ReplayId(i), rect, i >= scroll_ && i < scroll_ + visible ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    const float hot = ui.Animate(ReplayId(i) ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    canvas.FillRect(rect, theme_.RowFill(theme_.Ink((i == shown_ ? 0.11f : 0.05f) + 0.07f * hot), hot), theme_.Round(10 * s));
    if (ia.focused && ui.UsingNav()) canvas.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    if (ia.clicked) shown_ = i, focusNext_ = WatchId();
    const Color strong = theme_.OnRow(theme_.textPrimary, hot), dim = theme_.OnRow(theme_.textDim, hot);
    const LobbyMap* map = detail::FindMap(content, r.courseId, r.type);
    const LobbyGame* game = detail::FindGame(content, r.gameId);
    const float boxH = kRow - 16, boxW = boxH * 1.5f;
    if (const render::CanvasImage* picture = !map || map->image.empty() ? nullptr : canvas.LoadImageFile(map->image); picture && picture->height > 0 && picture->width > 0) {
      const float shape = static_cast<float>(picture->width) / static_cast<float>(picture->height), w = std::min(boxW, boxH * shape), h = w / shape;
      canvas.DrawImage(*picture, f.R(x + 12 + (boxW - w) * 0.5f, middle - h * 0.5f, w, h));
    }
    std::string how;
    for (size_t p = 0; p < r.riders.size(); ++p) {
      if (r.riders[p].me) how = std::format("{} of {}", Place(static_cast<int>(p) + 1), r.riders.size());
    }
    const float textX = x + boxW + 34, end = x + width - 22, side = 190.0f;
    say(theme_.fontBold, 32, textX, y + kRow * 0.33f, end - side - textX, strong, map ? map->name : "A map you don't have");
    say(theme_.fontSemiBold, 24, textX, y + kRow * 0.70f, end - side - textX, dim, (game ? game->name : std::string("A game you don't have")) + kDot + EventTypeName(r.type) + (r.kept ? std::string(kDot) + "Kept" : ""));
    say(theme_.fontBold, 32, end, y + kRow * 0.33f, side - 16, strong, how, 1.0f);
    say(theme_.fontSemiBold, 24, end, y + kRow * 0.70f, side - 16, dim, When(r.when), 1.0f);
    ui.LinkNav(ReplayId(i), ui::NavDirection::Up, i > 0 ? ReplayId(i - 1) : ReplayId(0));
    ui.LinkNav(ReplayId(i), ui::NavDirection::Down, i + 1 < count ? ReplayId(i + 1) : BackId());
    ui.LinkNav(ReplayId(i), ui::NavDirection::Right, WatchId());
  }
  canvas.PopClip();
  if (scrolls) ui::ScrollBar(ui, canvas, theme_, ui::HashId("replay_scroll"), f.R(kMargin + listW - 8, kTop, 8, listH), scroll_, visible, count);

  // --- The one that is shown, on the right ---
  const ReplayEntry& r = replays_[static_cast<size_t>(shown_)];
  const float x = f.W - kMargin - right;
  const LobbyMap* map = detail::FindMap(content, r.courseId, r.type);
  const bool there = map && detail::FindGame(content, r.gameId);
  canvas.FillRect(f.R(x, kTop, right, listH), theme_.Ink(0.05f), theme_.Round(14 * s));
  say(theme_.fontBold, 44, x + 28, kTop + 46, right - 56, theme_.textPrimary, map ? map->name : "A map you don't have");
  const float buttons = bottom - 3 * kButton - 2 * kGap - 24, top = kTop + 96, note = buttons - 26;
  const float line = std::min(52.0f, (note - 24 - top) / static_cast<float>(std::max<size_t>(r.riders.size(), 1)));
  for (size_t i = 0; i < r.riders.size(); ++i) {
    const ReplayEntry::Rider& p = r.riders[i];
    const float y = top + (static_cast<float>(i) + 0.5f) * line, px = std::min(30.0f, line * 0.62f);
    const Color colour = p.me ? theme_.accent : theme_.textPrimary;
    say(theme_.fontBold, px, x + 28, y, 40, colour, std::to_string(i + 1));
    say(theme_.fontSemiBold, px, x + 76, y, right - 76 - 220, colour, p.name);
    say(theme_.fontSemiBold, px, x + right - 28, y, 180, colour, p.result, 1.0f);
  }
  say(theme_.fontSemiBold, 22, x + 28, note, right - 56, theme_.textDim,
      !there ? "Install its games to watch it." : !r.oldVersion.empty() ? r.oldVersion + ": small things may look different." : r.kept ? "Kept until you delete it." : "Only your last 10 races stay here. Keep it to have it for good.");
  const auto button = [&](int i, ui::WidgetId id, const std::string& name, bool primary) {
    return ui::Button(ui, canvas, theme_, id, f.R(x + 24, buttons + static_cast<float>(i) * (kButton + kGap), right - 48, kButton), name.c_str(), primary);
  };
  if (button(0, WatchId(), "Watch", true) && there) asked_ = {Ask::Watch, r};
  if (button(1, KeepId(), r.kept ? "Don't keep" : "Keep", false)) asked_ = {Ask::Keep, r};
  if (button(2, RemoveId(), sure_ ? "Press again to delete" : "Delete", false)) {
    if (std::exchange(sure_, !sure_)) asked_ = {Ask::Remove, r}, focusNext_ = ReplayId(shown_);
  }
  for (const ui::WidgetId id : {WatchId(), KeepId(), RemoveId()}) ui.LinkNav(id, ui::NavDirection::Left, ReplayId(shown_));
  ui.LinkNav(RemoveId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, RemoveId());
  ui.LinkNav(BackId(), ui::NavDirection::Left, ReplayId(std::min(scroll_ + visible, count) - 1));
  return stays;
}

}  // namespace ssx::launcher
