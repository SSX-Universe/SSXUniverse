#include "screen_common.h"

#include <algorithm>

namespace ssx::launcher::detail {

ScreenFrame MakeFrame(ui::Context& ui, render::Canvas& canvas) {
  const float s = ui.Scale();
  return ScreenFrame{ui, canvas, s, ui.ScreenSize().x / s, ui.ScreenSize().y / s};
}

void DrawBackground(const ScreenFrame& f) {
  f.canvas.FillRectGradientV(Rect(0, 0, f.W * f.s, f.H * f.s), Color::Hex(0x0A1626), Color::Hex(0x10375A));
  // Two faint slope-like bands; stand-ins until key art exists.
  f.canvas.FillRotatedRect(Vec2(f.W * 0.65f * f.s, f.H * 0.52f * f.s), Vec2(f.W * 1.8f * f.s, 300 * f.s), -0.38f,
                           Color(1, 1, 1, 0.03f));
  f.canvas.FillRotatedRect(Vec2(f.W * 0.75f * f.s, f.H * 0.86f * f.s), Vec2(f.W * 1.8f * f.s, 140 * f.s), -0.38f,
                           Color(1, 1, 1, 0.025f));
}

void DrawSideBar(const ScreenFrame& f) {
  f.canvas.FillRect(f.R(0, 0, kBarWidth, f.H), Color(0, 0, 0, 0.38f));
  f.canvas.FillRect(f.R(kBarWidth - 1.5f, 0, 1.5f, f.H), Color(1, 1, 1, 0.08f));
}

void DrawSideBarDivider(const ScreenFrame& f, float y) {
  f.canvas.FillRect(f.R(kBarPad + 8, y, kBarWidth - 2 * kBarPad - 16, 1.5f), Color(1, 1, 1, 0.12f));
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

  c.FillRect(rect, Color(1, 1, 1, (0.03f + 0.07f * sel + 0.06f * hot) * availability), 10 * s);
  c.FillRect(f.R(kBarPad, y + 16, 6, kRowHeight - 32), theme.accent.MulAlpha(sel), 3 * s);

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
    const Color color = Color::Lerp(theme.textDim, theme.textPrimary, std::max(sel, hot * 0.8f)).MulAlpha(availability);
    const float px = 38 * s;
    c.DrawTextBaseline(theme.fontSemiBold, px, Vec2(rect.x + 28 * s, f.CapBaseline(theme.fontSemiBold, px, rect.Center().y)),
                       color, text);
  }

  if (ia.focused && f.ui.UsingNav()) c.StrokeRect(rect, theme.accent, 2 * s, 10 * s);
  return ia;
}

ui::Interaction IconButtonPlate(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect, float* hot) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const ui::Interaction ia = f.ui.Interact(id, rect);
  *hot = f.ui.Animate(id ^ 0x9E3779B9u, ia.focused ? 1.0f : 0.0f);
  c.FillRect(rect, Color(1, 1, 1, 0.06f + 0.14f * *hot), 14 * s);
  if (ia.focused && f.ui.UsingNav()) c.StrokeRect(rect, theme.accent, 2 * s, 14 * s);
  return ia;
}

bool CloseButton(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect) {
  float hot = 0.0f;
  const ui::Interaction ia = IconButtonPlate(f, theme, id, rect, &hot);
  const float s = f.s;
  const Vec2 ctr = rect.Center();
  f.canvas.DrawLine(ctr + Vec2(-10 * s, -10 * s), ctr + Vec2(10 * s, 10 * s), 4 * s, IconColor(hot));
  f.canvas.DrawLine(ctr + Vec2(-10 * s, 10 * s), ctr + Vec2(10 * s, -10 * s), 4 * s, IconColor(hot));
  return ia.clicked;
}

void DrawNote(const ScreenFrame& f, const ui::Theme& theme, float x, float y, std::string_view text) {
  const float px = 26 * f.s;
  f.canvas.DrawTextBaseline(theme.fontRegular, px, Vec2(x * f.s, f.CapBaseline(theme.fontRegular, px, y * f.s)),
                            theme.textDim, text);
}

}  // namespace ssx::launcher::detail
