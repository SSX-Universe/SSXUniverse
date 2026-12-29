#include "ssx/launcher/paint_screen.h"

#include "paint_icons.h"
#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <utility>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kTools = 372.0f;  // the column on the left
constexpr float kGap = 8.0f;
constexpr float kTop = 168.0f;
constexpr float kBottom = 84.0f;  // for what the buttons do
constexpr float kColumn = 640.0f;  // how high the tools are with three layers in sight
constexpr float kShapeRow = 50.0f;  // one more of them, for what has a shape
constexpr float kLayerRow = 46.0f;
constexpr float kPanel = 440.0f, kPanelHeight = 658.0f;  // where a colour is picked
constexpr float kHandle = 16.0f, kTurnAway = 44.0f;  // how near a handle is taken, and how far over the box the one that turns it is
constexpr float kMostZoom = 16.0f;
constexpr float kPenSpeed = 0.55f;  // of the view's height, a second
constexpr float kWidest = 0.35f;    // a brush of 100, of the picture's longer side

constexpr int kSwatches = 14;
constexpr u32 kPalette[kSwatches] = {0xFFFFFF, 0xB4B4B4, 0x646464, 0x141414, 0x8A4B22, 0xE8B58C, 0xF7E43C, 0xE02424, 0xF58A1E, 0x3FB93F, 0x1FA8A0, 0x2D6BE0, 0x7A3FD0, 0xF06AB4};

Color OfHue(float hue, float strength, float light) {
  const auto channel = [&](float n) {
    const float k = std::fmod(n + hue / 60.0f, 6.0f);
    return light - light * strength * std::clamp(std::min(k, 4.0f - k), 0.0f, 1.0f);
  };
  return Color(channel(5.0f), channel(3.0f), channel(1.0f), 1.0f);
}

Vec2 Turned(Vec2 p, float degrees) {
  const float a = degrees * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
  return {p.x * c - p.y * s, p.x * s + p.y * c};
}

float Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

// The box Transform shows, in the picture's pixels as they are shown.
struct Box {
  Vec2 middle, half;  // half: before it is turned; less than nothing where it is the other way round
  float degrees = 0.0f;
  Vec2 At(Vec2 side) const { return middle + Turned({side.x * half.x, side.y * half.y}, degrees); }
  Vec2 Handle(float away) const { return middle + Turned({0.0f, -std::abs(half.y) - away}, degrees); }
  // The one that turns it: over it, or in it where that is out of sight.
  Vec2 Turn(float away, const Rect& seen) const { return seen.Contains(Handle(away)) ? Handle(away) : Handle(-away); }
};

Box BoxOf(const PaintSheet::Area& content, const PaintSheet::Placement& placed) {
  const std::array<Vec2, 4> at = PaintSheet::Corners(content, placed);
  return {{(at[0].x + at[2].x) * 0.5f * placed.stretch, (at[0].y + at[2].y) * 0.5f}, {static_cast<float>(content.width) * placed.wide * placed.stretch * 0.5f, static_cast<float>(content.height) * placed.high * 0.5f}, placed.degrees};
}

ui::WidgetId Id(const char* name, int index = 0) { return ui::HashId(name, index); }

using detail::PaintIcon;

std::string LayerName(const PaintSheet::Layer& layer) { return layer.number == 0 ? "Background" : std::format("Layer {}", layer.number); }

}  // namespace

// Buttons with a picture on them, and what the one that is pointed at or has the focus does, in words.
struct PaintScreen::Names {
  const detail::ScreenFrame& f;
  const ui::Theme& theme;
  Rect at = {};
  std::string name = {};

  // `chosen`: it is filled. `able`: whether pressing it does anything just now; it takes the focus either way.
  bool Button(ui::WidgetId id, const Rect& rect, PaintIcon icon, const char* what, const char* key = "", bool chosen = false, bool able = true) {
    ui::Context& ui = f.ui;
    const ui::Interaction ia = ui.Interact(id, rect);
    const bool pointed = ia.hovered || (ia.focused && ui.UsingNav());
    const float hot = ui.Animate(id ^ 0x2545F491u, pointed ? 1.0f : 0.0f), radius = theme.Round(12 * f.s);
    if (chosen) f.canvas.FillRect(rect, Color::Lerp(theme.accent, Color(1, 1, 1, 1), 0.18f * hot), radius);
    else f.canvas.FillRect(rect, theme.Ink(0.08f + (able ? 0.10f : 0.03f) * hot), radius);
    if (ia.focused && ui.UsingNav()) f.canvas.StrokeRect(rect.Inflated(3 * f.s), theme.Ink(0.9f), 2 * f.s, theme.Round(15 * f.s));
    const Color ink = chosen ? theme.accentText : theme.textPrimary;
    detail::DrawPaintIcon(f.canvas, icon, rect.Center(), std::min({rect.h * 0.58f, rect.w * 0.7f, 34 * f.s}), able ? ink.WithAlpha(1.0f) : Color::Lerp(theme.panel, ink, 0.35f).WithAlpha(1.0f));
    if (pointed) at = rect, name = *key && !ui.UsingNav() ? std::format("{} ({})", what, key) : what;
    return ia.clicked && able;
  }

  void Draw() const {
    if (name.empty()) return;
    const float s = f.s, px = 24 * s, w = f.canvas.MeasureText(theme.fontSemiBold, px, name) + 28 * s, h = 42 * s;
    const float x = std::clamp(at.Center().x - w * 0.5f, 12 * s, f.W * s - w - 12 * s);
    const Rect plate(x, at.Bottom() + 9 * s + h > f.H * s ? at.y - 9 * s - h : at.Bottom() + 9 * s, w, h);
    f.canvas.FillRect(plate, theme.panel.WithAlpha(1.0f), theme.Round(8 * s));
    f.canvas.StrokeRect(plate, theme.Ink(0.35f), 1.5f * s, theme.Round(8 * s));
    f.canvas.DrawTextBaseline(theme.fontSemiBold, px, Vec2(plate.x + 14 * s, f.CapBaseline(theme.fontSemiBold, px, plate.Center().y)), theme.textPrimary, name);
  }
};

struct PaintScreen::View {
  Rect area;     // pixels of the screen
  Rect picture;  // where all of it would be, which may be larger
  Vec2 size;     // of the picture, in its own pixels
  Vec2 ToPicture(Vec2 p) const { return {(p.x - picture.x) / picture.w * size.x, (p.y - picture.y) / picture.h * size.y}; }
};

ui::WidgetId PaintScreen::ToolId(Tool tool) { return Id("paint_tool", static_cast<int>(tool)); }
ui::WidgetId PaintScreen::PictureId() { return ui::HashId("paint_picture"); }
ui::WidgetId PaintScreen::OpenId() { return ui::HashId("paint_open"); }
ui::WidgetId PaintScreen::SaveId() { return ui::HashId("paint_save"); }
ui::WidgetId PaintScreen::ColourId() { return ui::HashId("paint_colour"); }
ui::WidgetId PaintScreen::LayerId(int index) { return ui::HashId("paint_layer", index); }

void PaintScreen::Open() {
  tool_ = back_ = Tool::Brush;
  hold_ = Hold::None;
  zoom_ = 1.0f, middle_ = penAt_ = {0.5f, 0.5f};
  focusFirst_ = true;
  pen_ = penNew_ = penDown_ = colours_ = false;
  layerScroll_ = 0, activeSeen_ = -1;
}

PaintSheet::Rgb PaintScreen::Colour() const {
  const Color c = OfHue(static_cast<float>(hue_), static_cast<float>(strength_) / 100.0f, static_cast<float>(light_) / 100.0f);
  const auto channel = [](float v) { return static_cast<u8>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
  return {channel(c.r), channel(c.g), channel(c.b)};
}

void PaintScreen::SetColour(const PaintSheet::Rgb& colour) {
  const float r = static_cast<float>(colour.r) / 255.0f, g = static_cast<float>(colour.g) / 255.0f, b = static_cast<float>(colour.b) / 255.0f;
  const float most = std::max({r, g, b}), span = most - std::min({r, g, b});
  light_ = static_cast<int>(std::lround(most * 100.0f));
  strength_ = most > 0.0f ? static_cast<int>(std::lround(span / most * 100.0f)) : 0;
  if (span <= 0.0f) return;  // a grey has no hue: the last one stays
  const float hue = most == r ? (g - b) / span : most == g ? 2.0f + (b - r) / span : 4.0f + (r - g) / span;
  hue_ = static_cast<int>(std::lround(hue * 60.0f + 360.0f)) % 360;
}

// A row whose track shows what each place on it gives.
bool PaintScreen::ShadeRow(ui::Context& ui, render::Canvas& canvas, ui::WidgetId id, const Rect& rect, const char* label, int& value, int most, int step, int stops, Color (*at)(const PaintScreen&, float)) {
  const float s = ui.Scale();
  const ui::Interaction ia = ui.Interact(id, rect, ui::InteractFlags::CaptureHorizontal);
  const float hot = ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
  canvas.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + 0.05f * hot), hot), theme_.Round(10 * s));
  if (ia.focused && ui.UsingNav() && !theme_.FillsFocus()) canvas.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
  float px = 24 * s;
  if (const float w = canvas.MeasureText(theme_.fontSemiBold, px, label); w > 116 * s) px *= 116 * s / w;
  canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(rect.x + 14 * s, rect.Center().y + canvas.Fonts().CapHeight(theme_.fontSemiBold, px) * 0.5f), theme_.OnRow(theme_.textPrimary, hot), label);
  const Rect track(rect.x + 142 * s, rect.Center().y - 10 * s, rect.w - 166 * s, 20 * s);
  for (int i = 0; i < stops; ++i) {
    const float a = static_cast<float>(i) / static_cast<float>(stops), b = static_cast<float>(i + 1) / static_cast<float>(stops);
    canvas.FillRectGradientH(Rect(track.x + track.w * a, track.y, track.w * (b - a), track.h), at(*this, a), at(*this, b));
  }
  const int old = value;
  if (ia.navLeft) value -= step;
  if (ia.navRight) value += step;
  if (ia.hovered && ui.Input().mousePressed) ui.BeginDrag(id);
  if (ui.IsDragging(id)) value = static_cast<int>(std::lround((ui.Input().mousePos.x - track.x) / track.w * static_cast<float>(most)));
  value = std::clamp(value, 0, most);
  const Vec2 knob(track.x + track.w * static_cast<float>(value) / static_cast<float>(most), track.Center().y);
  canvas.FillCircle(knob, 14 * s, Color(0, 0, 0, 0.45f));
  canvas.FillCircle(knob, 12 * s, Color(1, 1, 1, 1));
  return value != old;
}

void PaintScreen::Press(PaintSheet& sheet, Vec2 at) {
  const PaintSheet::Rgb colour = Colour();
  const float opacity = static_cast<float>(opacity_) / 100.0f;
  if (tool_ != Tool::Pick) sheet.SetShown(sheet.Active(), true);  // what is painted is to be seen
  switch (tool_) {
    case Tool::Brush:
    case Tool::Eraser:
    case Tool::Blend: {
      const float longer = std::max(static_cast<float>(sheet.Picture().width) * stretch_, static_cast<float>(sheet.Picture().height));
      sheet.Begin({.width = std::max(1.0f, longer * kWidest * static_cast<float>(width_ * width_) / 10000.0f), .opacity = opacity, .erase = tool_ == Tool::Eraser, .colour = colour, .stretch = stretch_, .blend = tool_ == Tool::Blend});
      sheet.Line(at, at);
      last_ = at;
      break;
    }
    case Tool::Fill: sheet.Fill(at, colour, opacity); break;
    case Tool::Pick:
      if (PaintSheet::Rgb found; sheet.ColourAt(at, found)) SetColour(found), StopPicking();
      break;
    case Tool::Transform: Grab(sheet, at); break;
  }
}

void PaintScreen::Grab(PaintSheet& sheet, Vec2 at) {
  const PaintSheet::Area content = sheet.Content(stretch_);
  if (content.Empty()) return;
  held_ = sheet.Placed(stretch_);
  const Box box = BoxOf(content, held_);
  const Vec2 p(at.x * stretch_, at.y);
  float nearest = kHandle * unit_;
  const auto near = [&](Vec2 handle) {
    const float away = std::hypot(p.x - handle.x, p.y - handle.y);
    return away <= nearest ? nearest = away, true : false;
  };
  hold_ = Hold::None;
  if (near(box.Turn(kTurnAway * unit_, seen_))) hold_ = Hold::Turn;
  for (int i = 0; i < 9; ++i) {
    const Vec2 side(static_cast<float>(i % 3 - 1), static_cast<float>(i / 3 - 1));
    if (i != 4 && near(box.At(side))) hold_ = Hold::Edge, side_ = side;
  }
  // A box that is small on the screen can still be moved, by its middle.
  const Vec2 in = Turned(p - box.middle, -box.degrees);
  const bool inside = std::abs(in.x) <= std::abs(box.half.x) && std::abs(in.y) <= std::abs(box.half.y);
  if (inside && (hold_ == Hold::None || std::hypot(p.x - box.middle.x, p.y - box.middle.y) < nearest)) hold_ = Hold::Box;
  heldAt_ = p, heldMiddle_ = box.middle, last_ = at;
  ++gesture_;
}

void PaintScreen::DragBox(PaintSheet& sheet, Vec2 at) {
  if (hold_ == Hold::None || (at.x == last_.x && at.y == last_.y)) return;
  last_ = at;
  const PaintSheet::Area content = sheet.Content(stretch_);
  const Vec2 p(at.x * stretch_, at.y), size(static_cast<float>(content.width) * stretch_, static_cast<float>(content.height));
  PaintSheet::Placement to = held_;
  const auto put = [&](Vec2 middle) { to.move = {held_.move.x + (middle.x - heldMiddle_.x) / stretch_, held_.move.y + middle.y - heldMiddle_.y}; };
  switch (hold_) {
    case Hold::Box:
      put(heldMiddle_ + p - heldAt_);
      to.move = {std::round(to.move.x), std::round(to.move.y)};
      break;
    case Hold::Turn: {
      const Vec2 from = heldAt_ - heldMiddle_, now = p - heldMiddle_;
      if (now.x == 0.0f && now.y == 0.0f) return;
      float degrees = held_.degrees + (std::atan2(now.y, now.x) - std::atan2(from.y, from.x)) * 180.0f / 3.14159265f;
      if (const float straight = std::round(degrees / 45.0f) * 45.0f; std::abs(degrees - straight) < 3.0f) degrees = straight;
      to.degrees = std::remainder(degrees, 360.0f);
      break;
    }
    case Hold::Edge: {
      // The edge or the corner across from it stays where it is.
      const Box was{heldMiddle_, {size.x * held_.wide * 0.5f, size.y * held_.high * 0.5f}, held_.degrees};
      const Vec2 still = was.At({-side_.x, -side_.y}), from = Turned(was.At(side_) - still, -held_.degrees), now = Turned(was.At(side_) + p - heldAt_ - still, -held_.degrees);
      const float most = 8.0f * std::max(static_cast<float>(sheet.Picture().width) * stretch_, static_cast<float>(sheet.Picture().height));
      const float longer = std::max(std::abs(from.x), std::abs(from.y));
      const float times = std::clamp(Dot(now, from) / std::max(Dot(from, from), 1e-6f), 1.0f / std::max(longer, 1.0f), std::max(most / std::max(longer, 1.0f), 1.0f));
      if (side_.x != 0.0f) to.wide = held_.wide * times;
      if (side_.y != 0.0f) to.high = held_.high * times;
      put(still + Turned(from * (times * 0.5f), held_.degrees));
      break;
    }
    case Hold::None: return;
  }
  sheet.Place(to, gesture_);
}

void PaintScreen::DrawBox(render::Canvas& canvas, PaintSheet& sheet, const View& view, float s) const {
  const PaintSheet::Area content = sheet.Content(stretch_);
  if (content.Empty()) return;
  const Box box = BoxOf(content, sheet.Placed(stretch_));
  const auto on = [&](Vec2 p) { return Vec2(view.picture.x + p.x / stretch_ / view.size.x * view.picture.w, view.picture.y + p.y / view.size.y * view.picture.h); };
  const Vec2 corners[] = {on(box.At({-1, -1})), on(box.At({1, -1})), on(box.At({1, 1})), on(box.At({-1, 1}))};
  const Vec2 turn = on(box.Turn(kTurnAway * unit_, seen_)), from = on(box.Handle(0.0f));
  for (const bool under : {true, false}) {
    const Color colour = under ? Color(0, 0, 0, 1) : Color(1, 1, 1, 1);
    const float more = under ? 2.0f * s : 0.0f;
    for (int i = 0; i < 4; ++i) canvas.DrawLine(corners[i], corners[(i + 1) % 4], 2.0f * s + more, colour);
    canvas.DrawLine(from, turn, 2.0f * s + more, colour);
    canvas.FillCircle(turn, 9.0f * s + more, colour);
    for (int i = 0; i < 9; ++i) {
      if (i != 4) canvas.FillRotatedRect(on(box.At({static_cast<float>(i % 3 - 1), static_cast<float>(i / 3 - 1)})), Vec2(13.0f * s + 2.0f * more, 13.0f * s + 2.0f * more), box.degrees * 3.14159265f / 180.0f, colour);
    }
  }
}

// What Transform has where the brush has its size, its opacity and its colour.
void PaintScreen::TransformRows(ui::Context& ui, render::Canvas& canvas, PaintSheet& sheet, Names& names, const Rect (&at)[3], float k, Rows& rows) {
  const float s = ui.Scale();
  const bool able = !sheet.Content(stretch_).Empty();
  const PaintSheet::Placement now = sheet.Placed(stretch_);
  PaintSheet::Placement to = now;
  int gesture = 0;
  if (able) {
    // Each of them moved on and on is one step; what is dragged on the picture counts up from one.
    const float larger = std::max(std::abs(now.wide), std::abs(now.high));
    const int size = std::clamp(static_cast<int>(std::lround(larger * 100.0f)), 5, 400), turn = static_cast<int>(std::lround(now.degrees));
    int newSize = size, newTurn = turn;
    const ui::WidgetId sizeId = Id("paint_transform_size"), turnId = Id("paint_transform_turn");
    ui::SliderRow(ui, canvas, theme_, sizeId, at[0], "Size", newSize, 5, 400, 5, "%");
    ui::SliderRow(ui, canvas, theme_, turnId, at[1], "Turn", newTurn, -180, 180, 5, "\xC2\xB0");
    if (newSize != size) {
      const float times = static_cast<float>(newSize) / 100.0f / larger;
      to.wide *= times, to.high *= times, gesture = -1;
    }
    if (newTurn != turn) to.degrees = static_cast<float>(newTurn), gesture = -2;
    rows.push_back({sizeId}), rows.push_back({turnId});
  } else {
    const char* const why[] = {sheet.Active() == 0 ? "The background stays where it is." : "There is nothing on this layer yet.", sheet.Active() == 0 ? "Choose or add a layer to transform." : "Paint on it, or open an image."};
    for (int i = 0; i < 2; ++i) {
      float px = 25 * s * k;
      if (const float w = canvas.MeasureText(theme_.fontRegular, px, why[i]); w > at[i].w - 8 * s) px *= (at[i].w - 8 * s) / w;
      canvas.DrawTextBaseline(theme_.fontRegular, px, Vec2(at[i].x + 4 * s, names.f.CapBaseline(theme_.fontRegular, px, at[i].Center().y)), theme_.textDim, why[i]);
    }
  }
  struct Act {
    const char* id;
    PaintIcon icon;
    const char* name;
  };
  static constexpr Act kActs[] = {{"paint_flip_across", PaintIcon::FlipAcross, "Flip left and right"}, {"paint_flip_down", PaintIcon::FlipDown, "Flip upside down"}, {"paint_turn_right", PaintIcon::TurnRight, "Turn to the right"}, {"paint_put_back", PaintIcon::Reset, "Put it back as it was"}};
  const PaintSheet::Placement back{.stretch = stretch_};
  const float gap = kGap * s, width = (at[2].w - 3.0f * gap) / 4.0f;
  rows.emplace_back();
  for (int i = 0; i < 4; ++i) {
    const ui::WidgetId id = Id(kActs[i].id);
    rows.back().push_back(id);
    if (!names.Button(id, Rect(at[2].x + static_cast<float>(i) * (width + gap), at[2].y, width, at[2].h), kActs[i].icon, kActs[i].name, "", false, able && (i < 3 || !(now == back)))) continue;
    if (i == 0) to.wide = -to.wide, to.degrees = -to.degrees;
    if (i == 1) to.high = -to.high, to.degrees = -to.degrees;
    if (i == 2) to.degrees = std::remainder(to.degrees + 90.0f, 360.0f);
    if (i == 3) to = back;
    gesture = ++gesture_;
  }
  if (gesture != 0) sheet.SetShown(sheet.Active(), true), sheet.Place(to, gesture);
}

void PaintScreen::Drag(PaintSheet& sheet, Vec2 at) {
  if (tool_ == Tool::Transform) return DragBox(sheet, at);
  if (!sheet.Stroking() || (at.x == last_.x && at.y == last_.y)) return;
  sheet.Line(last_, at);
  last_ = at;
}

// `around` stays where it is on the screen: how far it is from the middle of the view, in parts of the picture.
void PaintScreen::ZoomBy(float times, Vec2 around) {
  const float before = zoom_;
  zoom_ = std::clamp(zoom_ * times, 1.0f, kMostZoom);
  middle_ = middle_ + around * (1.0f - before / zoom_);
}

PaintScreen::Ask PaintScreen::Update(ui::Context& ui, render::Canvas& canvas, StudioSource& studio) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  detail::DrawBackground(f, theme_, true);
  PaintSheet* const sheet = studio.Sheet();
  if (!sheet) return Ask::Leave;
  const bool enabled = ui.InteractionEnabled(), picking = colours_;
  if (picking) ui.SetInteractionEnabled(false);  // nothing but the colours reacts under them
  Ask asked = Ask::None;

  const auto text = [&](render::FontId font, float size, float x, float y, Color colour, const std::string& what, float room) {
    float px = size * s;
    if (const float w = canvas.MeasureText(font, px, what); w > room * s) px *= room * s / w;
    canvas.DrawTextBaseline(font, px, Vec2(x * s, f.CapBaseline(font, px, y * s)), colour, what);
  };

  // --- Along the top ---
  Names names{f, theme_};
  constexpr float kButtonW = 88.0f, kButtonH = 64.0f;
  const float buttonsX = f.W - detail::kIconMargin * 2.0f - detail::kIconSize - 3.0f * kButtonW - 2.0f * kGap;
  std::string name = studio.SheetName();
  for (char& c : name) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
  const float titleRoom = buttonsX - kMargin - 24.0f;
  text(theme_.fontBold, 60, kMargin, 62, theme_.textPrimary, "PAINT " + name, titleRoom);
  text(theme_.fontSemiBold, 26, kMargin, 118, theme_.textDim, std::format("{}  \xC2\xB7  {} x {}{}", studio.Name(), sheet->Picture().width, sheet->Picture().height, sheet->Changed() ? "  \xC2\xB7  Not saved" : sheet->WasSaved() ? std::format("  \xC2\xB7  Saved. Finalize {} makes it a mod.", studio.Thing()) : ""), titleRoom);
  const ui::WidgetId exportId = Id("paint_export"), closeId = Id("paint_close");
  if (names.Button(OpenId(), f.R(buttonsX, 36, kButtonW, kButtonH), PaintIcon::Open, sheet->Active() > 0 ? "Open image on this layer" : "Open image")) asked = Ask::OpenImage;
  if (names.Button(exportId, f.R(buttonsX + kButtonW + kGap, 36, kButtonW, kButtonH), PaintIcon::Export, "Export image")) asked = Ask::ExportImage;
  if (names.Button(SaveId(), f.R(buttonsX + 2.0f * (kButtonW + kGap), 36, kButtonW, kButtonH), PaintIcon::Save, "Save image", "", true)) asked = Ask::SaveImage;
  if (detail::CloseButton(f, theme_, closeId, f.R(f.W - detail::kIconMargin - detail::kIconSize, 40, detail::kIconSize, detail::kIconSize))) asked = Ask::Leave;

  // --- Them, in it ---
  const float themW = std::clamp(f.W * 0.27f, 320.0f, 540.0f), themX = f.W - themW, themH = f.H - kTop - kBottom - 30.0f;
  {
    // Games have who is dressed stand right of the middle, by this much of the picture's height.
    constexpr float kAside = 0.31f;
    const Rect stage = f.R(themX, kTop, themW, themH);
    // Room for arms that are held out, too: then more is seen all around them.
    const float more = std::clamp(stage.h * 0.76f / stage.w, 1.0f, 1.4f);
    const Vec2 screen(stage.h * 3.0f, stage.h);
    const Rect part(screen.x * 0.5f + kAside * screen.y - stage.w * more * 0.5f, stage.h * (1.0f - more) * 0.5f, stage.w * more, stage.h * more);
    if (const render::CanvasImage* them = studio.Picture(screen, part, studio.SheetRow(), &stage)) canvas.DrawImage(*them, stage);
    if (const std::string doing = studio.Problem(); !doing.empty()) text(theme_.fontSemiBold, 24, themX, kTop + 20.0f, theme_.textPrimary, doing, themW - 24.0f);
    text(theme_.fontRegular, 24, themX + 24.0f, kTop + themH + 24.0f, theme_.textDim, "Right stick or A and D: turn", themW - 48.0f);
  }

  // --- The tools ---
  if (focusFirst_) ui.SetFocus(ToolId(tool_)), focusFirst_ = false;
  ui.SetDefaultFocus(ToolId(tool_ == Tool::Pick ? back_ : tool_));
  const float shape = studio.SheetShape();
  const float k = std::min(1.0f, (f.H - kTop - kBottom) / (kColumn + (shape > 0.0f ? kShapeRow + kGap : 0.0f)));
  float y = kTop;
  const auto next = [&](float height) { const float at = y; y += (height + kGap) * k; return at; };
  const float quarter = (kTools - 3.0f * kGap) / 4.0f;
  const auto of4 = [&](int i, float at, float height) { return f.R(kMargin + static_cast<float>(i) * (quarter + kGap), at, quarter, height * k); };
  Rows rows;
  struct Kind {
    PaintIcon icon;
    const char* name;
  };
  static constexpr Kind kKinds[] = {{PaintIcon::Brush, "Brush"}, {PaintIcon::Eraser, "Eraser"}, {PaintIcon::Blend, "Blend colours into each other"}, {PaintIcon::Fill, "Fill"}, {PaintIcon::Transform, "Transform the layer"}};
  float rowY = next(60);
  rows.emplace_back();
  constexpr int kCount = static_cast<int>(std::size(kKinds));
  const float fifth = (kTools - static_cast<float>(kCount - 1) * kGap) / static_cast<float>(kCount);
  for (int i = 0; i < kCount; ++i) {
    const auto tool = static_cast<Tool>(i);
    if (names.Button(ToolId(tool), f.R(kMargin + static_cast<float>(i) * (fifth + kGap), rowY, fifth, 60 * k), kKinds[i].icon, kKinds[i].name, "", tool_ == tool)) tool_ = tool, hold_ = Hold::None;
    rows.back().push_back(ToolId(tool));
  }
  const ui::WidgetId widthId = Id("paint_width"), opacityId = Id("paint_opacity"), shapeId = Id("paint_shape");
  const bool transforms = tool_ == Tool::Transform;
  Rect places[3] = {f.R(kMargin, next(50), kTools, 50 * k), f.R(kMargin, next(50), kTools, 50 * k), {}};
  if (!transforms) {
    ui::SliderRow(ui, canvas, theme_, widthId, places[0], "Size", width_, 1, 100, 1, "");
    ui::SliderRow(ui, canvas, theme_, opacityId, places[1], "Opacity", opacity_, 5, 100, 5, "%");
    rows.push_back({widthId}), rows.push_back({opacityId});
  }
  if (shape > 0.0f) ui::ToggleRow(ui, canvas, theme_, shapeId, f.R(kMargin, next(kShapeRow), kTools, kShapeRow * k), "Board shape", shaped_), rows.push_back({shapeId});

  const Color now = OfHue(static_cast<float>(hue_), static_cast<float>(strength_) / 100.0f, static_cast<float>(light_) / 100.0f);
  places[2] = f.R(kMargin, next(54), kTools, 54 * k);
  if (transforms) {
    TransformRows(ui, canvas, *sheet, names, places, k, rows);
  } else {
    const Rect& at = places[2];
    const ui::Interaction ia = ui.Interact(ColourId(), at);
    const float hot = ui.Animate(ColourId() ^ 0x51ED270Bu, ia.focused || picking ? 1.0f : 0.0f);
    canvas.FillRect(at, theme_.RowFill(theme_.Ink(0.08f + 0.08f * hot), hot), theme_.Round(10 * s));
    if (ia.focused && ui.UsingNav()) canvas.StrokeRect(at, theme_.accent, 2 * s, theme_.Round(10 * s));
    text(theme_.fontSemiBold, 28, kMargin + 20.0f, at.Center().y / s, theme_.OnRow(theme_.textPrimary, hot), "Colour", 120);
    const Rect swatch(at.x + 150 * s, at.y + 9 * s, at.w - 206 * s, at.h - 18 * s);
    canvas.FillRect(swatch, now, theme_.Round(8 * s));
    canvas.StrokeRect(swatch, theme_.OnRow(theme_.Ink(0.45f), hot), 2 * s, theme_.Round(8 * s));
    detail::DrawPaintIcon(canvas, PaintIcon::Next, Vec2(at.Right() - 28 * s, at.Center().y), 24 * s, theme_.OnRow(theme_.textPrimary, hot).WithAlpha(1.0f));
    if (ia.clicked) colours_ = true, ui.SetFocus(Id("paint_hue"));
    rows.push_back({ColourId()});
  }
  const float coloursY = kTop;

  const ui::WidgetId fitId = Id("paint_fit"), undoId = Id("paint_undo"), redoId = Id("paint_redo"), largerId = Id("paint_larger");
  rowY = next(54);
  bool undo = names.Button(undoId, of4(0, rowY, 54), PaintIcon::Undo, "Undo", "Z", false, sheet->CanUndo());
  bool redo = names.Button(redoId, of4(1, rowY, 54), PaintIcon::Redo, "Redo", "Y", false, sheet->CanRedo());
  if (names.Button(fitId, of4(2, rowY, 54), PaintIcon::ShowAll, "Show all of it", "", false, zoom_ > 1.0f)) zoom_ = 1.0f;
  if (names.Button(largerId, of4(3, rowY, 54), PaintIcon::Larger, "Twice the size, for finer strokes", "", false, sheet->CanEnlarge())) sheet->Enlarge();
  rows.push_back({undoId, redoId, fitId, largerId});
  DrawLayers(ui, canvas, *sheet, names, y + 6.0f * k, f.H - kBottom, k, rows);
  const ui::InputFrame& raw = ui.RawInput();
  if (ui.InteractionEnabled()) {
    undo = undo || raw.keyPressed == platform::Key::Z || (pen_ && raw.navPickUp && raw.keyPressed == platform::Key::Unknown);
    redo = redo || raw.keyPressed == platform::Key::Y;
    if (raw.keyPressed == platform::Key::LeftBracket) width_ = std::max(1, width_ - 2);
    if (raw.keyPressed == platform::Key::RightBracket) width_ = std::min(100, width_ + 2);
  }
  if (undo || redo) hold_ = Hold::None;
  if (undo) sheet->Undo();
  if (redo) sheet->Redo();

  // --- The picture ---
  View view;
  view.area = f.R(kMargin + kTools + 28.0f, kTop, themX - kMargin - kTools - 28.0f - 16.0f, f.H - kTop - kBottom);
  view.size = {static_cast<float>(sheet->Picture().width), static_cast<float>(sheet->Picture().height)};
  stretch_ = shape > 0.0f && shaped_ ? shape * view.size.y / view.size.x : 1.0f;
  const Vec2 drawn(view.size.x * stretch_, view.size.y);
  const float fits = std::min(view.area.w / drawn.x, view.area.h / drawn.y);
  const auto place = [&] {
    const Vec2 size = drawn * (fits * zoom_);
    // Smaller than the view, it stays in the middle; larger, it covers it.
    const Vec2 half(std::min(0.5f, view.area.w * 0.5f / size.x), std::min(0.5f, view.area.h * 0.5f / size.y));
    middle_ = {std::clamp(middle_.x, half.x, 1.0f - half.x), std::clamp(middle_.y, half.y, 1.0f - half.y)};
    view.picture = Rect(view.area.Center().x - middle_.x * size.x, view.area.Center().y - middle_.y * size.y, size.x, size.y);
  };
  place();
  unit_ = s * view.size.y / view.picture.h;
  const float pixel = view.size.y / view.picture.h;
  seen_ = Rect((view.area.x - view.picture.x) * pixel, (view.area.y - view.picture.y) * pixel, view.area.w * pixel, view.area.h * pixel);

  const ui::InputFrame& in = ui.Input();
  const ui::Interaction focus = ui.Interact(PictureId(), view.area, ui::InteractFlags::NavOnly);
  const ui::Interaction mouse = ui.Interact(Id("paint_mouse"), view.area, ui::InteractFlags::NoFocus);
  const bool putDown = pen_ && (raw.navCancel || in.mousePressed || !ui.InteractionEnabled());
  if (putDown) {
    pen_ = penDown_ = false, hold_ = Hold::None, sheet->End(), ui.SetKeyCapture(false);
    if (raw.navCancel) StopPicking();
  }
  const auto part = [&](Vec2 p) { return Vec2((p.x - view.area.Center().x) / view.picture.w, (p.y - view.area.Center().y) / view.picture.h); };
  if (mouse.hovered && in.wheel != 0.0f) ZoomBy(std::pow(1.25f, in.wheel), part(in.mousePos)), place();
  if (mouse.hovered && in.mousePressed) {
    Press(*sheet, view.ToPicture(in.mousePos));
  } else if (!pen_ && in.mouseDown) {
    Drag(*sheet, view.ToPicture(in.mousePos));
  }
  if (!in.mouseDown && !pen_) sheet->End(), hold_ = Hold::None;

  if (!pen_ && focus.clicked) {
    pen_ = penNew_ = true, penDown_ = false;  // from the next frame, so that this press doesn't paint
    penAt_ = middle_;
    ui.SetKeyCapture(true);
  }
  studio.HoldPen(pen_);
  if (std::exchange(penNew_, false)) {
  } else if (pen_) {
    const StudioSource::Pen pen = studio.ReadPen();
    const float pace = kPenSpeed * view.area.h * ui.DeltaTime();
    const Vec2 by(pen.move.x * pace / view.picture.w, pen.move.y * pace / view.picture.h);
    penAt_ = {std::clamp(penAt_.x + by.x, 0.0f, 1.0f), std::clamp(penAt_.y + by.y, 0.0f, 1.0f)};
    if (raw.navPrevTab || raw.navNextTab) ZoomBy(raw.navNextTab ? 1.5f : 1.0f / 1.5f, penAt_ - middle_);
    // The view goes along before the pen gets to its edge.
    const Vec2 room(view.area.w * 0.35f / view.picture.w, view.area.h * 0.35f / view.picture.h);
    middle_ = {std::clamp(middle_.x, penAt_.x - room.x, penAt_.x + room.x), std::clamp(middle_.y, penAt_.y - room.y, penAt_.y + room.y)};
    place();
    const Vec2 at(penAt_.x * view.size.x, penAt_.y * view.size.y);
    if (raw.navAccept) Press(*sheet, at), penDown_ = true;
    else if (penDown_ && pen.held) Drag(*sheet, at);
    if (penDown_ && !pen.held) penDown_ = false, hold_ = Hold::None, sheet->End();
  }

  canvas.FillRect(view.area, Color(0, 0, 0, 0.35f), theme_.Round(10 * s));
  const Rect shown(std::max(view.area.x, view.picture.x), std::max(view.area.y, view.picture.y), std::min(view.area.Right(), view.picture.Right()) - std::max(view.area.x, view.picture.x),
                   std::min(view.area.Bottom(), view.picture.Bottom()) - std::max(view.area.y, view.picture.y));
  if (const render::CanvasImage* picture = studio.SheetPicture()) {
    canvas.DrawImagePart(*picture, Rect((shown.x - view.picture.x) / view.picture.w, (shown.y - view.picture.y) / view.picture.h, shown.w / view.picture.w, shown.h / view.picture.h), shown);
  }
  if (pen_ || (focus.focused && ui.UsingNav())) canvas.StrokeRect(view.area, theme_.FillsFocus() ? theme_.focusFill : theme_.accent, 3 * s, theme_.Round(10 * s));
  if (transforms) canvas.PushClip(view.area.Inflated(9 * s)), DrawBox(canvas, *sheet, view, s), canvas.PopClip();
  if (pen_ || (mouse.hovered && !ui.UsingNav() && !transforms)) {
    const Vec2 at = pen_ ? Vec2(view.picture.x + penAt_.x * view.picture.w, view.picture.y + penAt_.y * view.picture.h) : in.mousePos;
    const bool brush = tool_ == Tool::Brush || tool_ == Tool::Eraser || tool_ == Tool::Blend;
    const float longer = std::max(view.picture.w, view.picture.h);
    const float radius = brush ? std::max(3.0f * s, longer * kWidest * static_cast<float>(width_ * width_) / 20000.0f) : 9.0f * s;
    canvas.StrokeCircle(at, radius + 1.5f * s, Color(0, 0, 0, 0.8f), 1.5f * s);
    canvas.StrokeCircle(at, radius, Color(1, 1, 1, 0.95f), 1.5f * s);
    if (PaintSheet::Rgb there; tool_ == Tool::Pick && sheet->ColourAt(pen_ ? Vec2(penAt_.x * view.size.x, penAt_.y * view.size.y) : view.ToPicture(at), there)) {
      const Vec2 beside(at.x + 34 * s, at.y - 34 * s);
      canvas.FillCircle(beside, 24 * s, Color(0, 0, 0, 1)), canvas.FillCircle(beside, 22 * s, Color(1, 1, 1, 1));
      canvas.FillCircle(beside, 19 * s, Color(static_cast<float>(there.r) / 255.0f, static_cast<float>(there.g) / 255.0f, static_cast<float>(there.b) / 255.0f, 1.0f));
    }
    if (tool_ == Tool::Fill || tool_ == Tool::Brush) canvas.FillCircle(at, 3.0f * s, now);
  }

  const ui::WidgetId toolId = ToolId(tool_ == Tool::Pick ? back_ : tool_);
  // --- Ways between them that the nearest one wouldn't be ---
  using ui::NavDirection;
  for (size_t r = 0; r < rows.size(); ++r) {
    for (size_t i = 0; i < rows[r].size(); ++i) {
      const auto beside = [&](const std::vector<ui::WidgetId>& row) { return row[std::min(i, row.size() - 1)]; };
      ui.LinkNav(rows[r][i], NavDirection::Up, r > 0 ? beside(rows[r - 1]) : OpenId());
      ui.LinkNav(rows[r][i], NavDirection::Down, r + 1 < rows.size() ? beside(rows[r + 1]) : rows[r][i]);
      ui.LinkNav(rows[r][i], NavDirection::Left, rows[r][i > 0 ? i - 1 : 0]);
      ui.LinkNav(rows[r][i], NavDirection::Right, i + 1 < rows[r].size() ? rows[r][i + 1] : PictureId());
    }
  }
  ui.LinkNav(PictureId(), NavDirection::Left, toolId);
  ui.LinkNav(PictureId(), NavDirection::Up, SaveId());
  ui.LinkNav(PictureId(), NavDirection::Right, closeId);
  ui.LinkNav(PictureId(), NavDirection::Down, PictureId());
  for (const ui::WidgetId id : {OpenId(), exportId, SaveId(), closeId}) ui.LinkNav(id, NavDirection::Down, PictureId());
  ui.LinkNav(OpenId(), NavDirection::Left, ToolId(Tool::Transform));

  names.Draw();
  lastFocus_ = ui.FocusedId();
  if (colours_) {
    ui.SetInteractionEnabled(enabled);
    coloursAt_ = f.R(kMargin + kTools + 16.0f, coloursY, kPanel, std::min(kPanelHeight, f.H - coloursY - 24.0f));
    DrawColours(ui, canvas);
    const bool outside = picking && enabled && ui.Input().mousePressed && !coloursAt_.Contains(ui.Input().mousePos);
    if (outside || (picking && enabled && ui.Input().navCancel)) colours_ = false, ui.SetFocus(ColourId()), ui.AddCue(ui::Cue::Back);
    return Ask::None;
  }
  if (!pen_ && !putDown && ui.Input().navCancel) {
    if (tool_ == Tool::Pick) StopPicking();
    else asked = Ask::Leave;
  }
  if (asked != Ask::None) sheet->End();
  return asked;
}

// The layers, the uppermost first, with what can be done to the one that is painted on over them and how much of it there
// is under them.
void PaintScreen::DrawLayers(ui::Context& ui, render::Canvas& canvas, PaintSheet& sheet, Names& names, float top, float bottom, float k, Rows& rows) {
  const detail::ScreenFrame& f = names.f;
  const float s = f.s, headH = 46.0f * k, sliderH = 50.0f * k, pitch = (kLayerRow + 5.0f) * k;
  const auto say = [&](render::FontId font, float size, float x, float y, float room, Color colour, const std::string& what) {
    float px = size * s;
    if (const float w = canvas.MeasureText(font, px, what); w > room * s) px *= room * s / w;
    canvas.DrawTextBaseline(font, px, Vec2(x * s, f.CapBaseline(font, px, y * s)), colour, what);
  };
  constexpr float kButton = 50.0f, kApart = 6.0f;
  const float buttonsX = kMargin + kTools - 5.0f * kButton - 4.0f * kApart;
  say(theme_.fontBold, 28, kMargin + 4.0f, top + headH * 0.5f, buttonsX - kMargin - 12.0f, theme_.textPrimary, "LAYERS");
  const auto button = [&](int i) { return f.R(buttonsX + static_cast<float>(i) * (kButton + kApart), top, kButton, headH); };
  const ui::WidgetId addId = Id("paint_layer_add"), upId = Id("paint_layer_up"), downId = Id("paint_layer_down"), mergeId = Id("paint_layer_merge"), removeId = Id("paint_layer_remove");
  if (names.Button(addId, button(0), PaintIcon::Add, "Add a layer")) sheet.AddLayer();
  if (names.Button(upId, button(1), PaintIcon::Up, "Move the layer up", "", false, sheet.CanMove(1))) sheet.MoveLayer(1);
  if (names.Button(downId, button(2), PaintIcon::Down, "Move the layer down", "", false, sheet.CanMove(-1))) sheet.MoveLayer(-1);
  if (names.Button(mergeId, button(3), PaintIcon::Merge, "Merge into the one under it", "", false, sheet.CanMerge())) sheet.MergeDown();
  if (names.Button(removeId, button(4), PaintIcon::Remove, "Delete the layer", "", false, sheet.CanRemove())) sheet.RemoveLayer();
  rows.push_back({addId, upId, downId, mergeId, removeId});

  const float listTop = top + headH + 8.0f * k, listBottom = bottom - sliderH - 6.0f * k;
  const int count = sheet.LayerCount(), visible = std::max(1, static_cast<int>((listBottom - listTop + 5.0f * k) / pitch));
  // One that has just come or been chosen is brought into sight, and so is what the focus goes to.
  const auto see = [&](int index) { const int line = count - 1 - index; layerScroll_ = std::clamp(layerScroll_, line - visible + 1, line); };
  if (count != layersSeen_ || sheet.Active() != activeSeen_) see(sheet.Active());
  layersSeen_ = count, activeSeen_ = sheet.Active();
  if (ui.FocusedId() != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() == LayerId(i) || ui.FocusedId() == Id("paint_layer_shown", i)) see(i);
    }
  }
  const Rect list = f.R(kMargin, listTop, kTools, static_cast<float>(visible) * pitch);
  if (ui.InteractionEnabled() && ui.Input().wheel != 0.0f && list.Contains(ui.Input().mousePos)) layerScroll_ -= static_cast<int>(std::lround(ui.Input().wheel));
  layerScroll_ = std::clamp(layerScroll_, 0, std::max(0, count - visible));
  const float width = kTools - (count > visible ? 18.0f : 0.0f), eyeW = 54.0f;
  for (int line = 0; line < count; ++line) {
    const int i = count - 1 - line;
    const PaintSheet::Layer layer = sheet.LayerAt(i);
    const bool inView = line >= layerScroll_ && line < layerScroll_ + visible, active = i == sheet.Active();
    const float y = listTop + static_cast<float>(line - layerScroll_) * pitch;
    const ui::InteractFlags flags = inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly;
    const ui::WidgetId eyeId = Id("paint_layer_shown", i);
    const Rect eye = f.R(kMargin, y, eyeW - 4.0f, kLayerRow * k), row = f.R(kMargin + eyeW, y, width - eyeW, kLayerRow * k);
    const ui::Interaction chosen = ui.Interact(LayerId(i), row, flags);
    if (chosen.clicked) sheet.SetActive(i);
    if (i > 0) {
      if (inView) {
        if (names.Button(eyeId, eye, layer.shown ? PaintIcon::Shown : PaintIcon::Hidden, layer.shown ? "Hide the layer" : "Show the layer")) sheet.SetShown(i, !layer.shown);
      } else {
        ui.Interact(eyeId, eye, flags);
      }
      rows.push_back({eyeId, LayerId(i)});
    } else {
      rows.push_back({LayerId(i)});
    }
    if (!inView) continue;
    const float hot = ui.Animate(LayerId(i) ^ 0x51ED270Bu, chosen.focused ? 1.0f : 0.0f);
    canvas.FillRect(row, theme_.RowFill(theme_.Ink(0.05f + (active ? 0.11f : 0.0f) + 0.05f * hot), hot), theme_.Round(10 * s));
    if (active) canvas.FillRect(Rect(row.x, row.y + 9 * s, 5 * s, row.h - 18 * s), theme_.OnRow(theme_.accent, hot), 2.5f * s);
    if (chosen.focused && ui.UsingNav()) canvas.StrokeRect(row, theme_.accent, 2 * s, theme_.Round(10 * s));
    const Color ink = theme_.OnRow(active ? theme_.textPrimary : theme_.textDim, hot);
    say(theme_.fontSemiBold, 26, kMargin + eyeW + 20.0f, y + kLayerRow * k * 0.5f, 190, layer.shown ? ink : ink.WithAlpha(ink.a * 0.5f), LayerName(layer));
    if (layer.opacity < 100) {
      const std::string much = std::format("{}%", layer.opacity);
      const float px = 23 * s;
      canvas.DrawTextBaseline(theme_.fontRegular, px, Vec2(row.Right() - 14 * s - canvas.MeasureText(theme_.fontRegular, px, much), f.CapBaseline(theme_.fontRegular, px, row.Center().y)), theme_.OnRow(theme_.textDim, hot), much);
    }
  }
  ui::ScrollBar(ui, canvas, theme_, Id("paint_layer_scroll"), Rect(list.Right() - 8 * s, list.y, 8 * s, list.h - 5 * k * s), layerScroll_, visible, count);
  if (const int active = sheet.Active(); active > 0) {
    int much = sheet.LayerAt(active).opacity;
    ui::SliderRow(ui, canvas, theme_, Id("paint_layer_opacity"), f.R(kMargin, listTop + static_cast<float>(std::min(count, visible)) * pitch + 3.0f * k, kTools, sliderH), "Opacity", much, 0, 100, 5, "%");
    sheet.SetOpacity(active, much);
    rows.push_back({Id("paint_layer_opacity")});
  }
}

// What picks a colour: the wheel, for the mouse, rows for its three numbers, which a controller has too, and some to begin with.
void PaintScreen::DrawColours(ui::Context& ui, render::Canvas& canvas) {
  const float s = ui.Scale();
  const Rect& at = coloursAt_;
  const float k = std::min(1.0f, at.h / (kPanelHeight * s)), pad = 22 * s, width = at.w - 2 * pad;
  canvas.FillRect(at, theme_.panel.WithAlpha(1.0f), theme_.Round(14 * s));
  canvas.StrokeRect(at, theme_.Ink(0.35f), 2 * s, theme_.Round(14 * s));

  // --- The wheel: which colour goes round it, how strong from the middle out ---
  constexpr int kParts = 96;
  const float radius = 142 * s * k, light = static_cast<float>(light_) / 100.0f;
  const Vec2 middle(at.Center().x, at.y + pad + radius);
  const auto rim = [&](float degrees) { const float a = degrees * 3.14159265f / 180.0f; return Vec2(middle.x + std::cos(a) * radius, middle.y - std::sin(a) * radius); };
  for (int i = 0; i < kParts; ++i) {
    const float from = 360.0f * static_cast<float>(i) / kParts, to = 360.0f * static_cast<float>(i + 1) / kParts;
    canvas.FillTriangle({middle, rim(from), rim(to)}, {Color(light, light, light, 1.0f), OfHue(from, 1.0f, light), OfHue(std::fmod(to, 360.0f), 1.0f, light)});
  }
  canvas.StrokeCircle(middle, radius + 1.5f * s, Color::Lerp(theme_.panel, theme_.textPrimary, 0.45f).WithAlpha(1.0f), 4 * s);  // over its corners
  const ui::WidgetId wheel = Id("paint_wheel");
  const ui::InputFrame& in = ui.Input();
  const Vec2 off(in.mousePos.x - middle.x, middle.y - in.mousePos.y);
  const float away = std::hypot(off.x, off.y);
  if (ui.Interact(wheel, Rect(middle.x - radius, middle.y - radius, radius * 2, radius * 2), ui::InteractFlags::NoFocus).hovered && in.mousePressed && away <= radius) ui.BeginDrag(wheel);
  if (ui.IsDragging(wheel)) {
    strength_ = static_cast<int>(std::lround(std::min(away / radius, 1.0f) * 100.0f));
    if (strength_ > 0) hue_ = static_cast<int>(std::lround(std::atan2(off.y, off.x) * 180.0f / 3.14159265f + 360.0f)) % 360;
  }
  const Vec2 edge = rim(static_cast<float>(hue_));
  const Vec2 knob(middle.x + (edge.x - middle.x) * static_cast<float>(strength_) / 100.0f, middle.y + (edge.y - middle.y) * static_cast<float>(strength_) / 100.0f);
  const Color now = OfHue(static_cast<float>(hue_), static_cast<float>(strength_) / 100.0f, light);
  canvas.FillCircle(knob, 14 * s, Color(0, 0, 0, 0.6f));
  canvas.FillCircle(knob, 12 * s, Color(1, 1, 1, 1));
  canvas.FillCircle(knob, 9 * s, now);

  float y = middle.y + radius + 18 * s * k;
  const auto next = [&](float height) { const float top = y; y += (height + kGap) * s * k; return Rect(at.x + pad, top, width, height * s * k); };
  const ui::WidgetId rowIds[] = {Id("paint_hue"), Id("paint_strength"), Id("paint_light")};
  ShadeRow(ui, canvas, rowIds[0], next(48), "Colour", hue_, 359, 4, 12, [](const PaintScreen&, float t) { return OfHue(t * 359.0f, 1.0f, 1.0f); });
  ShadeRow(ui, canvas, rowIds[1], next(48), "Strength", strength_, 100, 2, 1, [](const PaintScreen& p, float t) { return OfHue(static_cast<float>(p.hue_), t, static_cast<float>(p.light_) / 100.0f); });
  ShadeRow(ui, canvas, rowIds[2], next(48), "Brightness", light_, 100, 2, 1, [](const PaintScreen& p, float t) { return OfHue(static_cast<float>(p.hue_), static_cast<float>(p.strength_) / 100.0f, t); });
  y += 4 * s * k;
  constexpr int kAcross = kSwatches / 2;
  const float swatchW = (width - static_cast<float>(kAcross - 1) * kGap * s) / static_cast<float>(kAcross);
  Rect line;
  for (int i = 0; i < kSwatches; ++i) {
    if (i % kAcross == 0) line = next(44);
    const Rect swatch(line.x + static_cast<float>(i % kAcross) * (swatchW + kGap * s), line.y, swatchW, line.h);
    const ui::Interaction ia = ui.Interact(Id("paint_swatch", i), swatch);
    canvas.FillRect(swatch, Color::Hex(kPalette[i]), theme_.Round(8 * s));
    if (ia.focused) canvas.StrokeRect(swatch, theme_.FillsFocus() ? theme_.focusFill : theme_.accent, 4 * s, theme_.Round(8 * s));
    if (ia.clicked) SetColour({static_cast<u8>(kPalette[i] >> 16 & 255), static_cast<u8>(kPalette[i] >> 8 & 255), static_cast<u8>(kPalette[i] & 255)});
  }
  // What it is now, and to take one from the picture instead.
  const Rect bottom = next(48);
  const Rect last(bottom.x, bottom.y, bottom.w - 3.0f * (swatchW + kGap * s), bottom.h), pick(last.Right() + kGap * s, bottom.y, bottom.Right() - last.Right() - kGap * s, bottom.h);
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  Names names{f, theme_};
  const ui::WidgetId pickId = Id("paint_pick");
  if (names.Button(pickId, pick, PaintIcon::Pick, "Pick a colour from the picture")) {
    back_ = tool_, tool_ = Tool::Pick, colours_ = false;
    ui.SetFocus(ui.UsingNav() ? PictureId() : ColourId());
    if (ui.UsingNav()) pen_ = penNew_ = true, penDown_ = false, penAt_ = middle_, ui.SetKeyCapture(true);
  }
  canvas.FillRect(last, now, theme_.Round(8 * s));
  canvas.StrokeRect(last, theme_.Ink(0.35f), 2 * s, theme_.Round(8 * s));

  using ui::NavDirection;
  for (int i = 0; i < 3; ++i) {
    ui.LinkNav(rowIds[i], NavDirection::Up, rowIds[std::max(i - 1, 0)]);
    ui.LinkNav(rowIds[i], NavDirection::Down, i < 2 ? rowIds[i + 1] : Id("paint_swatch", 0));
  }
  for (int i = 0; i < kSwatches; ++i) {
    ui.LinkNav(Id("paint_swatch", i), NavDirection::Up, i < kAcross ? rowIds[2] : Id("paint_swatch", i - kAcross));
    ui.LinkNav(Id("paint_swatch", i), NavDirection::Down, i < kAcross ? Id("paint_swatch", i + kAcross) : pickId);
    ui.LinkNav(Id("paint_swatch", i), NavDirection::Left, Id("paint_swatch", i % kAcross > 0 ? i - 1 : i));
    ui.LinkNav(Id("paint_swatch", i), NavDirection::Right, Id("paint_swatch", i % kAcross + 1 < kAcross ? i + 1 : i));
  }
  ui.LinkNav(pickId, NavDirection::Up, Id("paint_swatch", kSwatches - 2));
  for (const NavDirection way : {NavDirection::Down, NavDirection::Left, NavDirection::Right}) ui.LinkNav(pickId, way, pickId);
  names.Draw();
}

}  // namespace ssx::launcher
