#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::ui {
namespace {

// Virtual units (scaled by Context::Scale()).
constexpr float kLabelPx = 34.0f;
constexpr float kLabelRoom = 0.62f;  // of a row, at most
constexpr float kValuePx = 32.0f;
constexpr float kPad = 28.0f;
constexpr float kRadius = 10.0f;

float CapBaseline(render::Canvas& c, render::FontId font, float px, float centerY) {
  return centerY + c.Fonts().CapHeight(font, px) * 0.5f;
}

struct RowState {
  Interaction ia;
  float hot = 0.0f;
};

// Background, focus ring and label shared by every row type.
RowState RowBegin(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row,
                  std::string_view label, InteractFlags flags, bool enabled, float taken = 0.0f) {  // `taken`: of the row, by what stands at its right
  RowState st;
  if (enabled) st.ia = ctx.Interact(id, row, flags);
  st.hot = ctx.Animate(id ^ 0x5BD1E995u, st.ia.focused ? 1.0f : 0.0f);
  const float s = ctx.Scale();
  const float dim = enabled ? 1.0f : 0.45f;

  c.FillRect(row, theme.RowFill(theme.Ink((0.04f + 0.07f * st.hot) * dim), st.hot), theme.Round(kRadius * s));
  if (st.ia.focused && ctx.UsingNav() && !theme.FillsFocus()) c.StrokeRect(row, theme.accent, 2 * s, theme.Round(kRadius * s));

  const Color text = theme.OnRow(Color::Lerp(theme.textDim, theme.textPrimary, 0.55f + 0.45f * st.hot).MulAlpha(dim), st.hot);
  float px = kLabelPx * s;
  const float room = std::min(row.w * kLabelRoom, taken > 0.0f ? row.w - taken - kPad * s : row.w);
  if (const float w = c.MeasureText(theme.fontSemiBold, px, label); w > room) px *= room / w;
  c.DrawTextBaseline(theme.fontSemiBold, px, Vec2(row.x + kPad * s, CapBaseline(c, theme.fontSemiBold, px, row.Center().y)),
                     text, label);
  return st;
}

void DrawTextRight(render::Canvas& c, render::FontId font, float px, float right, float centerY, Color col,
                   std::string_view text) {
  const float w = c.MeasureText(font, px, text);
  c.DrawTextBaseline(font, px, Vec2(right - w, CapBaseline(c, font, px, centerY)), col, text);
}

void DrawTextCentered(render::Canvas& c, render::FontId font, float px, float centerX, float centerY, Color col,
                      std::string_view text, float room = 0.0f) {
  float w = c.MeasureText(font, px, text);
  if (room > 0.0f && w > room) {  // shrunk to fit
    px *= room / w;
    w = c.MeasureText(font, px, text);
  }
  c.DrawTextBaseline(font, px, Vec2(centerX - w * 0.5f, CapBaseline(c, font, px, centerY)), col, text);
}

// `pointLeft` chooses the direction the chevron points.
void DrawChevron(render::Canvas& c, Vec2 center, float h, bool pointLeft, Color col, float thickness) {
  const float dir = pointLeft ? -1.0f : 1.0f;
  const Vec2 tip = center + Vec2(dir * h, 0);
  c.DrawLine(tip, center + Vec2(-dir * h, -2 * h), thickness, col);
  c.DrawLine(tip, center + Vec2(-dir * h, 2 * h), thickness, col);
}

}  // namespace

bool ScrollBar(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& track, int& first, int visible,
               int total) {
  const int maxFirst = total - visible;
  if (maxFirst <= 0 || track.h <= 0.0f) return false;
  const float s = ctx.Scale();
  const int old = first;
  first = std::clamp(first, 0, maxFirst);

  // Thumb length shows how much is in view, never shorter than something easy to grab.
  const float thumbH = std::max(track.h * static_cast<float>(visible) / static_cast<float>(total), 36 * s);
  const float travel = track.h - thumbH;
  const Rect hit(track.x - 10 * s, track.y, track.w + 20 * s, track.h);  // wider than it looks
  const Interaction ia = ctx.Interact(id, hit, InteractFlags::NoFocus);
  const InputFrame& in = ctx.Input();
  if (ia.hovered && in.mousePressed) ctx.BeginDrag(id);
  if (ctx.IsDragging(id) && travel > 0.0f) {
    // The thumb's centre follows the pointer.
    const float t = std::clamp((in.mousePos.y - track.y - thumbH * 0.5f) / travel, 0.0f, 1.0f);
    first = static_cast<int>(std::lround(t * static_cast<float>(maxFirst)));
  }

  const float hot = ctx.Animate(id ^ 0x27D4EB2Fu, ia.hovered || ctx.IsDragging(id) ? 1.0f : 0.0f);
  const float y = track.y + travel * static_cast<float>(first) / static_cast<float>(maxFirst);
  c.FillRect(track, theme.Ink(0.06f), theme.Round(track.w * 0.5f));
  c.FillRect(Rect(track.x, y, track.w, thumbH), Color::Lerp(theme.Ink(0.35f), theme.accent, hot), theme.Round(track.w * 0.5f));
  return first != old;
}

bool ToggleRow(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
               bool& value) {
  const RowState st = RowBegin(ctx, c, theme, id, row, label, InteractFlags::CaptureHorizontal, true);
  const bool old = value;
  if (st.ia.clicked) value = !value;
  if (st.ia.navLeft) value = false;
  if (st.ia.navRight) value = true;

  const float s = ctx.Scale();
  const float on = ctx.Animate(id ^ 0x27D4EB2Fu, value ? 1.0f : 0.0f);
  const Rect pill(row.Right() - kPad * s - 88 * s, row.Center().y - 20 * s, 88 * s, 40 * s);
  c.FillRect(pill, theme.OnRow(Color::Lerp(theme.Ink(0.18f), theme.accent, on), st.hot), 20 * s);
  const Color knob = theme.FillsFocus() ? Color::Lerp(Color(1, 1, 1, 1), theme.focusFill, st.hot * on) : Color(1, 1, 1, 1);
  c.FillCircle(Vec2(pill.x + 20 * s + on * (pill.w - 40 * s), pill.Center().y), 15 * s, knob);
  DrawTextRight(c, theme.fontSemiBold, kValuePx * s * 0.85f, pill.x - 18 * s, row.Center().y,
                theme.OnRow(theme.textDim, st.hot), value ? "ON" : "OFF");
  return value != old;
}

bool SliderRow(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
               int& value, int minValue, int maxValue, int step, std::string_view suffix) {
  const RowState st = RowBegin(ctx, c, theme, id, row, label, InteractFlags::CaptureHorizontal, true);
  const float s = ctx.Scale();
  const float trackRight = row.Right() - kPad * s - 100 * s;
  // In a narrow row the track is what gives way to the label, and to the knob beside it.
  const float labelEnd = row.x + 2 * kPad * s + std::min(c.MeasureText(theme.fontSemiBold, kLabelPx * s, label), row.w * kLabelRoom);
  const float trackW = std::clamp(trackRight - labelEnd, 60 * s, 340 * s);
  const float trackLeft = trackRight - trackW;
  const Rect hit(trackLeft - 16 * s, row.y, trackW + 32 * s, row.h);

  const int old = value;
  if (st.ia.navLeft) value -= step;
  if (st.ia.navRight) value += step;

  const InputFrame& in = ctx.Input();
  if (st.ia.hovered && in.mousePressed && hit.Contains(in.mousePos)) ctx.BeginDrag(id);
  if (ctx.IsDragging(id) && maxValue > minValue) {
    const float t = std::clamp((in.mousePos.x - trackLeft) / trackW, 0.0f, 1.0f);
    const float steps = std::round(t * static_cast<float>(maxValue - minValue) / static_cast<float>(step));
    value = minValue + static_cast<int>(steps) * step;
  }
  value = std::clamp(value, minValue, maxValue);

  const float frac = maxValue > minValue ? static_cast<float>(value - minValue) / static_cast<float>(maxValue - minValue) : 0.0f;
  const Rect track(trackLeft, row.Center().y - 4 * s, trackW, 8 * s);
  c.FillRect(track, theme.OnRow(theme.Ink(0.18f), st.hot), 4 * s);
  c.FillRect(Rect(track.x, track.y, track.w * frac, track.h), theme.OnRow(theme.accent, st.hot), 4 * s);
  c.FillCircle(Vec2(trackLeft + trackW * frac, row.Center().y), (11 + 3 * st.hot) * s, Color(1, 1, 1, 1));

  DrawTextRight(c, theme.fontSemiBold, kValuePx * s, row.Right() - kPad * s, row.Center().y,
                theme.OnRow(theme.textPrimary, st.hot), std::format("{}{}", value, suffix));
  return value != old;
}

bool OptionRow(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
               int& index, const std::vector<std::string>& options, bool enabled) {
  constexpr float kChoice = 360;  // how wide the choice and its arrows are
  const RowState st = RowBegin(ctx, c, theme, id, row, label, InteractFlags::CaptureHorizontal, enabled, (kPad + kChoice + 12) * ctx.Scale());
  const int n = static_cast<int>(options.size());
  if (n == 0) return false;
  index = std::clamp(index, 0, n - 1);

  const float s = ctx.Scale();
  const float areaRight = row.Right() - kPad * s;
  const float areaW = kChoice * s;
  const float areaLeft = areaRight - areaW;
  const float centerX = areaLeft + areaW * 0.5f;

  const int old = index;
  if (enabled) {
    if (st.ia.navLeft) index = (index + n - 1) % n;
    if (st.ia.navRight) index = (index + 1) % n;
    if (st.ia.clicked) {
      const bool fromMouse = !ctx.Input().navAccept;
      const bool leftHalf = ctx.Input().mousePos.x < centerX;
      index = (fromMouse && leftHalf) ? (index + n - 1) % n : (index + 1) % n;
    }
  }

  const float dim = enabled ? 1.0f : 0.45f;
  const Color chevron = theme.OnRow(Color::Lerp(theme.textDim, theme.accent, st.hot).MulAlpha(dim), st.hot);
  DrawChevron(c, Vec2(areaLeft + 10 * s, row.Center().y), 6 * s, true, chevron, 3 * s);
  DrawChevron(c, Vec2(areaRight - 10 * s, row.Center().y), 6 * s, false, chevron, 3 * s);
  DrawTextCentered(c, theme.fontSemiBold, kValuePx * s, centerX, row.Center().y, theme.OnRow(theme.textPrimary.MulAlpha(dim), st.hot),
                   options[static_cast<size_t>(index)], areaW - 56 * s);
  return index != old;
}

bool DropDownRow(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
                 std::string_view value, bool open) {
  const RowState st = RowBegin(ctx, c, theme, id, row, label, InteractFlags::None, true);
  const float s = ctx.Scale();
  if (open) c.StrokeRect(row, theme.accent, 2 * s, theme.Round(10 * s));
  const Vec2 tip(row.Right() - (kPad + 10) * s, row.Center().y + 5 * s);
  const Color line = theme.OnRow(Color::Lerp(theme.textDim, theme.accent, open ? 1.0f : st.hot), st.hot);
  c.DrawLine(tip + Vec2(-9 * s, -9 * s), tip, 3 * s, line);
  c.DrawLine(tip, tip + Vec2(9 * s, -9 * s), 3 * s, line);
  DrawTextRight(c, theme.fontSemiBold, kValuePx * s, tip.x - 28 * s, row.Center().y, theme.OnRow(theme.textPrimary, st.hot), value);
  return st.ia.clicked;
}

void DrawSignal(render::Canvas& c, Vec2 at, float px, int left, const Color& empty, float alpha) {
  const float bar = px * 0.16f;
  const Color lit = left >= 3 ? Color(0.35f, 0.85f, 0.45f, 1.0f) : left == 1 ? Color(1.0f, 0.25f, 0.2f, 1.0f) : Color(1.0f, 0.75f, 0.1f, 1.0f);
  for (int i = 0; i < 3; ++i) {
    const float tall = px * (0.28f + 0.22f * static_cast<float>(i));
    const Rect rect(at.x + static_cast<float>(i) * bar * 1.5f, at.y - tall, bar, tall);
    c.FillRect(Rect(rect.x + px * 0.05f, rect.y + px * 0.05f, rect.w, rect.h), Color(0, 0, 0, 0.6f * alpha));
    c.FillRect(rect, (i < left ? lit : empty).MulAlpha(alpha));
  }
}

bool ButtonRow(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
               std::string_view hint) {
  const RowState st = RowBegin(ctx, c, theme, id, row, label, InteractFlags::None, true);
  if (!hint.empty()) {
    // What doesn't fit beside the label is smaller, then cut off at the end.
    const float s = ctx.Scale();
    constexpr float kSmallest = 0.72f;
    float px = kValuePx * s * 0.85f;
    const float labelWidth = std::min(c.MeasureText(theme.fontSemiBold, kLabelPx * s, label), row.w * kLabelRoom);
    const float room = std::max(row.w - labelWidth - 3 * kPad * s, 0.0f);
    std::string text(hint);
    if (const float w = c.MeasureText(theme.fontSemiBold, px, text); w > room) px *= std::max(room / w, kSmallest);
    while (!text.empty() && c.MeasureText(theme.fontSemiBold, px, text) > room + 1.0f) {
      const std::string_view dots = "\xE2\x80\xA6";  // an ellipsis
      if (text.ends_with(dots)) text.resize(text.size() - dots.size());
      while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
      if (!text.empty()) text.pop_back();
      while (text.ends_with(' ')) text.pop_back();
      if (!text.empty()) text += dots;
    }
    DrawTextRight(c, theme.fontSemiBold, px, row.Right() - kPad * s, row.Center().y,
                  theme.OnRow(Color::Lerp(theme.textDim, theme.accent, st.hot), st.hot), text);
  }
  return st.ia.clicked;
}

bool Button(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& rect, std::string_view label,
            bool primary) {
  const Interaction ia = ctx.Interact(id, rect);
  const float hot = ctx.Animate(id ^ 0x2545F491u, ia.focused ? 1.0f : 0.0f);
  const float s = ctx.Scale();
  const float radius = theme.Round(12 * s);
  Color text = theme.textPrimary;
  if (primary) {
    c.FillRect(rect, Color::Lerp(theme.accent, Color(1, 1, 1, 1), 0.18f * hot), radius);
    text = theme.accentText;
  } else {
    c.FillRect(rect, theme.Ink(0.08f + 0.10f * hot), radius);
  }
  if (ia.focused && ctx.UsingNav()) c.StrokeRect(rect.Inflated(5 * s), theme.Ink(0.9f), 2 * s, theme.Round(17 * s));
  DrawTextCentered(c, theme.fontBold, 36 * s, rect.Center().x, rect.Center().y, text, label, rect.w - 24 * s);
  return ia.clicked;
}

namespace {

size_t CountCodepoints(std::string_view s) {
  size_t n = 0;
  for (char c : s) {
    if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++n;
  }
  return n;
}

void PopCodepoint(std::string& s) {
  while (!s.empty()) {
    const bool continuation = (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80;
    s.pop_back();
    if (!continuation) break;
  }
}

void StopEditing(Context& ctx, WidgetId& editing) {
  editing = kNoWidget;
  ctx.SetKeyCapture(false);
  ctx.SetTextInput(false);
}

}  // namespace

bool TextField(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& rect, std::string& text,
               std::string_view placeholder, size_t maxChars, WidgetId& editing) {
  const Interaction ia = ctx.Interact(id, rect);
  const std::string before = text;
  bool isEditing = editing == id;

  if (isEditing) {
    const InputFrame& raw = ctx.RawInput();
    // Append typed characters, dropping control characters and anything over the limit.
    size_t count = CountCodepoints(text);
    for (size_t i = 0; i < raw.text.size();) {
      size_t len = 1;
      const unsigned char lead = static_cast<unsigned char>(raw.text[i]);
      if (lead >= 0xF0) len = 4;
      else if (lead >= 0xE0) len = 3;
      else if (lead >= 0xC0) len = 2;
      len = std::min(len, raw.text.size() - i);
      const bool printable = lead >= 0x20 && lead != 0x7F;
      if (printable && count < maxChars) {
        text.append(raw.text, i, len);
        ++count;
      }
      i += len;
    }
    for (int b = 0; b < raw.backspaces; ++b) PopCodepoint(text);

    const bool finish = raw.keyPressed == platform::Key::Enter || raw.keyPressed == platform::Key::Escape ||
                        (raw.navCancel && raw.keyPressed == platform::Key::Unknown) ||  // gamepad Back
                        (raw.navAccept && raw.keyPressed == platform::Key::Unknown) ||  // gamepad confirm
                        (raw.mousePressed && !rect.Contains(raw.mousePos));
    if (finish) {
      StopEditing(ctx, editing);
      isEditing = false;
    }
  } else if (ia.clicked && editing == kNoWidget) {
    editing = id;
    isEditing = true;
    ctx.SetKeyCapture(true);
    ctx.SetTextInput(true);
  }

  const float s = ctx.Scale();
  const float hot = ctx.Animate(id ^ 0x6C8E9CF5u, (ia.focused || isEditing) ? 1.0f : 0.0f);
  const float radius = theme.Round(12 * s);
  // A field is darker than its surroundings; with dark ink on a light style, lighter.
  const bool light = theme.ink.r + theme.ink.g + theme.ink.b < 1.5f;
  c.FillRect(rect, light ? Color(1, 1, 1, 0.45f + 0.20f * hot) : Color(0, 0, 0, 0.35f + 0.10f * hot), radius);
  c.StrokeRect(rect, isEditing ? theme.accent : theme.Ink(0.15f + 0.20f * hot), isEditing ? 2.5f * s : 1.5f * s, radius);
  if (ia.focused && ctx.UsingNav() && !isEditing) c.StrokeRect(rect.Inflated(5 * s), theme.accent, 2 * s, theme.Round(17 * s));

  const float px = 34 * s;
  const float padX = 22 * s;
  const float baseline = rect.Center().y + c.Fonts().CapHeight(theme.fontSemiBold, px) * 0.5f;
  c.PushClip(rect.Inflated(-2 * s));
  float textW = 0.0f;
  if (text.empty() && !isEditing) {
    c.DrawTextBaseline(theme.fontSemiBold, px, Vec2(rect.x + padX, baseline), theme.textDim.MulAlpha(0.7f), placeholder);
  } else {
    // Keep the end of long text (where the caret is) in view.
    textW = c.MeasureText(theme.fontSemiBold, px, text);
    const float room = rect.w - 2 * padX - 4 * s;
    const float x = rect.x + padX - std::max(0.0f, textW - room);
    c.DrawTextBaseline(theme.fontSemiBold, px, Vec2(x, baseline), theme.textPrimary, text);
    textW = std::min(textW, room);
  }
  if (isEditing && std::fmod(ctx.Time(), 1.0) < 0.6) {  // blinking caret
    const float capH = c.Fonts().CapHeight(theme.fontSemiBold, px);
    c.FillRect(Rect(rect.x + padX + textW + 2 * s, baseline - capH - 4 * s, 3 * s, capH + 10 * s), theme.accent);
  }
  c.PopClip();
  return text != before;
}

void InfoRow(Context& ctx, render::Canvas& c, const Theme& theme, const Rect& row, std::string_view label,
             std::string_view value) {
  const float s = ctx.Scale();
  c.FillRect(row, theme.Ink(0.025f), theme.Round(kRadius * s));
  const float px = kLabelPx * s;
  c.DrawTextBaseline(theme.fontSemiBold, px, Vec2(row.x + kPad * s, CapBaseline(c, theme.fontSemiBold, px, row.Center().y)),
                     theme.textDim, label);
  DrawTextRight(c, theme.fontSemiBold, kValuePx * s * 0.9f, row.Right() - kPad * s, row.Center().y, theme.textPrimary, value);
}

bool KeyBindRow(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
                platform::Key& key, WidgetId& capturing, bool mouse) {
  const RowState st = RowBegin(ctx, c, theme, id, row, label, InteractFlags::None, true);
  bool changed = false;

  if (capturing == id) {
    const InputFrame& raw = ctx.RawInput();
    const bool cancel = raw.keyPressed == platform::Key::Escape ||
                        (raw.navCancel && raw.keyPressed == platform::Key::Unknown) ||  // gamepad Back
                        (raw.mousePressed && !(mouse && raw.mouseKey != platform::Key::Unknown) && !row.Contains(raw.mousePos));
    const platform::Key pressed = raw.keyPressed != platform::Key::Unknown || !mouse ? raw.keyPressed : raw.mouseKey;
    if (cancel) {
      capturing = kNoWidget;
      ctx.SetKeyCapture(false);
    } else if (pressed != platform::Key::Unknown) {
      changed = pressed != key;
      key = pressed;
      capturing = kNoWidget;
      ctx.SetKeyCapture(false);
    }
  } else if (st.ia.clicked && capturing == kNoWidget) {
    capturing = id;
    ctx.SetKeyCapture(true, mouse);
  }

  const float s = ctx.Scale();
  const bool listening = capturing == id;
  const std::string_view text = listening ? std::string_view(mouse ? "Press a key or mouse button" : "Press a key") : std::string_view(platform::KeyLabel(key));
  const float px = kValuePx * s * 0.9f;
  const float w = std::max(170 * s, c.MeasureText(theme.fontSemiBold, px, text) + 40 * s);
  const float h = std::min(44 * s, row.h - 6 * s);
  const Rect pill(row.Right() - kPad * s - w, row.Center().y - h * 0.5f, w, h);
  if (listening) {
    c.FillRect(pill, theme.OnRow(theme.accent.WithAlpha(0.18f), st.hot), theme.Round(10 * s));
    c.StrokeRect(pill, theme.OnRow(theme.accent, st.hot), 2 * s, theme.Round(10 * s));
  } else {
    c.FillRect(pill, theme.OnRow(theme.Ink(0.10f + 0.06f * st.hot), st.hot), theme.Round(10 * s));
  }
  DrawTextCentered(c, theme.fontSemiBold, px, pill.Center().x, pill.Center().y, theme.OnRow(listening ? theme.accent : theme.textPrimary, st.hot),
                   text);
  return changed;
}

bool PadBindRow(Context& ctx, render::Canvas& c, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
                platform::PadInput& input, WidgetId& capturing, std::string_view name, float pictureWidth,
                const std::function<void(const Rect&)>& picture) {
  const RowState st = RowBegin(ctx, c, theme, id, row, label, InteractFlags::None, true);
  bool changed = false;
  if (capturing == id) {
    const InputFrame& raw = ctx.RawInput();
    const bool cancel = raw.keyPressed == platform::Key::Escape || (raw.mousePressed && !row.Contains(raw.mousePos));
    if (!cancel && raw.padPressed != platform::PadInput::Unknown) {
      changed = raw.padPressed != input;
      input = raw.padPressed;
    }
    if (cancel || raw.padPressed != platform::PadInput::Unknown) {
      capturing = kNoWidget;
      ctx.SetKeyCapture(false);
    }
  } else if (st.ia.clicked && capturing == kNoWidget) {
    capturing = id;
    ctx.SetKeyCapture(true);
  }

  const float s = ctx.Scale();
  const bool listening = capturing == id;
  const std::string_view text = listening ? std::string_view("Press a button") : name;
  float px = kValuePx * s * 0.9f;
  const float h = std::min(44 * s, row.h - 6 * s);
  const float before = listening || !picture ? 0.0f : pictureWidth * s + 10 * s;
  const float most = row.w * (1.0f - kLabelRoom) - kPad * s;
  float textWidth = c.MeasureText(theme.fontSemiBold, px, text);
  if (const float room = most - before - 32 * s; textWidth > room && room > 0.0f) {
    px *= room / textWidth;
    textWidth = room;
  }
  const float w = std::min(std::max(150 * s, before + textWidth + 32 * s), most);
  const Rect pill(row.Right() - kPad * s - w, row.Center().y - h * 0.5f, w, h);
  if (listening) {
    c.FillRect(pill, theme.OnRow(theme.accent.WithAlpha(0.18f), st.hot), theme.Round(10 * s));
    c.StrokeRect(pill, theme.OnRow(theme.accent, st.hot), 2 * s, theme.Round(10 * s));
  } else {
    c.FillRect(pill, theme.OnRow(theme.Ink(0.10f + 0.06f * st.hot), st.hot), theme.Round(10 * s));
  }
  const float x = pill.Center().x - (before + textWidth) * 0.5f;
  if (before > 0.0f) {
    const float size = std::min(34 * s, h - 4 * s);
    picture(Rect(x, pill.Center().y - size * 0.5f, pictureWidth * s, size));
  }
  c.DrawTextBaseline(theme.fontSemiBold, px, Vec2(x + before, CapBaseline(c, theme.fontSemiBold, px, pill.Center().y)),
                     theme.OnRow(listening ? theme.accent : theme.textPrimary, st.hot), text);
  return changed;
}

}  // namespace ssx::ui
