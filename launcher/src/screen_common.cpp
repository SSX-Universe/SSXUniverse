#include "screen_common.h"

#include "ssx/ui/widgets.h"

#include <string>

#include <algorithm>
#include <cmath>

namespace ssx::launcher::detail {

Connection ConnectionOf(render::Canvas& c, const ui::Theme& theme, PartyPlayer::Signal signal, int ping, float px) {
  using Signal = PartyPlayer::Signal;
  Connection is{.bars = signal == Signal::Good ? (ping < 0 ? 0 : 3) : signal == Signal::Poor ? 2 : signal == Signal::Bad ? 1 : 0, .ping = {}, .width = px * 0.3f + ui::SignalWidth(px)};
  if (ping >= 0 && signal != Signal::Lost) is.ping = std::to_string(ping) + " ms", is.width += px * 0.2f + c.MeasureText(theme.fontSemiBold, px * 0.62f, is.ping);
  return is;
}

void DrawConnection(render::Canvas& c, const ui::Theme& theme, const Connection& is, Vec2 at, float px) {
  ui::DrawSignal(c, Vec2(at.x + px * 0.3f, at.y), px, is.bars, theme.Ink(0.3f));
  c.DrawTextBaseline(theme.fontSemiBold, px * 0.62f, Vec2(at.x + px * 0.5f + ui::SignalWidth(px), at.y), theme.textDim, is.ping);
}

ScreenFrame MakeFrame(ui::Context& ui, render::Canvas& canvas) {
  const float s = ui.Scale();
  return ScreenFrame{ui, canvas, s, ui.ScreenSize().x / s, ui.ScreenSize().y / s};
}

namespace {

constexpr float kPi = 3.14159265f;

void DrawPieces(const ScreenFrame& f, const ui::Backdrop& backdrop, bool front) {
  for (const ui::Backdrop::Piece& p : backdrop.pieces) {
    if (p.front != front) continue;
    const float x = p.box.x + (p.right ? f.W : 0.0f);
    float y = p.box.y;
    if (p.seconds > 0.0f) y += (p.toY - y) * (0.5f - 0.5f * static_cast<float>(std::cos(std::fmod(f.ui.Time() / p.seconds, 1.0) * 2.0 * kPi)));
    y += p.bottom ? f.H : 0.0f;
    const float w = p.fillWidth ? f.W - p.margin - x : p.box.w, h = p.fillHeight ? f.H - p.margin - y : p.box.h;
    if (w <= 0.0f || h <= 0.0f) continue;
    // On whole pixels, so that pieces that stand against each other show no seam. What moves glides instead.
    const auto at = [&](float v) { return std::round(v * f.s); };
    const Rect box = p.seconds > 0.0f ? f.R(x, y, w, h)
                                      : Rect(at(x), at(y), std::max(at(x + w) - at(x), 1.0f), std::max(at(y + h) - at(y), 1.0f));
    if (p.file.empty()) {
      f.canvas.FillRect(box, p.color);
      continue;
    }
    const render::CanvasImage* image = f.canvas.LoadImageFile(p.file);
    if (!image) continue;
    const float top = p.flip ? 1.0f : 0.0f, down = p.flip ? -1.0f : 1.0f;
    if (p.tile <= 0.0f) {
      if (p.flip) f.canvas.DrawImagePart(*image, Rect(0, top, 1, down), box, p.color);
      else f.canvas.DrawImage(*image, box, p.color);
      continue;
    }
    for (float done = 0.0f; done < w; done += p.tile) {
      const float part = std::min(p.tile, w - done), left = at(x + done);
      f.canvas.DrawImagePart(*image, Rect(0, top, part / p.tile, down), Rect(left, box.y, at(x + done + part) - left, box.h), p.color);
    }
  }
}

// Flakes drift down and a little sideways, each at its own pace, and come round again at the top.
void DrawSnow(const ScreenFrame& f, const ui::Backdrop::Snow& snow, int firstFlake) {
  const render::CanvasImage* image = f.canvas.LoadImageFile(snow.file);
  if (!image || image->width == 0) return;
  const auto wrap = [](double v) { return static_cast<float>(v - std::floor(v)); };
  const double t = f.ui.Time();
  if (snow.crossMax > 0.0f) {
    // Across the whole picture, edge to edge, each flake on a path of its own that it takes again and again; it spins
    // and turns edge-on as it goes, and fades in and out at the edges.
    const float W = f.W, H = f.H;
    for (int i = firstFlake; i < firstFlake + snow.count; ++i) {
      const double a = wrap(i * 0.61803399), b = wrap(i * 0.41421356 + 0.2), c = wrap(i * 0.73205081 + 0.5),
                   d = wrap(i * 0.30277564 + 0.7), e = wrap(i * 0.23606798 + 0.1);
      const double seconds = snow.crossMin + (snow.crossMax - snow.crossMin) * b;
      const double cycle = seconds * (1.2 + 0.6 * e);  // a pause off the picture before it comes again
      const double p = wrap(t / cycle + a) * cycle / seconds;
      if (p >= 1.0) continue;
      const float size = snow.size * (0.45f + 0.75f * static_cast<float>(c));
      const float x = static_cast<float>(-size + p * (W + 2.0f * size));
      const float y0 = static_cast<float>(c) * H, y1 = y0 + static_cast<float>(d - 0.5) * 0.6f * H;
      const float y = y0 + (y1 - y0) * static_cast<float>(p) + std::sin(static_cast<float>(p) * kPi) * static_cast<float>(e - 0.5) * 0.25f * H;
      const float spin = static_cast<float>(p) * (3.14f + 7.7f * static_cast<float>(d));
      const float flip = std::cos(std::sin(static_cast<float>(p) * kPi) * static_cast<float>(e) * kPi * 0.5f);
      const float fade = static_cast<float>(std::min({1.0, p / 0.08, (1.0 - p) / 0.08}));
      const float h = size * static_cast<float>(image->height) / static_cast<float>(image->width);
      const float w = size * std::max(flip, 0.08f);
      f.canvas.DrawImagePart(*image, Rect(0, 0, 1, 1), f.R(x - w * 0.5f, y - h * 0.5f, w, h),
                             Color(1, 1, 1, snow.alpha * fade * (0.4f + 0.6f * static_cast<float>(a))), spin);
    }
    return;
  }
  for (int i = firstFlake; i < firstFlake + snow.count; ++i) {
    // Evenly spread, never repeating: multiples of irrational numbers.
    const float a = wrap(i * 0.61803399), b = wrap(i * 0.41421356 + 0.2), c = wrap(i * 0.73205081 + 0.5);
    const float size = snow.size * (0.45f + 0.75f * c);
    const float x = wrap(a + t * (0.004 + 0.006 * b)) * (f.W + size) - size;
    const float y = wrap(b + t * (0.012 + 0.020 * c)) * (f.H + size) - size;
    const float h = size * static_cast<float>(image->height) / static_cast<float>(image->width);
    f.canvas.DrawImage(*image, f.R(x, y, size, h), Color(1, 1, 1, snow.alpha * (0.4f + 0.6f * a)));
  }
}

// The look the launcher has without a style.
void DrawOwnBackground(const ScreenFrame& f, const ui::Theme& theme) {
  f.canvas.FillRectGradientV(Rect(0, 0, f.W * f.s, f.H * f.s), Color::Hex(0x0A1626), Color::Hex(0x10375A));
  // Two faint slope-like bands; stand-ins until key art exists.
  f.canvas.FillRotatedRect(Vec2(f.W * 0.65f * f.s, f.H * 0.52f * f.s), Vec2(f.W * 1.8f * f.s, 300 * f.s), -0.38f,
                           theme.Ink(0.03f));
  f.canvas.FillRotatedRect(Vec2(f.W * 0.75f * f.s, f.H * 0.86f * f.s), Vec2(f.W * 1.8f * f.s, 140 * f.s), -0.38f,
                           theme.Ink(0.025f));
}

}  // namespace

void DrawBackground(const ScreenFrame& f, const ui::Theme& theme, bool page) {
  const float W = f.W * f.s, H = f.H * f.s;
  if (theme.backdrop && !theme.backdrop->gradient.empty()) {
    const ui::Backdrop& b = *theme.backdrop;
    float x = 0.0f;
    for (size_t i = 0; i < b.gradient.size(); ++i) {
      // Solid up to the first stop, then from each to the next.
      const float to = std::round(std::clamp(b.gradient[i].at, 0.0f, 1.0f) * W);
      f.canvas.FillRectGradientH(Rect(x, 0, to - x, H), b.gradient[i == 0 ? 0 : i - 1].color, b.gradient[i].color);
      x = to;
    }
    f.canvas.FillRect(Rect(x, 0, W - x, H), b.gradient.back().color);
  } else {
    DrawOwnBackground(f, theme);
  }
  if (theme.backdrop) {
    DrawPieces(f, *theme.backdrop, false);
    for (size_t i = 0; i < theme.backdrop->snow.size(); ++i) DrawSnow(f, theme.backdrop->snow[i], static_cast<int>(i) * 1000);
  }
  if (page) f.canvas.FillRect(Rect(0, 0, W, H), theme.page);
}

void DrawSideBar(const ScreenFrame& f, const ui::Theme& theme) {
  f.canvas.FillRect(f.R(0, 0, kBarWidth, f.H), theme.bar);
  f.canvas.FillRect(f.R(kBarWidth - 1.5f, 0, 1.5f, f.H), theme.barText.WithAlpha(0.08f));
  if (theme.backdrop) DrawPieces(f, *theme.backdrop, true);
}

void DrawSideBarDivider(const ScreenFrame& f, const ui::Theme& theme, float y) {
  f.canvas.FillRect(f.R(kBarPad + 8, y, kBarWidth - 2 * kBarPad - 16, 1.5f), theme.barText.WithAlpha(0.12f));
}

ui::Interaction SideBarRow(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, float y, std::string_view text,
                           bool selected, bool available, const render::CanvasImage* image) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const Rect rect = f.R(kBarPad, y, kBarWidth - 2 * kBarPad, kRowHeight);
  const ui::Interaction ia = f.ui.Interact(id, rect);

  const float sel = f.ui.Animate(id ^ 0xA5A5A5A5u, selected ? 1.0f : 0.0f);
  const float hot = f.ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
  const float availability = available ? 1.0f : 0.55f;

  const Color plate = theme.barText.WithAlpha((0.03f + 0.07f * sel + 0.06f * hot) * availability);
  c.FillRect(rect, theme.RowFill(plate, std::max(sel, 0.35f * hot)), theme.Round(10 * s));
  if (!theme.FillsFocus()) c.FillRect(f.R(kBarPad, y + 16, 6, kRowHeight - 32), theme.accent.MulAlpha(sel), 3 * s);

  if (image && image->width > 0 && image->height > 0) {
    // Fit the logo to the row, left-aligned where the text would start. Dimmed a little until
    // the row is selected or focused, like the text.
    const float maxW = rect.w - 56 * s;
    const float maxH = rect.h - 14 * s;
    const float k = std::min(maxW / static_cast<float>(image->width), maxH / static_cast<float>(image->height));
    const float w = static_cast<float>(image->width) * k;
    const float h = static_cast<float>(image->height) * k;
    const float alpha = (0.72f + 0.28f * std::max(sel, hot)) * availability;
    c.DrawImage(*image, Rect(rect.x + 28 * s, rect.Center().y - h * 0.5f, w, h), Color(1, 1, 1, alpha));
  } else {
    const Color color = theme.OnRow(Color::Lerp(theme.barTextDim, theme.barText, std::max(sel, hot * 0.8f)).MulAlpha(availability), std::max(sel, 0.35f * hot));
    float px = 38 * s;
    const float room = rect.w - 48 * s;
    if (const float w = c.MeasureText(theme.fontSemiBold, px, text); w > room) px *= room / w;
    c.DrawTextBaseline(theme.fontSemiBold, px, Vec2(rect.x + 28 * s, f.CapBaseline(theme.fontSemiBold, px, rect.Center().y)),
                       color, text);
  }

  if (ia.focused && f.ui.UsingNav()) c.StrokeRect(rect, theme.accent, 2 * s, theme.Round(10 * s));
  return ia;
}

ui::Interaction IconButtonPlate(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect, float* hot, ui::InteractFlags flags) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const ui::Interaction ia = f.ui.Interact(id, rect, flags);
  *hot = f.ui.Animate(id ^ 0x9E3779B9u, ia.focused || (ia.hovered && !f.ui.UsingNav()) ? 1.0f : 0.0f);
  c.FillRect(rect, theme.Ink(0.06f + 0.14f * *hot), theme.Round(14 * s));
  if (ia.focused && f.ui.UsingNav()) c.StrokeRect(rect, theme.accent, 2 * s, theme.Round(14 * s));
  return ia;
}

bool CloseButton(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect, ui::InteractFlags flags) {
  float hot = 0.0f;
  const ui::Interaction ia = IconButtonPlate(f, theme, id, rect, &hot, flags);
  const float s = f.s;
  const Vec2 ctr = rect.Center();
  f.canvas.DrawLine(ctr + Vec2(-10 * s, -10 * s), ctr + Vec2(10 * s, 10 * s), 4 * s, IconColor(theme, hot));
  f.canvas.DrawLine(ctr + Vec2(-10 * s, 10 * s), ctr + Vec2(10 * s, -10 * s), 4 * s, IconColor(theme, hot));
  return ia.clicked;
}

void DrawHeading(const ScreenFrame& f, const ui::Theme& theme, float x, float y, float width, std::string_view text) {
  std::string upper(text);
  for (char& c : upper) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  const float px = 30 * f.s;
  const float left = (x + 4) * f.s;
  const float centre = (y + kHeadingHeight - 26) * f.s;
  f.canvas.DrawTextBaseline(theme.fontBold, px, Vec2(left, f.CapBaseline(theme.fontBold, px, centre)), theme.accent, upper);
  const float lineX = left + f.canvas.MeasureText(theme.fontBold, px, upper) + 16 * f.s;
  f.canvas.FillRect(Rect(lineX, centre - f.s, (x + width) * f.s - lineX, 2 * f.s), theme.Ink(0.12f));
}

float DrawHints(const ScreenFrame& f, const ui::Theme& theme, render::ButtonImages& buttons, float x, float y, float width, Color color, std::span<const ButtonHint> hints) {
  constexpr float kPicture = 36.0f, kWide = 56.0f, kText = 26.0f, kApart = 28.0f, kLine = 44.0f;
  const auto widthOf = [](render::PromptButton b) {
    return b == render::PromptButton::Count ? 0.0f : b >= render::PromptButton::LeftShoulder && b <= render::PromptButton::RightTrigger ? kWide : kPicture;
  };
  float at = x;
  for (const ButtonHint& h : hints) {
    if (h.word.empty()) continue;
    const float words = f.canvas.MeasureText(theme.fontSemiBold, kText * f.s, h.word) / f.s;
    const float all = widthOf(h.button) + widthOf(h.second) + 10.0f + words;
    if (at > x && at + all > x + width) at = x, y += kLine;
    for (const render::PromptButton b : {h.button, h.second}) {
      if (b == render::PromptButton::Count) continue;
      buttons.Draw(f.canvas, b, f.R(at, y - kPicture * 0.5f, widthOf(b), kPicture));
      at += widthOf(b);
    }
    f.canvas.DrawTextBaseline(theme.fontSemiBold, kText * f.s, Vec2((at + 10.0f) * f.s, f.CapBaseline(theme.fontSemiBold, kText * f.s, y * f.s)), color, h.word);
    at += 10.0f + words + kApart;
  }
  return at;
}

void DrawWarning(const ScreenFrame& f, const ui::Theme& theme, float x, float y, float width, std::string_view text) {
  constexpr float kSign = 30.0f, kGap = 10.0f;
  const Color amber = Color::Hex(0xFFB52E), mark = Color::Hex(0x1B1300);
  const auto at = [&](float across, float down) { return Vec2((x + across) * f.s, (y + down) * f.s); };
  f.canvas.FillTriangle({at(kSign * 0.5f, -14.0f), at(kSign, 12.0f), at(0.0f, 12.0f)}, {amber, amber, amber});
  f.canvas.DrawLine(at(kSign * 0.5f, -4.5f), at(kSign * 0.5f, 3.5f), 3.0f * f.s, mark);
  f.canvas.FillCircle(at(kSign * 0.5f, 8.0f), 1.8f * f.s, mark);
  float px = 24 * f.s;
  const float room = (width - kSign - kGap) * f.s;
  if (const float w = f.canvas.MeasureText(theme.fontSemiBold, px, text); w > room && w > 0.0f) px *= std::max(0.0f, room) / w;
  f.canvas.DrawTextBaseline(theme.fontSemiBold, px, Vec2((x + kSign + kGap) * f.s, f.CapBaseline(theme.fontSemiBold, px, y * f.s)), theme.textDim, text);
}

void DrawNote(const ScreenFrame& f, const ui::Theme& theme, float x, float y, std::string_view text) {
  float px = 26 * f.s;
  const float room = (f.W - x - 24.0f) * f.s;
  if (const float w = f.canvas.MeasureText(theme.fontRegular, px, text); w > room && room > 0.0f) px *= room / w;
  f.canvas.DrawTextBaseline(theme.fontRegular, px, Vec2(x * f.s, f.CapBaseline(theme.fontRegular, px, y * f.s)),
                            theme.textDim, text);
}

namespace {

// Centred on `y`, made smaller if it is wider than `room` (virtual units).
void Fitted(const ScreenFrame& f, render::FontId font, float px, float x, float y, float room, Color colour, std::string_view text, bool toTheRight) {
  px *= f.s;
  if (const float w = f.canvas.MeasureText(font, px, text); w > room * f.s && w > 0.0f) px *= std::max(0.0f, room * f.s) / w;
  const float w = toTheRight ? f.canvas.MeasureText(font, px, text) : 0.0f;
  f.canvas.DrawTextBaseline(font, px, Vec2(x * f.s - w, f.CapBaseline(font, px, y * f.s)), colour, text);
}

}  // namespace

bool DropDownButton(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& at, std::string_view label, std::string_view value, bool open) {
  const float s = f.s;
  const Rect r = f.R(at.x, at.y, at.w, at.h);
  const ui::Interaction ia = f.ui.Interact(id, r);
  open = open || ia.clicked;
  const float hot = f.ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused || open ? 1.0f : 0.0f);
  f.canvas.FillRect(r, theme.RowFill(theme.Ink(0.07f + 0.08f * hot), hot), theme.Round(10 * s));
  if ((ia.focused && f.ui.UsingNav()) || open) f.canvas.StrokeRect(r, theme.accent, 2 * s, theme.Round(10 * s));
  const float middle = at.y + at.h * 0.5f - 1;
  const float labelW = std::min(at.w * 0.4f, f.canvas.MeasureText(theme.fontSemiBold, 24 * s, label) / s);
  Fitted(f, theme.fontSemiBold, 24, at.x + 18, middle, at.w * 0.4f, theme.OnRow(theme.textDim, hot), label, false);
  Fitted(f, theme.fontSemiBold, 28, at.x + at.w - 52, middle, at.w - labelW - 86, theme.OnRow(theme.textPrimary, hot), value, true);
  const Vec2 tip((at.x + at.w - 28) * s, (middle + 5) * s);
  const Color line = theme.OnRow(theme.accent, hot);
  f.canvas.DrawLine(tip + Vec2(-8 * s, -8 * s), tip, 3 * s, line);
  f.canvas.DrawLine(tip, tip + Vec2(8 * s, -8 * s), 3 * s, line);
  return ia.clicked;
}

DropDownPick DropDownList(const ScreenFrame& f, const ui::Theme& theme, const Rect& button, std::span<const std::string> names, int chosen, ui::WidgetId (*entryId)(int)) {
  int first = 0;
  return LongDropDownList(f, theme, button, -1.0f, names, chosen, entryId, first);
}

DropDownPick LongDropDownList(const ScreenFrame& f, const ui::Theme& theme, const Rect& button, float top, std::span<const std::string> names, int chosen, ui::WidgetId (*entryId)(int), int& scroll) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const int count = static_cast<int>(names.size());
  constexpr float kInset = 8.0f, kEntryGap = 4.0f, kEntry = 56.0f, kBar = 16.0f;
  const float x = button.x, width = button.w, under = button.y + button.h + 6.0f, bottom = f.H - 24.0f;
  const bool scrolls = top >= 0.0f;
  const auto heightOf = [&](int entries, float each) { return static_cast<float>(entries) * (each + kEntryGap) - kEntryGap + 2 * kInset; };
  const int visible = scrolls ? std::clamp(static_cast<int>((bottom - top - 2 * kInset + kEntryGap) / (kEntry + kEntryGap)), 1, std::max(count, 1)) : count;
  const float entryH = scrolls ? kEntry : std::min(kEntry, (bottom - under - 2 * kInset) / static_cast<float>(std::max(count, 1)) - kEntryGap);
  const float height = heightOf(visible, entryH);
  const float y = scrolls ? std::min(under, bottom - height) : under;
  const Rect box = f.R(x, y, width, height);
  c.FillRect(f.R(x - 6, y - 2, width + 12, height + 14), Color(0, 0, 0, 0.35f), theme.Round(16 * s));  // shadow
  c.FillRect(box, theme.panel.WithAlpha(1.0f), theme.Round(12 * s));
  c.StrokeRect(box, theme.Ink(0.16f), 1.5f * s, theme.Round(12 * s));

  DropDownPick pick{.close = ui.Input().navCancel || (ui.Input().mousePressed && !box.Contains(ui.Input().mousePos))};
  // With a controller the list goes with the focus, with the mouse by the wheel and the bar.
  if (ui.UsingNav()) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() == entryId(i)) scroll = std::clamp(scroll, i - visible + 1, i);
    }
  } else if (ui.Input().wheel != 0.0f && box.Contains(ui.Input().mousePos)) {
    scroll -= static_cast<int>(std::lround(ui.Input().wheel));
  }
  scroll = std::clamp(scroll, 0, count - visible);
  const float barW = visible < count ? kBar : 0.0f;
  if (visible < count) ui::ScrollBar(ui, c, theme, ui::HashId("drop_down_scroll"), f.R(x + width - kInset - 8, y + kInset, 8, height - 2 * kInset), scroll, visible, count);
  for (int i = 0; i < count; ++i) {
    const Rect r = f.R(x + kInset, y + kInset + static_cast<float>(i - scroll) * (entryH + kEntryGap), width - 2 * kInset - barW, entryH);
    const ui::WidgetId id = entryId(i);
    const bool shown = i >= scroll && i < scroll + visible;
    const ui::Interaction ia = ui.Interact(id, r, shown ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    ui.LinkNav(id, ui::NavDirection::Up, i > 0 ? entryId(i - 1) : id);
    ui.LinkNav(id, ui::NavDirection::Down, i + 1 < count ? entryId(i + 1) : id);
    if (ia.clicked) pick = {.close = true, .entry = i};
    if (!shown) continue;
    c.FillRect(r, theme.RowFill(theme.Ink(0.03f + 0.10f * hot), hot), theme.Round(8 * s));
    if (i == chosen) c.FillRect(Rect(r.x, r.y + 12 * s, 5 * s, r.h - 24 * s), theme.accent, 2.5f * s);
    if (ia.focused && ui.UsingNav()) c.StrokeRect(r, theme.accent, 2 * s, theme.Round(8 * s));
    Fitted(f, theme.fontSemiBold, 28, r.x / s + 20, r.Center().y / s - 1, r.w / s - 32, theme.OnRow(i == chosen || hot > 0.5f ? theme.textPrimary : theme.textDim, hot), names[static_cast<size_t>(i)], false);
  }
  return pick;
}

void DrawPicture(render::Canvas& c, const ui::Theme& theme, float s, Rect box, const std::string& name, const std::string& image,
                 float initialPx) {
  if (const render::CanvasImage* picture = image.empty() ? nullptr : c.LoadImageFile(image)) {
    c.FillRect(box, theme.Ink(0.05f), theme.Round(12 * s));
    const float scale = std::min(box.w / static_cast<float>(picture->width), box.h / static_cast<float>(picture->height));
    const float w = static_cast<float>(picture->width) * scale;
    const float h = static_cast<float>(picture->height) * scale;
    c.DrawImage(*picture, Rect(box.Center().x - w * 0.5f, box.Center().y - h * 0.5f, w, h));
    c.StrokeRect(box, theme.Ink(0.10f), 1.5f * s, theme.Round(12 * s));
    return;
  }
  c.FillRect(box, theme.Ink(0.05f), theme.Round(12 * s));
  c.PushClip(box);
  for (int i = -2; i < static_cast<int>(box.w / (70 * s)) + 4; ++i) {
    const Vec2 centre(box.x + static_cast<float>(i) * 70 * s, box.Center().y);
    c.FillRotatedRect(centre, Vec2(18 * s, box.h * 1.6f), 0.45f, theme.Ink(0.025f), 0);
  }
  c.PopClip();
  c.StrokeRect(box, theme.Ink(0.10f), 1.5f * s, theme.Round(12 * s));
  if (name.empty()) return;
  const std::string initial = name.substr(0, 1);
  const float iw = c.MeasureText(theme.fontBold, initialPx, initial);
  const float capMid = box.y + box.h * 0.42f;
  c.DrawTextBaseline(theme.fontBold, initialPx, Vec2(box.Center().x - iw * 0.5f, capMid + c.Fonts().CapHeight(theme.fontBold, initialPx) * 0.5f),
                     theme.accent.WithAlpha(0.22f), initial);
}

// Shortens text from the middle ("C:\Users\...\Library") until it fits `maxWidth` pixels.
std::string FitText(render::Canvas& c, render::FontId font, float px, const std::string& text, float maxWidth) {
  if (c.MeasureText(font, px, text) <= maxWidth) return text;
  std::string head = text.substr(0, text.size() / 2);
  std::string tail = text.substr(text.size() / 2);
  std::string out;
  while (!head.empty() && !tail.empty()) {
    // Trim whole UTF-8 characters so a multi-byte sequence is never cut in half.
    do head.pop_back();
    while (!head.empty() && (static_cast<unsigned char>(head.back()) & 0xC0) == 0x80);
    do tail.erase(tail.begin());
    while (!tail.empty() && (static_cast<unsigned char>(tail.front()) & 0xC0) == 0x80);
    out = head + "\xE2\x80\xA6" + tail;  // U+2026 ellipsis
    if (c.MeasureText(font, px, out) <= maxWidth) return out;
  }
  return out;
}

}  // namespace ssx::launcher::detail
