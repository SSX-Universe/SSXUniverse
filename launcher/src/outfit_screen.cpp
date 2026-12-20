#include "ssx/launcher/outfit_screen.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kListTop = 262.0f;
constexpr float kListWidth = 720.0f;
constexpr float kRow = 72.0f;
constexpr float kGap = 6.0f;
constexpr float kBottom = 64.0f;
constexpr float kBar = 18.0f;

std::string Upper(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

}  // namespace

ui::WidgetId OutfitScreen::RowId(int id) { return ui::HashId("outfit_row", id); }
ui::WidgetId OutfitScreen::CloseId() { return ui::HashId("outfit_close"); }

void OutfitScreen::Open() {
  open_ = {{OutfitSource::kTop, ""}};
  focusNext_ = ui::kNoWidget;
  focusFirst_ = true;
  scroll_ = 0;
  lastFocus_ = ui::kNoWidget;
}

bool OutfitScreen::Update(ui::Context& ui, render::Canvas& canvas, OutfitSource& outfits) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  if (open_.empty()) Open();
  detail::DrawBackground(f, theme_, true);

  // Text no wider than `room`, which a game's letters may need.
  const auto text = [&](render::FontId font, float size, float x, float y, Color colour, const std::string& what, float room) {
    float px = size * s;
    if (const float w = canvas.MeasureText(font, px, what); w > room * s) px *= room * s / w;
    canvas.DrawTextBaseline(font, px, Vec2(x * s, f.CapBaseline(font, px, y * s)), colour, what);
  };

  // The character, under everything else.
  const float left = kMargin + kListWidth + 40.0f;
  const Rect stage = f.R(left, 0, f.W - left, f.H);
  if (const render::CanvasImage* picture = outfits.Picture({f.W * s, f.H * s}, stage, open_.back().id)) canvas.DrawImage(*picture, stage);

  text(theme_.fontBold, 80, kMargin, 110, theme_.textPrimary, Upper(outfits.Name()), kListWidth);
  canvas.FillRect(f.R(kMargin, 160, 160, 6), theme_.accent, theme_.Round(3 * s));
  text(theme_.fontSemiBold, 32, kMargin, 208, theme_.textDim, open_.size() > 1 ? open_.back().name : "Outfit", kListWidth);

  // The list.
  const std::vector<OutfitSource::Row>& rows = outfits.List(open_.back().id);
  const bool limited = outfits.Fullness() >= 0.0f;
  const float listH = f.H - kListTop - kBottom - (limited ? 96.0f : 40.0f);
  const auto topOf = [](size_t i) { return static_cast<float>(i) * (kRow + kGap); };
  if (focusFirst_ || focusNext_ != ui::kNoWidget) {
    ui.SetFocus(focusNext_ != ui::kNoWidget ? focusNext_ : rows.empty() ? CloseId() : RowId(rows.front().id));
    focusFirst_ = false;
    focusNext_ = ui::kNoWidget;
  }
  ui.SetDefaultFocus(rows.empty() ? CloseId() : RowId(rows.front().id));
  const Rect view = f.R(kMargin - 6, kListTop - 6, kListWidth + 12, listH + 12);
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && view.Contains(in.mousePos)) scroll_ -= static_cast<int>(std::lround(in.wheel * (kRow + kGap)));
  if (const ui::WidgetId focus = ui.FocusedId(); focus != lastFocus_) {
    lastFocus_ = focus;
    for (size_t i = 0; ui.UsingNav() && i < rows.size(); ++i) {
      if (RowId(rows[i].id) != focus) continue;
      const int from = static_cast<int>(topOf(i));
      scroll_ = std::clamp(scroll_, std::min(static_cast<int>(std::ceil(topOf(i) + kRow - listH)), from), from);
    }
  }
  const int most = std::max(0, static_cast<int>(std::ceil(topOf(rows.size()) - kGap - listH)));
  scroll_ = std::clamp(scroll_, 0, most);
  ui::ScrollBar(ui, canvas, theme_, ui::HashId("outfit_scroll"), f.R(kMargin + kListWidth + 14, kListTop, 8, listH), scroll_, static_cast<int>(listH),
                static_cast<int>(listH) + most);

  int pressed = -1;
  const OutfitSource::Row* focused = nullptr;
  canvas.PushClip(view);
  ui.SetPointerArea(view);
  for (size_t i = 0; i < rows.size(); ++i) {
    const OutfitSource::Row& row = rows[i];
    const float y = kListTop + topOf(i) - static_cast<float>(scroll_);
    const Rect rect = f.R(kMargin, y, kListWidth, kRow);
    const ui::WidgetId id = RowId(row.id);
    const ui::Interaction ia = ui.Interact(id, rect);
    if (ia.clicked) pressed = static_cast<int>(i);
    if (ia.focused) focused = &row;
    if (y > kListTop + listH || y + kRow < kListTop) continue;
    const float hot = ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
    const float strength = row.allowed ? 1.0f : 0.45f;
    canvas.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + 0.07f * hot), hot), theme_.Round(10 * s));
    if (ia.focused && ui.UsingNav() && !theme_.FillsFocus()) canvas.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    float x = kMargin + 24.0f;
    if (row.picture && row.picture->width > 0 && row.picture->height > 0) {
      const float w = static_cast<float>(row.picture->width), h = static_cast<float>(row.picture->height), k = 60.0f / std::max(w, h);
      canvas.DrawImage(*row.picture, f.R(x + (60.0f - w * k) * 0.5f, y + (kRow - h * k) * 0.5f, w * k, h * k), Color(1, 1, 1, strength));
      x += 60.0f + 18.0f;
    }
    const Color colour = theme_.OnRow(theme_.textPrimary, hot).MulAlpha(strength);
    const float end = kMargin + kListWidth - 24.0f;
    text(theme_.fontSemiBold, 34, x, y + kRow * 0.5f, colour, row.name, end - 60.0f - x);
    const Vec2 mark((end - 16.0f) * s, (y + kRow * 0.5f) * s);
    if (row.opens) {
      canvas.DrawLine(mark + Vec2(-5, -10) * s, mark + Vec2(5, 0) * s, 3.5f * s, colour);
      canvas.DrawLine(mark + Vec2(5, 0) * s, mark + Vec2(-5, 10) * s, 3.5f * s, colour);
    } else if (row.worn) {
      const Color tick = theme_.OnRow(theme_.accent, hot);
      canvas.DrawLine(mark + Vec2(-13, 1) * s, mark + Vec2(-4, 10) * s, 5 * s, tick);
      canvas.DrawLine(mark + Vec2(-4, 10) * s, mark + Vec2(13, -10) * s, 5 * s, tick);
    }
  }
  ui.ClearPointerArea();
  canvas.PopClip();

  // How full the outfit is, with what the row in focus would make of it.
  const float below = kListTop + listH + 36.0f;
  if (limited) {
    const float now = std::clamp(outfits.Fullness(), 0.0f, 1.0f), then = std::clamp(now + (focused ? focused->takes : 0.0f), 0.0f, 1.0f);
    const bool refused = focused && !focused->allowed;
    const std::string label = refused ? "No room for it: take something off first" : "Outfit";
    text(theme_.fontSemiBold, 26, kMargin, below, refused ? theme_.textPrimary : theme_.textDim, label, kListWidth);
    const float y = below + 26.0f;
    canvas.FillRect(f.R(kMargin, y, kListWidth, kBar), theme_.Ink(0.14f), theme_.Round(kBar * 0.5f * s));
    canvas.FillRect(f.R(kMargin, y, kListWidth * std::max(now, then), kBar), theme_.accent.MulAlpha(0.45f), theme_.Round(kBar * 0.5f * s));
    canvas.FillRect(f.R(kMargin, y, kListWidth * std::min(now, then), kBar), theme_.accent, theme_.Round(kBar * 0.5f * s));
  }
  text(theme_.fontRegular, 26, left, f.H - 48.0f, theme_.textDim, "Right stick or A and D: turn    Shoulder buttons or Q and E: closer", f.W - left - kMargin);
  if (outfits.Changing()) text(theme_.fontSemiBold, 28, left, f.H - 92.0f, theme_.textDim, "Changing\xE2\x80\xA6", 300.0f);

  const bool close = detail::CloseButton(f, theme_, CloseId(), f.R(f.W - detail::kIconMargin - detail::kIconSize, detail::kIconMargin, detail::kIconSize, detail::kIconSize));
  ui.LinkNav(CloseId(), ui::NavDirection::Left, rows.empty() ? CloseId() : RowId(rows.front().id));
  ui.LinkNav(CloseId(), ui::NavDirection::Down, rows.empty() ? CloseId() : RowId(rows.front().id));
  if (close) return false;
  if (ui.Input().navCancel) {
    if (open_.size() <= 1) return false;
    focusNext_ = RowId(open_.back().id);
    open_.pop_back();
    scroll_ = 0;
    lastFocus_ = ui::kNoWidget;
    ui.AddCue(ui::Cue::Back);
  } else if (pressed >= 0) {
    const OutfitSource::Row row = rows[static_cast<size_t>(pressed)];
    if (row.opens) {
      open_.push_back({row.id, row.name});
      focusFirst_ = true;
      scroll_ = 0;
    } else if (row.allowed) {
      outfits.Press(row.id);
    }
  }
  return true;
}

}  // namespace ssx::launcher
