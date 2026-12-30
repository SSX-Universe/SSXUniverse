#include "ssx/launcher/character_creator.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kWidth = 720.0f;
constexpr float kTabsTop = 236.0f;
constexpr float kTab = 58.0f;
constexpr float kTop = kTabsTop + kTab + 18.0f;
constexpr float kRow = 72.0f;
constexpr float kGap = 6.0f;
constexpr float kSide = 120.0f;  // a button beside a row
constexpr float kButton = 72.0f;
constexpr float kBottom = 74.0f;  // under the last button, for what the buttons do
constexpr float kThumb = 60.0f;

struct Rider {
  const LobbyGame* game = nullptr;
  const LobbyCharacter* who = nullptr;
};

Rider Find(const LobbyContent& content, const std::string& id) {
  for (const LobbyGame& g : content.games) {
    for (const LobbyCharacter& c : g.characters) {
      if (!id.empty() && c.contentId == id) return {&g, &c};
    }
  }
  return {};
}

// Those of a game that SSX Online has.
std::vector<const LobbyCharacter*> RidersOf(const LobbyContent& content, int game) {
  std::vector<const LobbyCharacter*> out;
  if (game < 0 || game >= static_cast<int>(content.games.size())) return out;
  for (const LobbyCharacter& c : content.games[static_cast<size_t>(game)].characters) {
    if (!c.contentId.empty()) out.push_back(&c);
  }
  return out;
}

}  // namespace

struct CharacterCreatorScreen::Frame : detail::ScreenFrame {
  // Text no wider than `room`, which a game's letters may need.
  void Say(render::FontId font, float size, float x, float y, Color colour, const std::string& what, float room, bool centred = false) const {
    float px = size * s;
    if (const float w = canvas.MeasureText(font, px, what); w > room * s) px *= room * s / w;
    const float at = centred ? x * s - canvas.MeasureText(font, px, what) * 0.5f : x * s;
    canvas.DrawTextBaseline(font, px, Vec2(at, CapBaseline(font, px, y * s)), colour, what);
  }
};

ui::WidgetId CharacterCreatorScreen::TabId(int tab) { return ui::HashId("creator_tab", tab); }
ui::WidgetId CharacterCreatorScreen::PieceId(int piece) { return ui::HashId("creator_piece", piece); }
ui::WidgetId CharacterCreatorScreen::DressId(int piece) { return ui::HashId("creator_dress", piece); }
ui::WidgetId CharacterCreatorScreen::PaintId(int piece) { return ui::HashId("creator_paint", piece); }
ui::WidgetId CharacterCreatorScreen::MeasureId(int measure) { return ui::HashId("creator_measure", measure); }
ui::WidgetId CharacterCreatorScreen::GameId(int game) { return ui::HashId("creator_game", game); }
ui::WidgetId CharacterCreatorScreen::RiderId(int index) { return ui::HashId("creator_rider", index); }
ui::WidgetId CharacterCreatorScreen::DoneId() { return ui::HashId("creator_done"); }
ui::WidgetId CharacterCreatorScreen::NameId() { return ui::HashId("creator_name"); }
ui::WidgetId CharacterCreatorScreen::SaveId() { return ui::HashId("creator_save"); }
ui::WidgetId CharacterCreatorScreen::CloseId() { return ui::HashId("creator_close"); }

void CharacterCreatorScreen::Open() {
  tab_ = piece_ = game_ = scroll_ = 0;
  picking_ = false;
  focusNext_ = PieceId(0);
  lastFocus_ = editing_ = ui::kNoWidget;
  keyboard_ = {};
}

void CharacterCreatorScreen::StopTyping(ui::Context& ui) {
  if (editing_ == ui::kNoWidget) return;
  editing_ = ui::kNoWidget;
  ui.SetKeyCapture(false);
  ui.SetTextInput(false);
}

void CharacterCreatorScreen::OpenRiders(int piece, const CreatorSource& creator, const LobbyContent& content) {
  piece_ = piece, picking_ = true, scroll_ = 0;
  const std::vector<CreatorSource::Piece>& pieces = creator.Pieces();
  const std::string& own = pieces[static_cast<size_t>(piece)].riderId;
  const std::string& shown = own.empty() ? pieces[0].riderId : own;
  for (size_t g = 0; g < content.games.size(); ++g) {
    const std::vector<const LobbyCharacter*> riders = RidersOf(content, static_cast<int>(g));
    const auto at = std::find_if(riders.begin(), riders.end(), [&](const LobbyCharacter* c) { return c->contentId == shown; });
    if (at == riders.end()) continue;
    game_ = static_cast<int>(g);
    focusNext_ = RiderId(own.empty() ? 0 : static_cast<int>(at - riders.begin()) + (piece > 0 ? 1 : 0));
    return;
  }
  game_ = 0, focusNext_ = GameId(0);
}

void CharacterCreatorScreen::CloseRiders() {
  picking_ = false;
  focusNext_ = PieceId(piece_);
}

void CharacterCreatorScreen::DrawRow(const Frame& f, float y, float width, float hot, bool chosen, const std::string& image, const std::string& name, const std::string& note) {
  const Rect rect = f.R(kMargin, y, width, kRow);
  f.canvas.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + (chosen ? 0.06f : 0.0f) + 0.05f * hot), hot), theme_.Round(10 * f.s));
  if (chosen) f.canvas.FillRect(f.R(kMargin, y + 14, 5, kRow - 28), theme_.accent, 2.5f * f.s);
  float x = kMargin + 14.0f;
  if (const render::CanvasImage* picture = image.empty() ? nullptr : f.canvas.LoadImageFile(image); picture && picture->width > 0 && picture->height > 0) {
    const float w = static_cast<float>(picture->width), h = static_cast<float>(picture->height), k = kThumb / std::max(w, h);
    f.canvas.DrawImage(*picture, f.R(x + (kThumb - w * k) * 0.5f, y + (kRow - h * k) * 0.5f, w * k, h * k));
  }
  x += kThumb + 18.0f;
  const float room = kMargin + width - 16.0f - x;
  f.Say(theme_.fontSemiBold, 30, x, note.empty() ? y + kRow * 0.5f : y + 24, theme_.OnRow(theme_.textPrimary, hot), name, room);
  if (!note.empty()) f.Say(theme_.fontRegular, 23, x, y + 52, theme_.OnRow(theme_.textDim, hot), note, room);
}

void CharacterCreatorScreen::DrawPieces(const Frame& f, CreatorSource& creator, const LobbyContent& content, Asked& asked) {
  ui::Context& ui = f.ui;
  const std::vector<CreatorSource::Piece>& pieces = creator.Pieces();
  const int count = static_cast<int>(pieces.size());
  int open = -1;
  for (int i = 0; i < count; ++i) {
    const CreatorSource::Piece& piece = pieces[static_cast<size_t>(i)];
    const float y = kTop + static_cast<float>(i) * (kRow + kGap), mainW = kWidth - (kSide + kGap) * 2.0f;
    const Rect rect = f.R(kMargin, y, mainW, kRow);
    const ui::Interaction ia = ui.Interact(PieceId(i), rect);
    if (ia.clicked) open = i;
    if (ia.focused) piece_ = i;
    const Rider rider = Find(content, piece.riderId.empty() ? pieces[0].riderId : piece.riderId);
    const std::string note = i > 0 && piece.riderId.empty() ? std::string("The body's own") : !rider.who ? std::string("A game that isn't installed") : rider.who->name + "  \xC2\xB7  " + rider.game->name;
    DrawRow(f, y, mainW, ui.Animate(PieceId(i) ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f), false, rider.who ? rider.who->image : std::string(), piece.name, note);
    if (ia.focused && ui.UsingNav() && !theme_.FillsFocus()) f.canvas.StrokeRect(rect, theme_.accent, 2 * f.s, theme_.Round(10 * f.s));
    if (ui::Button(ui, f.canvas, theme_, DressId(i), f.R(kMargin + mainW + kGap, y, kSide, kRow), "Outfit", false)) asked = {Ask::Dress, i};
    if (ui::Button(ui, f.canvas, theme_, PaintId(i), f.R(kMargin + mainW + kSide + kGap * 2.0f, y, kSide, kRow), "Paint", false)) asked = {Ask::Paint, i};
    if (ui.FocusedId() == DressId(i) || ui.FocusedId() == PaintId(i)) piece_ = i;
    ui.LinkNav(PieceId(i), ui::NavDirection::Up, i > 0 ? PieceId(i - 1) : TabId(0));
    ui.LinkNav(PieceId(i), ui::NavDirection::Down, i + 1 < count ? PieceId(i + 1) : NameId());
    ui.LinkNav(PieceId(i), ui::NavDirection::Right, DressId(i));
    ui.LinkNav(DressId(i), ui::NavDirection::Up, i > 0 ? DressId(i - 1) : TabId(1));
    ui.LinkNav(DressId(i), ui::NavDirection::Down, i + 1 < count ? DressId(i + 1) : NameId());
    ui.LinkNav(DressId(i), ui::NavDirection::Left, PieceId(i));
    ui.LinkNav(DressId(i), ui::NavDirection::Right, PaintId(i));
    ui.LinkNav(PaintId(i), ui::NavDirection::Up, i > 0 ? PaintId(i - 1) : TabId(1));
    ui.LinkNav(PaintId(i), ui::NavDirection::Down, i + 1 < count ? PaintId(i + 1) : NameId());
    ui.LinkNav(PaintId(i), ui::NavDirection::Left, DressId(i));
    ui.LinkNav(PaintId(i), ui::NavDirection::Right, CloseId());
  }
  if (open >= 0) OpenRiders(open, creator, content);
}

void CharacterCreatorScreen::DrawMeasures(const Frame& f, CreatorSource& creator) {
  ui::Context& ui = f.ui;
  const std::vector<CreatorSource::Measure> measures = creator.Measures();
  const int count = static_cast<int>(measures.size());
  for (int i = 0; i < count; ++i) {
    const CreatorSource::Measure& m = measures[static_cast<size_t>(i)];
    int percent = m.percent;
    if (ui::SliderRow(ui, f.canvas, theme_, MeasureId(i), f.R(kMargin, kTop + static_cast<float>(i) * (kRow + kGap), kWidth, kRow), m.name, percent, m.least, m.most, 1, "%")) creator.SetMeasure(i, percent);
    ui.LinkNav(MeasureId(i), ui::NavDirection::Up, i > 0 ? MeasureId(i - 1) : TabId(1));
    ui.LinkNav(MeasureId(i), ui::NavDirection::Down, i + 1 < count ? MeasureId(i + 1) : NameId());
  }
}

void CharacterCreatorScreen::DrawRiders(const Frame& f, CreatorSource& creator, const LobbyContent& content) {
  ui::Context& ui = f.ui;
  const int games = static_cast<int>(content.games.size());
  game_ = std::clamp(game_, 0, std::max(0, games - 1));
  const std::string chosen = creator.Pieces()[static_cast<size_t>(piece_)].riderId;
  const int own = piece_ > 0 ? 1 : 0;  // the row for the body's own

  std::vector<const LobbyCharacter*> riders = RidersOf(content, game_);
  const auto tab = [&](int i) { return GameId(std::clamp(i, 0, games - 1)); };
  const float tabW = kWidth / static_cast<float>(std::max(games, 1));
  f.canvas.FillRect(f.R(kMargin, kTabsTop, kWidth, kTab), theme_.Ink(0.04f), theme_.Round(10 * f.s));
  for (int i = 0; i < games; ++i) {
    const Rect rect = f.R(kMargin + tabW * static_cast<float>(i), kTabsTop, tabW, kTab);
    const ui::Interaction ia = ui.Interact(GameId(i), rect);
    if ((ia.clicked || (ia.focused && ui.UsingNav())) && i != game_) game_ = i, scroll_ = 0, riders = RidersOf(content, i);
    const float hot = ui.Animate(GameId(i) ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    f.canvas.FillRect(rect, theme_.RowFill(theme_.Ink((game_ == i ? 0.10f : 0.0f) + 0.06f * hot), hot), theme_.Round(10 * f.s));
    if (ia.focused && ui.UsingNav()) f.canvas.StrokeRect(rect, theme_.accent, 2 * f.s, theme_.Round(10 * f.s));
    f.Say(theme_.fontSemiBold, 26, kMargin + tabW * (static_cast<float>(i) + 0.5f), kTabsTop + kTab * 0.5f, theme_.OnRow(game_ == i || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot), content.games[static_cast<size_t>(i)].name, tabW - 20, true);
    if (ia.clicked && ui.AcceptedByNav(GameId(i))) focusNext_ = RiderId(0);
    ui.LinkNav(GameId(i), ui::NavDirection::Left, tab(i - 1));
    ui.LinkNav(GameId(i), ui::NavDirection::Right, i + 1 < games ? tab(i + 1) : CloseId());
    ui.LinkNav(GameId(i), ui::NavDirection::Up, GameId(i));
    ui.LinkNav(GameId(i), ui::NavDirection::Down, RiderId(scroll_));
  }

  const float doneY = f.H - kBottom - kButton, listH = doneY - 24.0f - kTop;
  const int count = static_cast<int>(riders.size()) + own, visible = std::max(1, static_cast<int>((listH + kGap) / (kRow + kGap)));
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(kMargin, kTop, kWidth, listH).Contains(in.mousePos)) scroll_ -= static_cast<int>(std::lround(in.wheel));
  if (const ui::WidgetId focus = ui.FocusedId(); focus != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (focus == RiderId(i)) scroll_ = std::clamp(scroll_, i - visible + 1, i);
    }
  }
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));
  for (int i = std::max(0, scroll_ - 1); i < std::min(count, scroll_ + visible + 1); ++i) {
    const bool shown = i >= scroll_ && i < scroll_ + visible;
    const float y = kTop + static_cast<float>(i - scroll_) * (kRow + kGap);
    const LobbyCharacter* who = i < own ? nullptr : riders[static_cast<size_t>(i - own)];
    const std::string id = who ? who->contentId : std::string();
    const Rect rect = f.R(kMargin, y, kWidth, kRow);
    const ui::Interaction ia = ui.Interact(RiderId(i), rect, shown ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    ui.LinkNav(RiderId(i), ui::NavDirection::Up, i > 0 ? RiderId(i - 1) : GameId(game_));
    ui.LinkNav(RiderId(i), ui::NavDirection::Down, i + 1 < count ? RiderId(i + 1) : DoneId());
    ui.LinkNav(RiderId(i), ui::NavDirection::Left, RiderId(i));
    ui.LinkNav(RiderId(i), ui::NavDirection::Right, CloseId());
    if (ia.clicked && id != chosen) creator.SetPiece(piece_, id);
    else if (ia.clicked && ui.AcceptedByNav(RiderId(i))) CloseRiders();  // pressed again: that is the one
    if (!shown) continue;
    const float hot = ui.Animate(RiderId(i) ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
    DrawRow(f, y, kWidth, hot, id == chosen, who ? who->image : std::string(), who ? who->name : std::string("The body's own"), {});
    if (ia.focused && ui.UsingNav() && !theme_.FillsFocus()) f.canvas.StrokeRect(rect, theme_.accent, 2 * f.s, theme_.Round(10 * f.s));
  }
  if (count > visible) ui::ScrollBar(ui, f.canvas, theme_, ui::HashId("creator_scroll"), f.R(kMargin + kWidth + 14, kTop, 8, listH), scroll_, visible, count);
  if (ui::Button(ui, f.canvas, theme_, DoneId(), f.R(kMargin, doneY, kWidth, kButton), "Done", true)) CloseRiders();
  ui.LinkNav(DoneId(), ui::NavDirection::Up, count > 0 ? RiderId(std::min(count, scroll_ + visible) - 1) : GameId(game_));
  ui.LinkNav(DoneId(), ui::NavDirection::Right, CloseId());
}

CharacterCreatorScreen::Asked CharacterCreatorScreen::Update(ui::Context& ui, render::Canvas& canvas, CreatorSource& creator, const LobbyContent& content) {
  const Frame f{detail::MakeFrame(ui, canvas)};
  detail::DrawBackground(f, theme_, true);
  Asked asked;

  // Accept from a controller, which no key came with, gets letters to choose from; keys and the mouse type into the box.
  const bool enabled = ui.InteractionEnabled();
  if (enabled && editing_ == ui::kNoWidget && !keyboard_.IsOpen() && ui.AcceptedByNav(NameId()) && ui.RawInput().keyPressed == platform::Key::Unknown) {
    keyboard_.Open(creator.CharacterName());
    ui.AddCue(ui::Cue::Accept);
    keyboardNew_ = true;  // from the next frame, so that this press doesn't type
  }
  const bool letters = keyboard_.IsOpen();
  if (letters) ui.SetInteractionEnabled(false);
  const bool back = !letters && ui.Input().navCancel && enabled;  // withheld while typing

  // Them, under everything else.
  const float left = kMargin + kWidth + 40.0f, stageH = f.H - 96.0f;
  const Rect stage = f.R(left, 0, f.W - left, stageH);
  if (const render::CanvasImage* picture = creator.Picture({f.W * f.s, stageH * f.s}, stage)) canvas.DrawImage(*picture, stage);

  if (focusNext_ != ui::kNoWidget) ui.SetFocus(std::exchange(focusNext_, ui::kNoWidget));
  const bool picking = picking_;
  ui.SetDefaultFocus(picking ? DoneId() : TabId(tab_));
  const std::string title = picking ? creator.Pieces()[static_cast<size_t>(piece_)].name : std::string();
  f.Say(theme_.fontBold, 72, kMargin, 110, theme_.textPrimary, "CHARACTER CREATOR (BETA)", kWidth);
  canvas.FillRect(f.R(kMargin, 156, 160, 6), theme_.accent, theme_.Round(3 * f.s));
  f.Say(theme_.fontSemiBold, 30, kMargin, 200, theme_.textDim, picking ? title + ": whose?" : std::string("Mix pieces of any rider from your games"), kWidth);

  if (picking) {
    DrawRiders(f, creator, content);
    if (back) CloseRiders();
  } else {
    canvas.FillRect(f.R(kMargin, kTabsTop, kWidth, kTab), theme_.Ink(0.04f), theme_.Round(10 * f.s));
    for (int i = 0; i < 2; ++i) {
      const Rect rect = f.R(kMargin + kWidth * 0.5f * static_cast<float>(i), kTabsTop, kWidth * 0.5f, kTab);
      const ui::Interaction ia = ui.Interact(TabId(i), rect);
      if (ia.clicked || (ia.focused && ui.UsingNav())) tab_ = i;
      const float hot = ui.Animate(TabId(i) ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
      canvas.FillRect(rect, theme_.RowFill(theme_.Ink((tab_ == i ? 0.10f : 0.0f) + 0.06f * hot), hot), theme_.Round(10 * f.s));
      if (tab_ == i) canvas.FillRect(Rect(rect.x + 20 * f.s, rect.y + rect.h - 6 * f.s, rect.w - 40 * f.s, 4 * f.s), theme_.OnRow(theme_.accent, hot), theme_.Round(2 * f.s));
      if (ia.focused && ui.UsingNav()) canvas.StrokeRect(rect, theme_.accent, 2 * f.s, theme_.Round(10 * f.s));
      f.Say(theme_.fontSemiBold, 28, kMargin + kWidth * (0.25f + 0.5f * static_cast<float>(i)), kTabsTop + kTab * 0.5f, theme_.OnRow(tab_ == i || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot), i == 0 ? "Pieces" : "Build", kWidth * 0.5f - 24, true);
      if (ia.clicked && ui.AcceptedByNav(TabId(i))) focusNext_ = i == 0 ? PieceId(0) : MeasureId(0);
      ui.LinkNav(TabId(i), ui::NavDirection::Left, TabId(0));
      ui.LinkNav(TabId(i), ui::NavDirection::Right, i == 0 ? TabId(1) : CloseId());
      ui.LinkNav(TabId(i), ui::NavDirection::Up, TabId(i));
      ui.LinkNav(TabId(i), ui::NavDirection::Down, i == 0 ? PieceId(0) : MeasureId(0));
    }
    if (tab_ == 0) DrawPieces(f, creator, content, asked);
    else DrawMeasures(f, creator);

    // --- Their name, and being done ---
    const float saveY = f.H - kBottom - kButton, nameY = saveY - 20.0f - kButton;
    const ui::WidgetId last = tab_ == 0 ? PieceId(static_cast<int>(creator.Pieces().size()) - 1) : MeasureId(static_cast<int>(creator.Measures().size()) - 1);
    f.Say(theme_.fontSemiBold, 26, kMargin, nameY - 24, theme_.textDim, "Name", kWidth);
    ui::TextField(ui, canvas, theme_, NameId(), f.R(kMargin, nameY, kWidth, kButton), creator.CharacterName(), "Give them a name", kNameMaxChars, editing_);
    if (ui::Button(ui, canvas, theme_, SaveId(), f.R(kMargin, saveY, kWidth, kButton), "Save character", true)) asked.what = Ask::Save;
    ui.LinkNav(NameId(), ui::NavDirection::Up, last);
    ui.LinkNav(NameId(), ui::NavDirection::Down, SaveId());
    ui.LinkNav(NameId(), ui::NavDirection::Right, CloseId());
    ui.LinkNav(SaveId(), ui::NavDirection::Up, NameId());
    ui.LinkNav(SaveId(), ui::NavDirection::Right, CloseId());
    if (back) asked.what = Ask::Leave;
  }
  lastFocus_ = ui.FocusedId();

  // --- Beside them ---
  const float room = f.W - left - kMargin;
  if (const std::string doing = creator.Doing(); !doing.empty()) f.Say(theme_.fontSemiBold, 28, left, f.H - 84.0f, theme_.textPrimary, doing, room);
  f.Say(theme_.fontRegular, 26, left, f.H - 48.0f, theme_.textDim, "Right stick or A and D: turn    Shoulder buttons or Q and E: closer", room);

  if (detail::CloseButton(f, theme_, CloseId(), f.R(f.W - detail::kIconMargin - detail::kIconSize, detail::kIconMargin, detail::kIconSize, detail::kIconSize))) asked.what = Ask::Leave;
  const ui::WidgetId beside = picking ? GameId(game_) : TabId(tab_);
  ui.LinkNav(CloseId(), ui::NavDirection::Left, beside);
  ui.LinkNav(CloseId(), ui::NavDirection::Down, beside);

  if (letters) {
    ui.SetInteractionEnabled(enabled);
    if (keyboardNew_) keyboardNew_ = false;
    else if (enabled && !keyboard_.Update(ui, canvas, theme_, "Name", creator.CharacterName(), kNameMaxChars)) ui.SetFocus(NameId());
  }
  if (asked.what != Ask::None || picking_) StopTyping(ui);
  creator.Typing(editing_ != ui::kNoWidget || keyboard_.IsOpen());
  return asked;
}

}  // namespace ssx::launcher
