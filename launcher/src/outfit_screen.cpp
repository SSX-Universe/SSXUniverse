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

std::string Upper(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

}  // namespace

ui::WidgetId OutfitScreen::RowId(int id) { return ui::HashId("outfit_row", id); }
ui::WidgetId OutfitScreen::CloseId() { return ui::HashId("outfit_close"); }
ui::WidgetId OutfitScreen::ResetId() { return ui::HashId("outfit_reset"); }
ui::WidgetId OutfitScreen::OneId() { return ui::HashId("outfit_one"); }

void OutfitScreen::Open() {
  open_ = {{OutfitSource::kTop, ""}};
  focusNext_ = ui::kNoWidget;
  focusFirst_ = true;
  scroll_ = 0;
  lastFocus_ = ui::kNoWidget;
  focusedRow_ = chosenRow_ = wornBefore_ = underneath_ = OutfitSource::kTop;
  over_ = 0;
  sure_ = false;
}

void OutfitScreen::OpenList(const OutfitSource::Row& row) {
  open_.push_back({row.id, row.name});
  focusFirst_ = true;
  scroll_ = 0;
  chosenRow_ = wornBefore_ = OutfitSource::kTop;
}

// The menu of the character's own game: what the launcher's does, laid out and shown by that one.
bool OutfitScreen::UpdateOwn(ui::Context& ui, render::Canvas& canvas, OutfitSource& outfits) {
  using Does = OutfitSource::Spot::Does;
  const Vec2 screen = ui.ScreenSize();
  const int list = open_.back().id;
  std::vector<OutfitSource::Row> rows = outfits.List(list);  // a copy: pressing one makes new ones
  const auto isWorn = [](const OutfitSource::Row& r) { return r.worn; };
  const auto wearing = std::find_if(rows.begin(), rows.end(), isWorn);
  const int worn = wearing != rows.end() ? wearing->id : OutfitSource::kTop;
  if (open_.size() <= over_) over_ = 0;
  // A list that came over the others (Spot::Does::Mods): one of lists, or of what is put on as it comes up.
  const bool above = over_ != 0, owners = above && !rows.empty() && rows.front().opens;
  const bool mods = above && !owners, modWorn = !above && wearing != rows.end() && wearing->mod;
  if (!above) std::erase_if(rows, [](const OutfitSource::Row& r) { return r.mod; });
  const bool oneByOne = outfits.OneByOne(list);
  const auto find = [&](int id) { return std::find_if(rows.begin(), rows.end(), [&](const OutfitSource::Row& r) { return r.id == id; }); };
  const auto back = [&] {
    if (open_.size() <= 1) return false;
    if (const int before = mods ? underneath_ : oneByOne ? wornBefore_ : OutfitSource::kTop; before != OutfitSource::kTop && before != chosenRow_) outfits.Press(before);
    focusedRow_ = above && open_.size() == over_ + 1 ? wasOn_ : list;
    focusNext_ = RowId(focusedRow_);
    chosenRow_ = wornBefore_ = OutfitSource::kTop;
    open_.pop_back();
    ui.AddCue(ui::Cue::Back);
    return true;
  };

  if (oneByOne) {
    if (find(chosenRow_) == rows.end()) {
      const auto under = std::find_if(rows.begin(), rows.end(), [](const OutfitSource::Row& r) { return r.under; });
      chosenRow_ = find(worn) != rows.end() ? worn : under != rows.end() ? under->id : rows.empty() ? OutfitSource::kTop : rows.front().id;
      wornBefore_ = worn;
    }
    ui.SetDefaultFocus(OneId());
    if (focusFirst_) ui.SetFocus(OneId());
  } else {
    if (find(focusedRow_) == rows.end() && focusedRow_ != OutfitSource::kLeave) focusedRow_ = above && worn != OutfitSource::kTop ? chosenRow_ = worn : rows.empty() ? OutfitSource::kTop : rows.front().id;
    ui.SetDefaultFocus(RowId(focusedRow_));
    if (focusFirst_ || focusNext_ != ui::kNoWidget) ui.SetFocus(RowId(focusedRow_));
  }
  focusFirst_ = false;
  focusNext_ = ui::kNoWidget;

  int step = 0;
  bool accept = false, leave = false, done = false, openMods = false;
  int modList = OutfitSource::kTop;
  if (oneByOne) {  // wherever the pointer is, this is what the keys are for
    const ui::Interaction ia = ui.Interact(OneId(), Rect(screen.x * 0.3f, 0, screen.x * 0.4f, screen.y * 0.2f), ui::InteractFlags::CaptureHorizontal);
    step += (ia.navRight ? 1 : 0) - (ia.navLeft ? 1 : 0);
    accept = ia.clicked;
  }
  int pressed = OutfitSource::kTop;
  Rect listed;  // where the rows are, if there are more of them
  bool more = false;
  for (const OutfitSource::Spot& spot : outfits.DrawOwn(canvas, screen, list, oneByOne ? chosenRow_ : focusedRow_)) {
    if (spot.does == Does::Row) {
      const ui::Interaction ia = ui.Interact(RowId(spot.row), spot.at, spot.shown ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
      if (!spot.shown) more = true;
      else if (listed.h <= 0.0f) listed = spot.at;
      else listed.h = spot.at.y + spot.at.h - listed.y;
      if (ia.focused) focusedRow_ = spot.row;
      if (ia.clicked) pressed = spot.row;
      continue;
    }
    if (spot.does == Does::Leave) {
      const ui::Interaction ia = ui.Interact(RowId(OutfitSource::kLeave), spot.at, ui::InteractFlags::None);
      if (ia.focused) focusedRow_ = OutfitSource::kLeave;
      if (ia.clicked) done = true;
      continue;
    }
    if (spot.does == Does::Mods) modList = spot.row;
    if (!ui.Interact(ui::HashId("outfit_spot", static_cast<int>(spot.does)), spot.at, ui::InteractFlags::NoFocus).clicked) continue;
    if (spot.does == Does::Previous) --step;
    if (spot.does == Does::Next) ++step;
    if (spot.does == Does::Back) leave = true;
    if (spot.does == Does::Accept) accept = true;
    if (spot.does == Does::Mods) openMods = true;
  }
  if (!oneByOne && accept && focusedRow_ == OutfitSource::kLeave) done = true;
  else if (!oneByOne && accept) pressed = focusedRow_;
  if (done) {
    ui.AddCue(ui::Cue::Accept);
    return false;
  }
  if (!oneByOne) {
    if (const ui::InputFrame& in = ui.Input(); more && in.wheel != 0.0f && listed.Contains(in.mousePos)) step = in.wheel > 0.0f ? -1 : 1;
    if (const auto at = find(focusedRow_); step != 0 && at != rows.end() && !(step < 0 ? at == rows.begin() : at + 1 == rows.end())) {
      focusedRow_ = (at + step)->id;
      ui.SetFocus(RowId(focusedRow_));
    }
  }

  if (leave || ui.Input().navCancel) return back();
  if (mods) {  // put on as they come up; what was on before comes back unless one is accepted
    if (pressed != OutfitSource::kTop) focusedRow_ = pressed;
    if (const auto at = find(focusedRow_); at != rows.end() && focusedRow_ != chosenRow_) {
      if (!at->worn) outfits.Press(at->id);
      chosenRow_ = focusedRow_;
    }
    if (pressed == OutfitSource::kTop) return true;
    // It stays on, and all that came over the others goes.
    open_.resize(over_);
    over_ = 0;
    focusedRow_ = open_.size() > 1 ? OutfitSource::kTop : wasOn_;
    chosenRow_ = wornBefore_ = OutfitSource::kTop;
    focusFirst_ = true;
    ui.AddCue(ui::Cue::Accept);
    return true;
  }
  if (modList != OutfitSource::kTop && (openMods || (ui.Input().navPickUp && ui.InteractionEnabled()))) {
    over_ = open_.size();
    underneath_ = worn;
    if (const auto on = find(focusedRow_); !oneByOne && on != rows.end() && on->opens) {  // of the list that it stands for
      for (const OutfitSource::Row& r : outfits.List(on->id)) underneath_ = r.worn && !r.opens ? r.id : underneath_;
    }
    wasOn_ = focusedRow_;
    focusedRow_ = OutfitSource::kTop;
    OpenList({.id = modList, .name = modList == OutfitSource::kMods ? "Mod Outfits" : "More Boards"});
    ui.AddCue(ui::Cue::Accept);
    return true;
  }
  if (oneByOne) {
    // On to the next one that can be worn, if there is one that way.
    if (step != 0 && modWorn && chosenRow_ != OutfitSource::kTop) {  // off with it first, to the one that stood in its place
      outfits.Press(chosenRow_);
      step = 0;
      ui.AddCue(ui::Cue::Change);
    }
    for (auto at = find(chosenRow_); step != 0 && at != rows.end();) {
      if (step < 0 ? at == rows.begin() : at + 1 == rows.end()) break;
      at += step < 0 ? -1 : 1;
      if (!at->allowed) continue;
      if (!at->worn) outfits.Press(at->id);
      chosenRow_ = at->id;
      ui.AddCue(ui::Cue::Change);
      break;
    }
    if (accept) {
      wornBefore_ = chosenRow_;  // it stays on
      back();
      ui.AddCue(ui::Cue::Accept);
    }
  } else if (const auto row = find(pressed); row != rows.end()) {
    if (row->opens) OpenList(*row);
    else if (row->allowed) outfits.Press(row->id);
  }
  return true;
}

bool OutfitScreen::Update(ui::Context& ui, render::Canvas& canvas, OutfitSource& outfits) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  if (open_.empty()) Open();
  // The setting can change while this is open, and what had the focus on one of the two may not be on the other.
  const bool own = outfits.OwnScreen() == OutfitSource::Own::There;
  if (std::exchange(wasOwn_, own) != own) focusFirst_ = true;
  if (own) return UpdateOwn(ui, canvas, outfits);
  if (outfits.OwnScreen() == OutfitSource::Own::Coming) {
    canvas.FillRect(f.R(0, 0, f.W, f.H), Color(0, 0, 0, 1));
    canvas.DrawTextBaseline(theme_.fontSemiBold, 32 * s, Vec2(kMargin * s, (f.H - kMargin) * s), Color(1, 1, 1, 0.7f), "Loading\xE2\x80\xA6");
    return !ui.Input().navCancel;
  }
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
  if (const render::CanvasImage* picture = outfits.Picture({f.W * s, f.H * s}, stage, open_.back().id, focusedRow_)) canvas.DrawImage(*picture, stage);

  text(theme_.fontBold, 80, kMargin, 110, theme_.textPrimary, Upper(outfits.Name()), kListWidth);
  canvas.FillRect(f.R(kMargin, 160, 160, 6), theme_.accent, theme_.Round(3 * s));
  text(theme_.fontSemiBold, 32, kMargin, 208, theme_.textDim, open_.size() > 1 ? open_.back().name : "Outfit", kListWidth);

  // The list.
  const std::vector<OutfitSource::Row>& rows = outfits.List(open_.back().id);
  const bool canReset = outfits.CanReset();
  const float listH = f.H - kListTop - kBottom - (canReset ? kRow + 18.0f : 0.0f);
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
  bool reset = false;
  focusedRow_ = OutfitSource::kTop;
  canvas.PushClip(view);
  ui.SetPointerArea(view);
  for (size_t i = 0; i < rows.size(); ++i) {
    const OutfitSource::Row& row = rows[i];
    const float y = kListTop + topOf(i) - static_cast<float>(scroll_);
    const Rect rect = f.R(kMargin, y, kListWidth, kRow);
    const ui::WidgetId id = RowId(row.id);
    const ui::Interaction ia = ui.Interact(id, rect);
    if (ia.clicked) pressed = static_cast<int>(i);
    if (ia.focused) focusedRow_ = row.id;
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
    text(theme_.fontSemiBold, 34, x, y + kRow * 0.5f, colour, row.name, end - (row.note.empty() ? 60.0f : 200.0f) - x);
    if (!row.note.empty()) text(theme_.fontRegular, 26, end - 180.0f, y + kRow * 0.5f, theme_.OnRow(theme_.textDim, hot).MulAlpha(strength), row.note, 130.0f);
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

  if (canReset) {
    if (ui.FocusedId() != ResetId()) sure_ = false;
    if (ui::Button(ui, canvas, theme_, ResetId(), f.R(kMargin, f.H - kBottom - kRow, kListWidth, kRow), sure_ ? "Press again to reset" : "Reset to the default outfit", false)) {
      if (sure_) reset = true;
      sure_ = !sure_;
    }
    for (size_t i = 0; i < rows.size(); ++i) ui.LinkNav(RowId(rows[i].id), ui::NavDirection::Down, i + 1 < rows.size() ? RowId(rows[i + 1].id) : ResetId());
    ui.LinkNav(ResetId(), ui::NavDirection::Up, rows.empty() ? CloseId() : RowId(rows.back().id));
    ui.LinkNav(ResetId(), ui::NavDirection::Down, ResetId());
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
      OpenList(row);
    } else if (row.allowed) {
      outfits.Press(row.id);
    }
  } else if (reset) {
    outfits.Reset();
  }
  return true;
}

}  // namespace ssx::launcher
