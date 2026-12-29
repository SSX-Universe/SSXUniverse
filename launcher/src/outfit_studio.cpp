#include "ssx/launcher/outfit_studio.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kWidth = 720.0f;
constexpr float kPageTop = 244.0f;
constexpr float kRow = 72.0f;
constexpr float kGap = 6.0f;
constexpr float kSide = 118.0f;  // the buttons beside a row
constexpr float kButton = 72.0f;
constexpr float kBottom = 74.0f;  // under Finalize outfit, for what the buttons do
constexpr float kThumb = 60.0f;
// Games have who is dressed stand to the right, beside their menus: this far across the screen. Their own picture has them
// in the middle, and larger.
constexpr float kStandAt = 0.67f;
constexpr float kNearer = 1.25f;

}  // namespace

ui::WidgetId OutfitStudioScreen::RowId(int row) { return ui::HashId("studio_row", row); }
ui::WidgetId OutfitStudioScreen::ExportId(int row) { return ui::HashId("studio_export", row); }
ui::WidgetId OutfitStudioScreen::ResetId(int row) { return ui::HashId("studio_reset", row); }
ui::WidgetId OutfitStudioScreen::ClothesId() { return ui::HashId("studio_clothes"); }
ui::WidgetId OutfitStudioScreen::PickIconId() { return ui::HashId("studio_icon_pick"); }
ui::WidgetId OutfitStudioScreen::CaptureIconId() { return ui::HashId("studio_icon_capture"); }
ui::WidgetId OutfitStudioScreen::RemoveIconId() { return ui::HashId("studio_icon_remove"); }
ui::WidgetId OutfitStudioScreen::IntoId() { return ui::HashId("studio_into"); }
ui::WidgetId OutfitStudioScreen::NameId() { return ui::HashId("studio_name"); }
ui::WidgetId OutfitStudioScreen::FinalizeId() { return ui::HashId("studio_finalize"); }
ui::WidgetId OutfitStudioScreen::CloseId() { return ui::HashId("studio_close"); }

void OutfitStudioScreen::Open() {
  row_ = scroll_ = 0;
  onIcon_ = false;
  lastFocus_ = editing_ = ui::kNoWidget;
  focusFirst_ = true;
  keyboard_ = {};
}

void OutfitStudioScreen::StopTyping(ui::Context& ui) {
  if (editing_ == ui::kNoWidget) return;
  editing_ = ui::kNoWidget;
  ui.SetKeyCapture(false);
  ui.SetTextInput(false);
}

const char* OutfitStudioScreen::AcceptName(const ui::Context& ui) const {
  if (keyboard_.IsOpen()) return "Type";
  return ui.FocusedId() == RowId(row_) ? "Paint" : "Select";
}

OutfitStudioScreen::Asked OutfitStudioScreen::Update(ui::Context& ui, render::Canvas& canvas, StudioSource& studio) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  detail::DrawBackground(f, theme_, true);
  if (studio.Posing()) {
    const float w = std::min(f.W, f.H * 16.0f / 9.0f), h = w * 9.0f / 16.0f;
    const Rect all = f.R((f.W - w) * 0.5f, (f.H - h) * 0.5f, w, h);
    const float nearer = studio.IsBoard() ? 1.08f : kNearer;  // a board fills the height already
    if (const render::CanvasImage* picture = studio.Picture({all.w * nearer, all.h * nearer}, Rect(all.w * (kStandAt * nearer - 0.5f), all.h * (nearer - 1.0f) * 0.5f, all.w, all.h), -1)) canvas.DrawImage(*picture, all);
    return {};
  }

  // Accept from a controller, which no key came with, gets letters to choose from; keys and the mouse type into the box.
  const bool enabled = ui.InteractionEnabled();
  if (enabled && editing_ == ui::kNoWidget && !keyboard_.IsOpen() && ui.AcceptedByNav(NameId()) && ui.RawInput().keyPressed == platform::Key::Unknown) {
    keyboard_.Open(studio.OutfitName());
    ui.AddCue(ui::Cue::Accept);
    keyboardNew_ = true;  // from the next frame, so that this press doesn't type
  }
  const bool letters = keyboard_.IsOpen();
  if (letters) ui.SetInteractionEnabled(false);

  // Text no wider than `room`, which a game's letters may need.
  const auto text = [&](render::FontId font, float size, float x, float y, Color colour, const std::string& what, float room) {
    float px = size * s;
    if (const float w = canvas.MeasureText(font, px, what); w > room * s) px *= room * s / w;
    canvas.DrawTextBaseline(font, px, Vec2(x * s, f.CapBaseline(font, px, y * s)), colour, what);
  };

  const char* const nameTitle = studio.IsBoard() ? "Board name" : studio.HasClothes() ? "Piece name" : "Outfit name";
  Asked asked;
  const std::vector<StudioSource::Texture>& rows = studio.Textures();
  const int count = static_cast<int>(rows.size());
  row_ = std::clamp(row_, 0, std::max(0, count - 1));
  const bool clothes = studio.HasClothes();
  const bool into = clothes && studio.HasPiece() && studio.Mods().size() > 1;  // there is more than a new one to choose
  const bool icon = clothes && studio.HasPiece() && count > 0;
  const float listTop = kPageTop + (clothes ? kButton + 18.0f : 0.0f);
  const float finalizeY = f.H - kBottom - kButton, intoY = finalizeY - 24.0f - kButton, nameY = (into ? intoY : finalizeY) - (into ? 12.0f : 24.0f) - kButton, listH = nameY - 52.0f - listTop - (icon ? kRow + kGap : 0.0f);
  const int visible = std::max(1, static_cast<int>((listH + kGap) / (kRow + kGap)));

  // Them, under everything else.
  const float left = kMargin + kWidth + 40.0f;
  const float stageH = f.H - 96.0f;  // over the lines under them
  const Rect stage = f.R(left, 0, f.W - left, stageH);
  if (const render::CanvasImage* picture = studio.Picture({f.W * s, stageH * s}, stage, count > 0 ? row_ : -1)) canvas.DrawImage(*picture, stage);

  text(theme_.fontBold, 80, kMargin, 110, theme_.textPrimary, studio.IsBoard() ? "BOARD STUDIO" : "OUTFIT STUDIO", kWidth);
  canvas.FillRect(f.R(kMargin, 160, 160, 6), theme_.accent, theme_.Round(3 * s));
  text(theme_.fontSemiBold, 32, kMargin, 208, theme_.textDim, studio.Name() + "  \xC2\xB7  " + studio.GameName(), kWidth);

  // --- What they are on ---
  if (clothes) {
    if (ui::Button(ui, canvas, theme_, ClothesId(), f.R(kMargin, kPageTop, kWidth, kButton), "Choose a piece", studio.NeedsPiece())) asked.what = Ask::Clothes;
    ui.LinkNav(ClothesId(), ui::NavDirection::Down, count > 0 ? RowId(0) : NameId());
    ui.LinkNav(ClothesId(), ui::NavDirection::Right, CloseId());
  }

  // --- The pictures ---
  if (focusFirst_ && count > 0) ui.SetFocus(RowId(0)), focusFirst_ = false;
  ui.SetDefaultFocus(count > 0 ? RowId(row_) : clothes ? ClothesId() : CloseId());
  const Rect view = f.R(kMargin - 6, listTop - 6, kWidth + 12, static_cast<float>(visible) * (kRow + kGap) + 6);
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && view.Contains(in.mousePos)) scroll_ -= static_cast<int>(std::lround(in.wheel));
  if (const ui::WidgetId focus = ui.FocusedId(); focus != lastFocus_) {
    lastFocus_ = focus;
    if (focus == PickIconId() || focus == CaptureIconId() || focus == RemoveIconId()) onIcon_ = true;
    for (int i = 0; i < count; ++i) {
      if (focus != RowId(i) && focus != ExportId(i) && focus != ResetId(i)) continue;
      row_ = i, onIcon_ = false;
      if (ui.UsingNav()) scroll_ = std::clamp(scroll_, i - visible + 1, i);
    }
  }
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));
  if (count > visible) ui::ScrollBar(ui, canvas, theme_, ui::HashId("studio_scroll"), f.R(kMargin + kWidth + 14, listTop, 8, listH), scroll_, visible, count);
  if (count == 0) text(theme_.fontSemiBold, 30, kMargin, listTop + 30, theme_.textDim, studio.NeedsPiece() ? "Choose which piece of their clothing to paint." : "Loading\xE2\x80\xA6", kWidth);
  const ui::WidgetId below = icon ? PickIconId() : NameId();
  for (int i = 0; i < count; ++i) {
    const StudioSource::Texture& t = rows[static_cast<size_t>(i)];
    const bool shown = i >= scroll_ && i < scroll_ + visible;
    const ui::InteractFlags flags = shown ? ui::InteractFlags::None : ui::InteractFlags::NavOnly;
    const float y = listTop + static_cast<float>(i - scroll_) * (kRow + kGap), mainW = kWidth - (t.own ? 2 : 1) * (kSide + kGap);
    const Rect rect = f.R(kMargin, y, mainW, kRow);
    const ui::Interaction ia = ui.Interact(RowId(i), rect, flags);
    if (ia.clicked) asked = {Ask::Choose, i}, row_ = i;
    ui.LinkNav(RowId(i), ui::NavDirection::Up, i > 0 ? RowId(i - 1) : clothes ? ClothesId() : RowId(i));
    ui.LinkNav(RowId(i), ui::NavDirection::Down, i + 1 < count ? RowId(i + 1) : below);
    if (!shown) continue;
    const float hot = ui.Animate(RowId(i) ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
    canvas.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + (row_ == i ? 0.05f : 0.0f) + 0.05f * hot), hot), theme_.Round(10 * s));
    if (ia.focused && ui.UsingNav() && !theme_.FillsFocus()) canvas.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    float x = kMargin + 10.0f;
    if (t.picture && t.picture->width > 0 && t.picture->height > 0) {
      const float w = static_cast<float>(t.picture->width), h = static_cast<float>(t.picture->height), k = kThumb / std::max(w, h);
      canvas.FillRect(f.R(x, y + (kRow - kThumb) * 0.5f, kThumb, kThumb), Color(0, 0, 0, 0.35f), theme_.Round(4 * s));
      canvas.DrawImage(*t.picture, f.R(x + (kThumb - w * k) * 0.5f, y + (kRow - h * k) * 0.5f, w * k, h * k));
    }
    x += kThumb + 18.0f;
    const float room = kMargin + mainW - 16.0f - x;
    text(theme_.fontSemiBold, 30, x, y + 24, theme_.OnRow(theme_.textPrimary, hot), t.name, room);
    text(theme_.fontRegular, 22, x, y + 52, theme_.OnRow(t.changed ? theme_.accent : t.wrong ? theme_.textPrimary : theme_.textDim, hot), t.note, room);
    if (ui::Button(ui, canvas, theme_, ExportId(i), f.R(kMargin + mainW + kGap, y, kSide, kRow), t.own ? "Open" : "Export", false)) asked = {Ask::Export, i};
    if (t.own && ui::Button(ui, canvas, theme_, ResetId(i), f.R(kMargin + mainW + 2 * kGap + kSide, y, kSide, kRow), "Reset", false)) asked = {Ask::Reset, i};
    ui.LinkNav(RowId(i), ui::NavDirection::Right, ExportId(i));
    ui.LinkNav(ExportId(i), ui::NavDirection::Left, RowId(i));
    ui.LinkNav(ExportId(i), ui::NavDirection::Right, t.own ? ResetId(i) : CloseId());
    ui.LinkNav(ExportId(i), ui::NavDirection::Up, i > scroll_ ? ExportId(i - 1) : i > 0 ? RowId(i - 1) : clothes ? ClothesId() : ExportId(i));
    ui.LinkNav(ExportId(i), ui::NavDirection::Down, i + 1 < std::min(count, scroll_ + visible) ? ExportId(i + 1) : i + 1 < count ? RowId(i + 1) : below);
    ui.LinkNav(ResetId(i), ui::NavDirection::Left, ExportId(i));
    ui.LinkNav(ResetId(i), ui::NavDirection::Right, CloseId());
    ui.LinkNav(ResetId(i), ui::NavDirection::Up, i > 0 ? RowId(i - 1) : clothes ? ClothesId() : ResetId(i));
    ui.LinkNav(ResetId(i), ui::NavDirection::Down, i + 1 < count ? RowId(i + 1) : below);
    if (asked.what == Ask::Reset && asked.row == i) ui.SetFocus(RowId(i));  // the button goes away
  }

  // --- What it is listed with ---
  if (icon) {
    const render::CanvasImage* const own = studio.Icon();
    const float y = listTop + static_cast<float>(std::min(count, visible)) * (kRow + kGap), mainW = kWidth - (own ? 3 : 2) * (kSide + kGap);
    canvas.FillRect(f.R(kMargin, y, mainW, kRow), theme_.RowFill(theme_.Ink(0.05f), 0.0f), theme_.Round(10 * s));
    float x = kMargin + 10.0f;
    canvas.FillRect(f.R(x, y + (kRow - kThumb) * 0.5f, kThumb, kThumb), Color(0, 0, 0, 0.35f), theme_.Round(4 * s));
    if (own) canvas.DrawImage(*own, f.R(x, y + (kRow - kThumb) * 0.5f, kThumb, kThumb));
    x += kThumb + 18.0f;
    const float iconRoom = kMargin + mainW - 16.0f - x;
    text(theme_.fontSemiBold, 30, x, y + 24, theme_.OnRow(theme_.textPrimary, 0.0f), "Icon", iconRoom);
    text(theme_.fontRegular, 22, x, y + 52, theme_.OnRow(own ? theme_.accent : theme_.textDim, 0.0f), own ? "Yours" : "The original piece's", iconRoom);
    float at = kMargin + mainW + kGap;
    const auto button = [&](ui::WidgetId id, const char* name, ui::WidgetId before, ui::WidgetId after) {
      const bool pressed = ui::Button(ui, canvas, theme_, id, f.R(at, y, kSide, kRow), name, false);
      at += kSide + kGap;
      ui.LinkNav(id, ui::NavDirection::Left, before);
      ui.LinkNav(id, ui::NavDirection::Right, after);
      ui.LinkNav(id, ui::NavDirection::Up, RowId(count - 1));
      ui.LinkNav(id, ui::NavDirection::Down, NameId());
      return pressed;
    };
    if (button(PickIconId(), "Pick", PickIconId(), CaptureIconId())) asked.what = Ask::PickIcon;
    if (button(CaptureIconId(), "Capture", PickIconId(), own ? RemoveIconId() : CloseId())) studio.CaptureIcon();
    if (own && button(RemoveIconId(), "Remove", CaptureIconId(), CloseId())) studio.RemoveIcon(), ui.SetFocus(PickIconId());  // the button goes away
  }

  // --- Its name, and being done ---
  text(theme_.fontSemiBold, 26, kMargin, nameY - 24, theme_.textDim, nameTitle, kWidth);
  ui::TextField(ui, canvas, theme_, NameId(), f.R(kMargin, nameY, kWidth, kButton), studio.OutfitName(), "Give it a name", kNameMaxChars, editing_);
  if (ui::Button(ui, canvas, theme_, FinalizeId(), f.R(kMargin, finalizeY, kWidth, kButton), std::string("Finalize ") + studio.Thing(), true)) asked.what = Ask::Finalize;
  if (into) {
    ui::OptionRow(ui, canvas, theme_, IntoId(), f.R(kMargin, intoY, kWidth, kButton), "Put it in", studio.Into(), studio.Mods());
    ui.LinkNav(IntoId(), ui::NavDirection::Up, NameId());
    ui.LinkNav(IntoId(), ui::NavDirection::Down, FinalizeId());
  }
  ui.LinkNav(NameId(), ui::NavDirection::Up, icon ? PickIconId() : count > 0 ? RowId(count - 1) : clothes ? ClothesId() : NameId());
  ui.LinkNav(NameId(), ui::NavDirection::Down, into ? IntoId() : FinalizeId());
  ui.LinkNav(NameId(), ui::NavDirection::Right, CloseId());
  ui.LinkNav(FinalizeId(), ui::NavDirection::Up, into ? IntoId() : NameId());
  ui.LinkNav(FinalizeId(), ui::NavDirection::Right, CloseId());

  // --- Beside them ---
  const float room = f.W - left - kMargin;
  if (const std::string doing = studio.Doing(); !doing.empty()) text(theme_.fontSemiBold, 28, left, f.H - 124.0f, theme_.textPrimary, doing, room);
  text(theme_.fontRegular, 26, left, f.H - 84.0f, theme_.textDim, onIcon_ && icon ? "The icon is what the piece has in the list of clothes. Capture takes it from how they stand now: turn them first." : "Press a texture to paint it, or export it for another program: it shows here when you save.", room);
  text(theme_.fontRegular, 26, left, f.H - 48.0f, theme_.textDim, "Right stick or A and D: turn    Shoulder buttons or Q and E: closer", room);

  if (detail::CloseButton(f, theme_, CloseId(), f.R(f.W - detail::kIconMargin - detail::kIconSize, detail::kIconMargin, detail::kIconSize, detail::kIconSize))) asked.what = Ask::Leave;
  ui.LinkNav(CloseId(), ui::NavDirection::Left, count > 0 ? RowId(row_) : NameId());
  ui.LinkNav(CloseId(), ui::NavDirection::Down, count > 0 ? RowId(row_) : NameId());
  if (!letters && ui.Input().navCancel) asked.what = Ask::Leave;  // withheld while typing

  if (letters) {
    ui.SetInteractionEnabled(enabled);
    if (keyboardNew_) keyboardNew_ = false;
    else if (enabled && !keyboard_.Update(ui, canvas, theme_, nameTitle, studio.OutfitName(), kNameMaxChars)) ui.SetFocus(NameId());
  }
  if (asked.what != Ask::None) StopTyping(ui);
  studio.Typing(editing_ != ui::kNoWidget || keyboard_.IsOpen());
  return asked;
}

}  // namespace ssx::launcher
