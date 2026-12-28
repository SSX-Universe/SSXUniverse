#include "ssx/launcher/paint_screen.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kTools = 372.0f;  // the column on the left
constexpr float kGap = 8.0f;
constexpr float kTop = 168.0f;
constexpr float kBottom = 84.0f;  // for what the buttons do
constexpr float kColumn = 736.0f;  // how high the tools are where there is room
constexpr float kShapeRow = 54.0f;  // one more of them, for what has a shape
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

ui::WidgetId Id(const char* name, int index = 0) { return ui::HashId(name, index); }

}  // namespace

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

void PaintScreen::Open() {
  tool_ = Tool::Brush;
  zoom_ = 1.0f, middle_ = penAt_ = {0.5f, 0.5f};
  focusFirst_ = true;
  pen_ = penNew_ = penDown_ = moving_ = false;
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
  switch (tool_) {
    case Tool::Brush:
    case Tool::Eraser: {
      const float longer = std::max(static_cast<float>(sheet.Picture().width) * stretch_, static_cast<float>(sheet.Picture().height));
      sheet.Begin({.width = std::max(1.0f, longer * kWidest * static_cast<float>(width_ * width_) / 10000.0f), .opacity = opacity, .erase = tool_ == Tool::Eraser, .colour = colour, .stretch = stretch_});
      sheet.Line(at, at);
      last_ = at;
      break;
    }
    case Tool::Fill: sheet.Fill(at, colour, opacity); break;
    case Tool::Pick:
      if (PaintSheet::Rgb found; sheet.ColourAt(at, found)) SetColour(found), tool_ = Tool::Brush;
      break;
    default: break;
  }
}

void PaintScreen::Drag(PaintSheet& sheet, Vec2 at) {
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
  Ask asked = Ask::None;

  const auto text = [&](render::FontId font, float size, float x, float y, Color colour, const std::string& what, float room) {
    float px = size * s;
    if (const float w = canvas.MeasureText(font, px, what); w > room * s) px *= room * s / w;
    canvas.DrawTextBaseline(font, px, Vec2(x * s, f.CapBaseline(font, px, y * s)), colour, what);
  };

  // --- Along the top ---
  constexpr float kButtonW = 236.0f, kButtonH = 68.0f;
  const float buttonsX = f.W - detail::kIconMargin * 2.0f - detail::kIconSize - 3.0f * kButtonW - 2.0f * kGap;
  std::string name = studio.SheetName();
  for (char& c : name) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
  const float titleRoom = buttonsX - kMargin - 24.0f;
  text(theme_.fontBold, 60, kMargin, 62, theme_.textPrimary, "PAINT " + name, titleRoom);
  text(theme_.fontSemiBold, 26, kMargin, 118, theme_.textDim, std::format("{}  \xC2\xB7  {} x {}{}", studio.Name(), sheet->Picture().width, sheet->Picture().height, sheet->Changed() ? "  \xC2\xB7  Not saved" : sheet->WasSaved() ? std::format("  \xC2\xB7  Saved. Finalize {} makes it a mod.", studio.Thing()) : ""), titleRoom);
  const ui::WidgetId exportId = Id("paint_export"), closeId = Id("paint_close");
  if (ui::Button(ui, canvas, theme_, OpenId(), f.R(buttonsX, 34, kButtonW, kButtonH), "Open image", false)) asked = Ask::OpenImage;
  if (ui::Button(ui, canvas, theme_, exportId, f.R(buttonsX + kButtonW + kGap, 34, kButtonW, kButtonH), "Export image", false)) asked = Ask::ExportImage;
  if (ui::Button(ui, canvas, theme_, SaveId(), f.R(buttonsX + 2.0f * (kButtonW + kGap), 34, kButtonW, kButtonH), "Save image", true)) asked = Ask::SaveImage;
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
  ui.SetDefaultFocus(ToolId(tool_));
  const float shape = studio.SheetShape();
  const float k = std::min(1.0f, (f.H - kTop - kBottom) / (kColumn + (shape > 0.0f ? kShapeRow + kGap : 0.0f)));
  float y = kTop;
  const auto next = [&](float height) { const float at = y; y += (height + kGap) * k; return at; };
  const float third = (kTools - 2.0f * kGap) / 3.0f;
  static constexpr const char* kNames[] = {"Brush", "Eraser", "Fill", "Pick colour", "Move"};
  float rowY = next(58);
  for (int i = 0; i < static_cast<int>(Tool::Count); ++i) {
    if (i == 3) rowY = next(58);
    if (ui::Button(ui, canvas, theme_, ToolId(static_cast<Tool>(i)), f.R(kMargin + static_cast<float>(i % 3) * (third + kGap), rowY, third, 58 * k), kNames[i], tool_ == static_cast<Tool>(i))) tool_ = static_cast<Tool>(i);
  }
  const ui::WidgetId fitId = Id("paint_fit"), undoId = Id("paint_undo"), redoId = Id("paint_redo"), largerId = Id("paint_larger");
  if (ui::Button(ui, canvas, theme_, fitId, f.R(kMargin + 2.0f * (third + kGap), rowY, third, 58 * k), "Show all", false)) zoom_ = 1.0f;
  ui::SliderRow(ui, canvas, theme_, Id("paint_width"), f.R(kMargin, next(54), kTools, 54 * k), "Size", width_, 1, 100, 1, "");
  ui::SliderRow(ui, canvas, theme_, Id("paint_opacity"), f.R(kMargin, next(54), kTools, 54 * k), "Opacity", opacity_, 5, 100, 5, "%");
  const ui::WidgetId shapeId = Id("paint_shape");
  if (shape > 0.0f) ui::ToggleRow(ui, canvas, theme_, shapeId, f.R(kMargin, next(kShapeRow), kTools, kShapeRow * k), "Board shape", shaped_);

  y += 8.0f * k;
  const float colourY = next(54);
  const Color now = OfHue(static_cast<float>(hue_), static_cast<float>(strength_) / 100.0f, static_cast<float>(light_) / 100.0f);
  canvas.FillRect(f.R(kMargin, colourY, kTools, 54 * k), now, theme_.Round(10 * s));
  canvas.StrokeRect(f.R(kMargin, colourY, kTools, 54 * k), theme_.Ink(0.35f), 2 * s, theme_.Round(10 * s));
  ShadeRow(ui, canvas, Id("paint_hue"), f.R(kMargin, next(50), kTools, 50 * k), "Colour", hue_, 359, 4, 12, [](const PaintScreen&, float t) { return OfHue(t * 359.0f, 1.0f, 1.0f); });
  ShadeRow(ui, canvas, Id("paint_strength"), f.R(kMargin, next(50), kTools, 50 * k), "Strength", strength_, 100, 2, 1, [](const PaintScreen& p, float t) { return OfHue(static_cast<float>(p.hue_), t, static_cast<float>(p.light_) / 100.0f); });
  ShadeRow(ui, canvas, Id("paint_light"), f.R(kMargin, next(50), kTools, 50 * k), "Brightness", light_, 100, 2, 1, [](const PaintScreen& p, float t) { return OfHue(static_cast<float>(p.hue_), static_cast<float>(p.strength_) / 100.0f, t); });
  constexpr int kAcross = kSwatches / 2;
  const float swatchW = (kTools - static_cast<float>(kAcross - 1) * kGap) / static_cast<float>(kAcross);
  for (int i = 0; i < kSwatches; ++i) {
    if (i % kAcross == 0) rowY = next(44);
    const Rect at = f.R(kMargin + static_cast<float>(i % kAcross) * (swatchW + kGap), rowY, swatchW, 44 * k);
    const ui::Interaction ia = ui.Interact(Id("paint_swatch", i), at);
    canvas.FillRect(at, Color::Hex(kPalette[i]), theme_.Round(8 * s));
    if (ia.focused) canvas.StrokeRect(at, theme_.FillsFocus() ? theme_.focusFill : theme_.accent, 4 * s, theme_.Round(8 * s));
    if (ia.clicked) SetColour({static_cast<u8>(kPalette[i] >> 16 & 255), static_cast<u8>(kPalette[i] >> 8 & 255), static_cast<u8>(kPalette[i] & 255)});
  }
  y += 8.0f * k;
  const float lastY = next(58);
  bool undo = ui::Button(ui, canvas, theme_, undoId, f.R(kMargin, lastY, third, 58 * k), "Undo", false);
  bool redo = ui::Button(ui, canvas, theme_, redoId, f.R(kMargin + third + kGap, lastY, third, 58 * k), "Redo", false);
  if (ui::Button(ui, canvas, theme_, largerId, f.R(kMargin + 2.0f * (third + kGap), lastY, third, 58 * k), "2x size", false)) sheet->Enlarge();
  const ui::InputFrame& raw = ui.RawInput();
  if (ui.InteractionEnabled()) {
    undo = undo || raw.keyPressed == platform::Key::Z || (pen_ && raw.navPickUp && raw.keyPressed == platform::Key::Unknown);
    redo = redo || raw.keyPressed == platform::Key::Y;
    if (raw.keyPressed == platform::Key::LeftBracket) width_ = std::max(1, width_ - 2);
    if (raw.keyPressed == platform::Key::RightBracket) width_ = std::min(100, width_ + 2);
  }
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

  const ui::InputFrame& in = ui.Input();
  const ui::Interaction focus = ui.Interact(PictureId(), view.area, ui::InteractFlags::NavOnly);
  const ui::Interaction mouse = ui.Interact(Id("paint_mouse"), view.area, ui::InteractFlags::NoFocus);
  if (pen_ && (raw.navCancel || in.mousePressed || !ui.InteractionEnabled())) pen_ = penDown_ = false, sheet->End(), ui.SetKeyCapture(false);
  const auto part = [&](Vec2 p) { return Vec2((p.x - view.area.Center().x) / view.picture.w, (p.y - view.area.Center().y) / view.picture.h); };
  if (mouse.hovered && in.wheel != 0.0f) ZoomBy(std::pow(1.25f, in.wheel), part(in.mousePos)), place();
  if (mouse.hovered && in.mousePressed) {
    if (tool_ == Tool::Move) moving_ = true, grabbed_ = in.mousePos;
    else Press(*sheet, view.ToPicture(in.mousePos));
  } else if (!pen_ && in.mouseDown && moving_) {
    middle_ = {middle_.x - (in.mousePos.x - grabbed_.x) / view.picture.w, middle_.y - (in.mousePos.y - grabbed_.y) / view.picture.h};
    grabbed_ = in.mousePos;
    place();
  } else if (!pen_ && in.mouseDown) {
    Drag(*sheet, view.ToPicture(in.mousePos));
  }
  if (!in.mouseDown) {
    moving_ = false;
    if (!pen_) sheet->End();
  }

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
    if (raw.navAccept && tool_ != Tool::Move) Press(*sheet, at), penDown_ = true;
    else if (penDown_ && pen.held) Drag(*sheet, at);
    if (penDown_ && !pen.held) penDown_ = false, sheet->End();
  }

  canvas.FillRect(view.area, Color(0, 0, 0, 0.35f), theme_.Round(10 * s));
  const Rect shown(std::max(view.area.x, view.picture.x), std::max(view.area.y, view.picture.y), std::min(view.area.Right(), view.picture.Right()) - std::max(view.area.x, view.picture.x),
                   std::min(view.area.Bottom(), view.picture.Bottom()) - std::max(view.area.y, view.picture.y));
  if (const render::CanvasImage* picture = studio.SheetPicture()) {
    canvas.DrawImagePart(*picture, Rect((shown.x - view.picture.x) / view.picture.w, (shown.y - view.picture.y) / view.picture.h, shown.w / view.picture.w, shown.h / view.picture.h), shown);
  }
  if (pen_ || (focus.focused && ui.UsingNav())) canvas.StrokeRect(view.area, theme_.FillsFocus() ? theme_.focusFill : theme_.accent, 3 * s, theme_.Round(10 * s));
  if (pen_ || (mouse.hovered && !ui.UsingNav())) {
    const Vec2 at = pen_ ? Vec2(view.picture.x + penAt_.x * view.picture.w, view.picture.y + penAt_.y * view.picture.h) : in.mousePos;
    const bool brush = tool_ == Tool::Brush || tool_ == Tool::Eraser;
    const float longer = std::max(view.picture.w, view.picture.h);
    const float radius = brush ? std::max(3.0f * s, longer * kWidest * static_cast<float>(width_ * width_) / 20000.0f) : 9.0f * s;
    canvas.StrokeCircle(at, radius + 1.5f * s, Color(0, 0, 0, 0.8f), 1.5f * s);
    canvas.StrokeCircle(at, radius, Color(1, 1, 1, 0.95f), 1.5f * s);
    if (tool_ == Tool::Fill || tool_ == Tool::Brush) canvas.FillCircle(at, 3.0f * s, now);
  }

  // --- Ways between them that the nearest one wouldn't be ---
  using ui::NavDirection;
  for (const ui::WidgetId id : {ToolId(Tool::Fill), fitId, largerId, Id("paint_swatch", kAcross - 1), Id("paint_swatch", kSwatches - 1)}) ui.LinkNav(id, NavDirection::Right, PictureId());
  ui.LinkNav(PictureId(), NavDirection::Left, ToolId(tool_));
  ui.LinkNav(PictureId(), NavDirection::Up, SaveId());
  ui.LinkNav(PictureId(), NavDirection::Right, closeId);
  ui.LinkNav(PictureId(), NavDirection::Down, PictureId());
  for (const ui::WidgetId id : {OpenId(), exportId, SaveId(), closeId}) ui.LinkNav(id, NavDirection::Down, PictureId());
  ui.LinkNav(OpenId(), NavDirection::Left, ToolId(Tool::Fill));
  for (const Tool t : {Tool::Brush, Tool::Eraser, Tool::Fill}) ui.LinkNav(ToolId(t), NavDirection::Up, OpenId());
  ui.LinkNav(fitId, NavDirection::Down, Id("paint_width"));
  ui.LinkNav(ToolId(Tool::Pick), NavDirection::Down, Id("paint_width"));
  ui.LinkNav(ToolId(Tool::Move), NavDirection::Down, Id("paint_width"));
  ui.LinkNav(Id("paint_width"), NavDirection::Up, ToolId(Tool::Pick));
  ui.LinkNav(Id("paint_opacity"), NavDirection::Down, shape > 0.0f ? shapeId : Id("paint_hue"));
  ui.LinkNav(Id("paint_hue"), NavDirection::Up, shape > 0.0f ? shapeId : Id("paint_opacity"));
  if (shape > 0.0f) ui.LinkNav(shapeId, NavDirection::Down, Id("paint_hue")), ui.LinkNav(shapeId, NavDirection::Up, Id("paint_opacity"));
  ui.LinkNav(Id("paint_light"), NavDirection::Down, Id("paint_swatch", 0));
  for (int i = 0; i < kAcross; ++i) {
    ui.LinkNav(Id("paint_swatch", i), NavDirection::Up, Id("paint_light"));
    ui.LinkNav(Id("paint_swatch", i + kAcross), NavDirection::Down, i < 3 ? undoId : i < 5 ? redoId : largerId);
  }
  ui.LinkNav(undoId, NavDirection::Up, Id("paint_swatch", kAcross));
  ui.LinkNav(redoId, NavDirection::Up, Id("paint_swatch", kAcross + 3));
  ui.LinkNav(largerId, NavDirection::Up, Id("paint_swatch", kSwatches - 1));

  if (!pen_ && ui.Input().navCancel) asked = Ask::Leave;
  if (asked != Ask::None) sheet->End();
  return asked;
}

}  // namespace ssx::launcher
