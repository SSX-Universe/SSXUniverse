#include "ssx/launcher/workshop_screen.h"

#include "screen_common.h"
#include "ssx/platform/png.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <sstream>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kBottom = 64.0f;
constexpr float kTabsTop = 148.0f;
constexpr float kTabHeight = 66.0f;
constexpr float kGamesTop = 222.0f;
constexpr float kGameHeight = 54.0f;
constexpr float kPageTop = 296.0f;
constexpr float kFilterHeight = 48.0f;  // over the list of mods
constexpr int kFilterOn = 1 + static_cast<int>(ModKind::Other) + 1, kFilterOff = kFilterOn + 1;
constexpr float kColumnGap = 36.0f;
constexpr float kGap = 10.0f;
constexpr float kRowHeight = 92.0f;
constexpr float kGrip = 60.0f;  // at the left of a row, to drag it by
constexpr float kCardGap = 16.0f;
constexpr float kCardText = 84.0f;  // under a card's picture
constexpr float kButtonHeight = 68.0f;
constexpr float kBackWidth = 260.0f;
constexpr float kBackHeight = 76.0f;

const char* const kDot = "  \xC2\xB7  ";
const char* const kPageNames[] = {"Mod List", "Outfit Studio", "Board Studio", "Characters (Beta)", "Music", "Levels", "Textures"};
const char* const kNothing[] = {"No mods yet", "Nobody to dress here", "No boards to make here yet", "", "No music mods yet", "No level mods yet", "No texture mods yet"};

// Red that can be read on this look's plates, which are light where its text is dark.
Color FaultColor(const ui::Theme& theme) {
  const Color t = theme.textPrimary;
  return t.r + t.g + t.b > 1.5f ? Color(1.0f, 0.42f, 0.36f, 1.0f) : Color(0.62f, 0.04f, 0.04f, 1.0f);
}

// Who made it and which version it is, as far as it says.
std::string ByLine(const WorkshopMod& m) {
  std::string line;
  for (const std::string* part : {&m.author, &m.version, &m.listedFromName}) line += (line.empty() || part->empty() ? "" : kDot) + *part;
  return line;
}

// The kinds in the order the filters have them.
constexpr std::pair<ModKind, const char*> kKindFilters[] = {{ModKind::Outfit, "Outfits"}, {ModKind::Board, "Boards"}, {ModKind::Music, "Music"},
                                                            {ModKind::Level, "Levels"}, {ModKind::Texture, "Textures"}, {ModKind::Other, "Other"}};

ui::WidgetId ActionId(int which) { return ui::HashId("workshop_action", which); }

}  // namespace

struct WorkshopFrame : detail::ScreenFrame {
  float listWidth = 0.0f, detailX = 0.0f, detailWidth = 0.0f, pageBottom = 0.0f;
  float listTop = kPageTop;  // of what is on the left

  enum class Side { Left, Right, Centre };
  // A line of text centred on `y` (virtual units, as `x` and `room`), made smaller if it is wider than `room`.
  void Say(render::FontId font, float px, float x, float y, float room, Color colour, const std::string& text, Side side = Side::Left) const {
    px *= s;
    if (const float w = canvas.MeasureText(font, px, text); w > room * s && w > 0.0f) px *= std::max(0.0f, room * s) / w;
    const float w = side == Side::Left ? 0.0f : canvas.MeasureText(font, px, text);
    canvas.DrawTextBaseline(font, px, Vec2(x * s - (side == Side::Right ? w : side == Side::Centre ? w * 0.5f : 0.0f), CapBaseline(font, px, y * s)), colour, text);
  }
};

ui::WidgetId WorkshopScreen::TabId(WorkshopPage page) { return ui::HashId("workshop_tab", static_cast<int>(page)); }
ui::WidgetId WorkshopScreen::ItemId(int index) { return ui::HashId("workshop_item", index); }
ui::WidgetId WorkshopScreen::GripId(int index) { return ui::HashId("workshop_grip", index); }
ui::WidgetId WorkshopScreen::GameTabId(int game) { return ui::HashId("workshop_game", game); }
ui::WidgetId WorkshopScreen::FilterId(int which) { return ui::HashId("workshop_filter", which); }
ui::WidgetId WorkshopScreen::DownloadId() { return ui::HashId("workshop_download"); }
ui::WidgetId WorkshopScreen::ImportId() { return ui::HashId("workshop_import"); }
ui::WidgetId WorkshopScreen::BackId() { return ui::HashId("workshop_back"); }

std::string WorkshopScreen::GameId() const {
  return game_ < static_cast<int>(content_.games.size()) ? content_.games[static_cast<size_t>(game_)].id : std::string();
}

void WorkshopScreen::SetContent(LobbyContent content) {
  const std::string game = GameId();
  content_ = std::move(content);
  if (!content_.games.empty()) content_.games.push_back({.id = kOnlineMods, .name = "SSX Online"});  // the last one: only the Mod List has it
  game_ = 0;
  for (size_t i = 0; i < content_.games.size(); ++i) {
    if (content_.games[i].id == game) game_ = static_cast<int>(i);
  }
}

void WorkshopScreen::SetMods(std::vector<WorkshopMod> mods) {
  const std::vector<Item> before = Items();
  const int mod = item_ < static_cast<int>(before.size()) ? before[static_cast<size_t>(item_)].mod : -1;
  const std::string shown = mod >= 0 ? mods_[static_cast<size_t>(mod)].id : std::string();
  mods_ = std::move(mods);
  Relate();
  if (shown.empty()) return;
  const std::vector<Item> now = Items();
  for (size_t i = 0; i < now.size(); ++i) {
    if (now[i].mod >= 0 && mods_[static_cast<size_t>(now[i].mod)].id == shown) item_ = static_cast<int>(i);
  }
}

void WorkshopScreen::Show(const std::string& gameId, const std::string& modId) {
  Open(gameId);
  if (GameId() != gameId) return;
  const std::vector<Item> items = Items();
  for (size_t i = 0; i < items.size(); ++i) {
    if (mods_[static_cast<size_t>(items[i].mod)].id == modId) focusNext_ = ItemId(item_ = scroll_ = static_cast<int>(i));  // Scroll keeps it to the list
  }
}

void WorkshopScreen::ShowCharacter(const std::string& contentId) {
  ShowPage(WorkshopPage::Characters);
  const std::vector<Item> items = Items();
  for (size_t i = 0; i < items.size(); ++i) {
    if (items[i].rider && items[i].rider->contentId == contentId) focusNext_ = ItemId(item_ = static_cast<int>(i));
  }
}

void WorkshopScreen::Open(const std::string& gameId, WorkshopPage page) {
  for (size_t i = 0; i < content_.games.size(); ++i) {
    if (content_.games[i].id == gameId) game_ = static_cast<int>(i);
  }
  page_ = page;
  if (page_ != WorkshopPage::Mods && GameId() == kOnlineMods) game_ = 0;
  SetFilter({}, {});
  focusNext_ = TabId(page);
}

void WorkshopScreen::ShowPage(WorkshopPage page) {
  if (page == page_) return;
  page_ = page;
  if (page_ != WorkshopPage::Mods && GameId() == kOnlineMods) game_ = 0;
  item_ = scroll_ = 0;
  sure_ = false;
  kept_.clear();
}

void WorkshopScreen::SetFilter(std::optional<ModKind> kind, std::optional<bool> on) {
  kind_ = kind;
  on_ = on;
  kept_.clear();
  item_ = scroll_ = 0;
  sure_ = false;
}

bool WorkshopScreen::PassesFilter(const WorkshopMod& mod) const {
  if (kind_ && mod.kind != *kind_) return false;
  return !on_ || mod.enabled == *on_ || std::find(kept_.begin(), kept_.end(), mod.id) != kept_.end();
}

bool WorkshopScreen::HasFilters() const {
  return page_ == WorkshopPage::Mods && std::any_of(mods_.begin(), mods_.end(), [&, game = GameId()](const WorkshopMod& m) { return m.gameId == game; });
}

std::vector<WorkshopScreen::Item> WorkshopScreen::Items() const {
  std::vector<Item> items;
  const std::string game = GameId();
  if (page_ == WorkshopPage::Outfits && game_ < static_cast<int>(content_.games.size())) {
    for (const LobbyCharacter& c : content_.games[static_cast<size_t>(game_)].characters) {
      if (!c.contentId.empty() && !c.extra) items.push_back({.rider = &c});
    }
  }
  if (page_ == WorkshopPage::Boards && game_ < static_cast<int>(content_.games.size())) {
    for (const LobbyBoard& b : content_.games[static_cast<size_t>(game_)].boards) items.push_back({.board = &b});
  }
  if (page_ == WorkshopPage::Characters && !content_.games.empty()) {
    items.push_back({.fresh = true});
    for (const LobbyCharacter& c : content_.customCharacters) items.push_back({.rider = &c});
  }
  if (page_ == WorkshopPage::Outfits || page_ == WorkshopPage::Boards || page_ == WorkshopPage::Characters) return items;  // to make them: what is made is on the list
  constexpr ModKind kKinds[] = {ModKind::Other, ModKind::Outfit, ModKind::Board, ModKind::Other, ModKind::Music, ModKind::Level, ModKind::Texture};
  int place = 0;
  for (size_t i = 0; i < mods_.size(); ++i) {
    if (mods_[i].gameId != game) continue;
    ++place;
    if (page_ == WorkshopPage::Mods ? PassesFilter(mods_[i]) : mods_[i].kind == kKinds[static_cast<size_t>(page_)]) items.push_back({.mod = static_cast<int>(i), .place = place});
  }
  return items;
}

void WorkshopScreen::Toggle(int mod) {
  WorkshopMod& m = mods_[static_cast<size_t>(mod)];
  if (!m.fault.empty()) return;
  m.enabled = !m.enabled;
  Relate();
  if (on_ && std::find(kept_.begin(), kept_.end(), m.id) == kept_.end()) kept_.push_back(m.id);
  asked_ = {Ask::Changed, m.id, m.gameId};
}

// From one place in the list to another, those between moving up by one. `items` is still right afterwards: it says which
// places among all games' mods are this game's.
void WorkshopScreen::MoveTo(const std::vector<Item>& items, int from, int to) {
  const auto at = [&](int i) -> WorkshopMod& { return mods_[static_cast<size_t>(items[static_cast<size_t>(i)].mod)]; };
  while (to > from && !at(to).fault.empty()) --to;  // what can't be used stays last
  for (; from < to; ++from) std::swap(at(from), at(from + 1));
  for (; from > to; --from) std::swap(at(from), at(from - 1));
  item_ = to;
  Relate();
}

bool WorkshopScreen::OnGrip(const ui::Context& ui) const {
  if (page_ != WorkshopPage::Mods) return false;
  for (int i = 0; i < static_cast<int>(mods_.size()); ++i) {
    if (ui.FocusedId() == GripId(i)) return true;
  }
  return false;
}

bool WorkshopScreen::OnMod(const ui::Context& ui) const {
  if (page_ != WorkshopPage::Mods || (ui.FocusedId() != ItemId(item_) && ui.FocusedId() != GripId(item_))) return false;
  const std::vector<Item> items = Items();
  return item_ < static_cast<int>(items.size()) && mods_[static_cast<size_t>(items[static_cast<size_t>(item_)].mod)].fault.empty();
}

const char* WorkshopScreen::AcceptName(const ui::Context& ui) const {
  if (Carrying()) return "Put down";
  if (OnGrip(ui)) return "Pick up";
  const std::vector<Item> items = Items();
  for (int i = 0; i < static_cast<int>(items.size()); ++i) {
    if (ui.FocusedId() != ItemId(i)) continue;
    const Item& item = items[static_cast<size_t>(i)];
    if (page_ == WorkshopPage::Characters) return item.fresh ? "Create character" : "Change";
    if (item.rider || item.board) return item.rider ? "Create outfit" : "Create board";
    if (!mods_[static_cast<size_t>(item.mod)].fault.empty()) return "Select";
    return mods_[static_cast<size_t>(item.mod)].enabled ? "Turn off" : "Turn on";
  }
  return "Select";
}

void WorkshopScreen::PickUp(const std::vector<Item>& items, int index, bool byPointer) {
  carried_ = mods_[static_cast<size_t>(items[static_cast<size_t>(index)].mod)].id;
  byPointer_ = byPointer;
  fromRow_ = byPointer;
  carriedFrom_ = item_ = index;
  edge_ = 0.0f;
  sure_ = false;
}

void WorkshopScreen::PutDown(const std::vector<Item>& items, bool keep) {
  const std::string id = std::exchange(carried_, {});
  if (!keep) MoveTo(items, item_, std::min(carriedFrom_, static_cast<int>(items.size()) - 1));
  else if (item_ != carriedFrom_) asked_ = {Ask::Changed, id, GameId()};
  focusNext_ = fromRow_ ? ItemId(item_) : GripId(item_);
}

// Moves the mod that is being carried to where it is held. Which of `items` it is, or -1 if nothing is.
int WorkshopScreen::Carry(const WorkshopFrame& f, const std::vector<Item>& items, float rowHeight, int visible) {
  if (carried_.empty()) return -1;
  const ui::InputFrame& in = f.ui.Input();
  const int count = static_cast<int>(items.size());
  int held = -1;
  for (int i = 0; i < count; ++i) {
    if (mods_[static_cast<size_t>(items[static_cast<size_t>(i)].mod)].id == carried_) held = i;
  }
  if (held < 0) return carried_.clear(), -1;  // it went meanwhile
  item_ = held;
  int to = -1;
  if (byPointer_ && in.mouseDown) {
    const float pitch = rowHeight + kGap, last = f.pageBottom - rowHeight, top = in.mousePos.y / f.s - grabbed_;
    const int way = top < f.listTop - rowHeight * 0.25f ? -1 : top > last + rowHeight * 0.25f ? 1 : 0;
    edge_ = way == 0 ? 0.0f : edge_ + f.ui.DeltaTime() * 7.0f;
    if (edge_ >= 1.0f) edge_ = 0.0f, scroll_ = std::clamp(scroll_ + way, 0, std::max(0, count - visible));
    heldTop_ = std::clamp(top, f.listTop, last);
    to = std::clamp(scroll_ + static_cast<int>(std::lround((heldTop_ - f.listTop) / pitch)), 0, count - 1);
  } else if (!byPointer_ && f.ui.UsingNav()) {
    for (int i = 0; i < count; ++i) {
      if (f.ui.FocusedId() == GripId(i)) to = i;
    }
  }
  if (!f.ui.InteractionEnabled() || to < 0) return PutDown(items, true), -1;
  if (to != held) {
    MoveTo(items, held, to);
    if (item_ != held) f.ui.AddCue(ui::Cue::Move);
  }
  return item_;
}

bool WorkshopScreen::Update(ui::Context& ui, render::Canvas& canvas) {
  WorkshopFrame f{detail::MakeFrame(ui, canvas)};
  const float s = f.s;
  detail::DrawBackground(f, theme_, true);
  f.detailWidth = std::min(560.0f, (f.W - 2 * kMargin) * 0.36f);
  f.detailX = f.W - kMargin - f.detailWidth;
  f.listWidth = f.detailX - kColumnGap - kMargin;
  f.pageBottom = f.H - kBottom - kBackHeight - 28.0f;

  // A kind that the game has none of, or none any more, would leave the list empty.
  if (kind_ && std::none_of(mods_.begin(), mods_.end(), [&, game = GameId()](const WorkshopMod& m) { return m.gameId == game && m.kind == *kind_; })) SetFilter({}, on_);

  constexpr int kPages = kWorkshopPages;
  if (const int step = (ui.Input().navNextTab ? 1 : 0) - (ui.Input().navPrevTab ? 1 : 0); step != 0 && ui.InteractionEnabled() && !Carrying()) {
    ShowPage(static_cast<WorkshopPage>((static_cast<int>(page_) + step + kPages) % kPages));
    focusNext_ = !Items().empty() ? ItemId(0) : HasGames() ? GameTabId(game_) : TabId(page_);
    ui.AddCue(ui::Cue::Move);
  }
  // Square picks up the mod that has the focus, wherever on its row that is, and puts it down again.
  if (ui.Input().navPickUp && ui.InteractionEnabled() && !Dragging()) {
    if (const std::vector<Item> list = Items(); Carrying()) {
      PutDown(list, true);
      ui.AddCue(ui::Cue::Accept);
    } else if (OnMod(ui)) {
      PickUp(list, item_, false);
      fromRow_ = true;
      focusNext_ = GripId(item_);
      ui.AddCue(ui::Cue::Accept);
    }
  }
  if (focusNext_ != ui::kNoWidget) ui.SetFocus(std::exchange(focusNext_, ui::kNoWidget));
  ui.SetDefaultFocus(TabId(page_));

  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, 92 * s)), theme_.textPrimary, "WORKSHOP");

  std::vector<Item> items = Items();
  item_ = std::clamp(item_, 0, std::max(0, static_cast<int>(items.size()) - 1));
  DrawTabs(f);
  if (page_ != WorkshopPage::Characters) DrawGames(f);
  else if (!content_.games.empty())
    f.Say(theme_.fontRegular, 28, kMargin, kGamesTop + kGameHeight * 0.5f, f.W - 2 * kMargin, theme_.textDim, "Made of pieces of any rider from your games, to ride in SSX Online. You pick them there under Character, Custom.");
  if (HasFilters()) DrawFilters(f), f.listTop = kPageTop + kFilterHeight + 14.0f;
  items = Items();  // of the page and game it is now
  item_ = std::clamp(item_, 0, std::max(0, static_cast<int>(items.size()) - 1));
  const bool online = GameId() == kOnlineMods;
  if (content_.games.empty()) {
    f.Say(theme_.fontSemiBold, 34, f.W * 0.5f, kPageTop + 150, f.W - 2 * kMargin, theme_.textPrimary, "No games installed", WorkshopFrame::Side::Centre);
  } else if (items.empty() && HasFilters()) {
    f.Say(theme_.fontSemiBold, 34, kMargin + f.listWidth * 0.5f, kPageTop + 200, f.listWidth, theme_.textPrimary, on_ && *on_ ? "None of these are on" : "None of these are off", WorkshopFrame::Side::Centre);
  } else if (items.empty()) {
    f.Say(theme_.fontSemiBold, 34, kMargin + (f.W - 2 * kMargin) * 0.5f, kPageTop + 150, f.W - 2 * kMargin, theme_.textPrimary, online ? "No outfit or board mods yet" : kNothing[static_cast<int>(page_)], WorkshopFrame::Side::Centre);
    if (page_ != WorkshopPage::Outfits && page_ != WorkshopPage::Boards)
      f.Say(theme_.fontRegular, 28, kMargin + (f.W - 2 * kMargin) * 0.5f, kPageTop + 200, f.W - 2 * kMargin, theme_.textDim,
          online ? "The outfit and board mods in your games' lists are shown here. Mods that change a game's files can't be used in SSX Online." : "Drop a mod's zip or folder on this window to add it.",
          WorkshopFrame::Side::Centre);
  } else {
    if (page_ == WorkshopPage::Mods) DrawList(f, items);
    else DrawGrid(f, items);
    DrawDetails(f, items);
  }

  const float y = f.H - kBottom - kBackHeight;
  const bool downloads = page_ == WorkshopPage::Mods;
  int on = 0;
  for (const WorkshopMod& m : mods_) on += m.gameId == GameId() && m.enabled ? 1 : 0;
  const float room = f.W - 2 * kMargin - (downloads ? 4 : 2) * (kBackWidth + 20) - 40;
  const std::string count = on == 1 ? "1 mod is on." : std::format("{} mods are on.", on);
  f.Say(theme_.fontRegular, 26, kMargin, y + kBackHeight * 0.5f, room, theme_.textDim,
        !note_.empty() || page_ == WorkshopPage::Outfits || page_ == WorkshopPage::Boards || page_ == WorkshopPage::Characters ? note_ : online ? count + " Outfits, boards and textures can be used here." : room < 450 ? count : count + " Drop a mod's zip or folder on this window to add it.");
  const ui::WidgetId folder = ui::HashId("workshop_folder"), up = items.empty() ? AboveItems() : ItemId(item_);
  if (downloads) {
    if (ui::Button(ui, canvas, theme_, DownloadId(), f.R(f.W - kMargin - 4 * kBackWidth - 60, y, kBackWidth, kBackHeight), "Download mods", false)) asked_ = {Ask::Download, {}};
    ui.LinkNav(DownloadId(), ui::NavDirection::Up, up);
    ui.LinkNav(DownloadId(), ui::NavDirection::Left, up);
    ui.LinkNav(DownloadId(), ui::NavDirection::Right, ImportId());
    if (ui::Button(ui, canvas, theme_, ImportId(), f.R(f.W - kMargin - 3 * kBackWidth - 40, y, kBackWidth, kBackHeight), "Import mods", false)) asked_ = {Ask::Import, {}};
    ui.LinkNav(ImportId(), ui::NavDirection::Up, up);
    ui.LinkNav(ImportId(), ui::NavDirection::Left, DownloadId());
    ui.LinkNav(ImportId(), ui::NavDirection::Right, folder);
  }
  if (ui::Button(ui, canvas, theme_, folder, f.R(f.W - kMargin - 2 * kBackWidth - 20, y, kBackWidth, kBackHeight), "Mods folder", false)) asked_ = {Ask::OpenFolder, {}};
  bool leave = ui::Button(ui, canvas, theme_, BackId(), f.R(f.W - kMargin - kBackWidth, y, kBackWidth, kBackHeight), "Back", false);
  if (ui.Input().navCancel && ui.InteractionEnabled() && Carrying()) {
    PutDown(items, false);  // where it was
  } else if (ui.Input().navCancel && ui.InteractionEnabled()) {
    // From something on the right to what it is about, as everywhere: one level up.
    const bool acting = ui.FocusedId() == ActionId(0) || ui.FocusedId() == ActionId(1) || OnGrip(ui);
    if (acting && ui.UsingNav()) focusNext_ = up;
    else leave = true;
  }
  ui.LinkNav(folder, ui::NavDirection::Up, up);
  ui.LinkNav(folder, ui::NavDirection::Left, downloads ? ImportId() : up);
  ui.LinkNav(folder, ui::NavDirection::Right, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Left, folder);
  ui.LinkNav(BackId(), ui::NavDirection::Up, items.empty() ? AboveItems() : ActionId(0));
  if (HasGames()) ui.LinkNav(GameTabId(game_), ui::NavDirection::Down, HasFilters() ? AboveItems() : items.empty() ? BackId() : ItemId(item_));
  if (HasFilters()) {
    for (int i = 0; i <= kFilterOff; ++i) ui.LinkNav(FilterId(i), ui::NavDirection::Down, items.empty() ? BackId() : ItemId(item_));
  }
  lastFocus_ = ui.FocusedId();
  return !leave;
}

// What is over the mods for a controller: the filter that is chosen, or the selected game's tab.
ui::WidgetId WorkshopScreen::AboveItems() const {
  if (HasFilters()) return FilterId(kind_ ? 1 + static_cast<int>(*kind_) : 0);
  return HasGames() ? GameTabId(game_) : TabId(page_);
}

// One tab of a bar right across the page, of `count`.
ui::Interaction WorkshopScreen::BarTab(const WorkshopFrame& f, ui::WidgetId id, int index, int count, float top, float height, float px, const std::string& name, bool shown) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, tabW = (f.W - 2 * kMargin) / static_cast<float>(count);
  const Rect rect = f.R(kMargin + tabW * static_cast<float>(index), top, tabW, height);
  const ui::Interaction ia = ui.Interact(id, rect);
  const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
  c.FillRect(rect, theme_.RowFill(theme_.Ink((shown ? 0.10f : 0.0f) + 0.06f * hot), hot), theme_.Round(12 * s));
  if (shown) c.FillRect(Rect(rect.x + 20 * s, rect.y + rect.h - 6 * s, rect.w - 40 * s, 5 * s), theme_.OnRow(theme_.accent, hot), theme_.Round(2.5f * s));
  if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(12 * s));
  f.Say(theme_.fontSemiBold, px, (rect.x + rect.w * 0.5f) / s, top + height * 0.5f, tabW - 24, theme_.OnRow(shown || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot), name,
        WorkshopFrame::Side::Centre);
  return ia;
}

void WorkshopScreen::DrawTabs(const WorkshopFrame& f) {
  ui::Context& ui = f.ui;
  constexpr int kPages = kWorkshopPages;
  f.canvas.FillRect(f.R(kMargin, kTabsTop, f.W - 2 * kMargin, kTabHeight), theme_.Ink(0.05f), theme_.Round(12 * f.s));
  const WorkshopPage before = page_;
  for (int i = 0; i < kPages; ++i) {
    const auto page = static_cast<WorkshopPage>(i);
    const ui::Interaction ia = BarTab(f, TabId(page), i, kPages, kTabsTop, kTabHeight, 32, kPageNames[i], before == page);
    if (ia.clicked || (ia.focused && ui.UsingNav())) ShowPage(page);
    if (ia.clicked && ui.AcceptedByNav(TabId(page))) focusNext_ = HasGames() ? GameTabId(game_) : Items().empty() ? TabId(page) : ItemId(0);
    if (i > 0) ui.LinkNav(TabId(page), ui::NavDirection::Left, TabId(static_cast<WorkshopPage>(i - 1)));
    if (i + 1 < kPages) ui.LinkNav(TabId(page), ui::NavDirection::Right, TabId(static_cast<WorkshopPage>(i + 1)));
    ui.LinkNav(TabId(page), ui::NavDirection::Down, HasGames() ? GameTabId(game_) : Items().empty() ? BackId() : ItemId(0));
  }
}

// Every installed game: the mods and riders under it are the selected one's.
void WorkshopScreen::DrawGames(const WorkshopFrame& f) {
  ui::Context& ui = f.ui;
  const int count = static_cast<int>(content_.games.size()) - (page_ == WorkshopPage::Mods ? 0 : 1), before = game_;
  if (count <= 0) return;
  f.canvas.FillRect(f.R(kMargin, kGamesTop, f.W - 2 * kMargin, kGameHeight), theme_.Ink(0.03f), theme_.Round(12 * f.s));
  for (int i = 0; i < count; ++i) {
    const ui::Interaction ia = BarTab(f, GameTabId(i), i, count, kGamesTop, kGameHeight, 28, content_.games[static_cast<size_t>(i)].name, before == i);
    if ((ia.clicked || (ia.focused && ui.UsingNav())) && i != game_) game_ = i, SetFilter(kind_, on_);
    if (ia.clicked && ui.AcceptedByNav(GameTabId(i)) && !Items().empty()) focusNext_ = ItemId(0);
    ui.LinkNav(GameTabId(i), ui::NavDirection::Left, GameTabId(std::max(i - 1, 0)));
    ui.LinkNav(GameTabId(i), ui::NavDirection::Right, GameTabId(std::min(i + 1, count - 1)));
    ui.LinkNav(GameTabId(i), ui::NavDirection::Up, TabId(page_));
  }
}

// Over the list: buttons for all of the game's mods or those of one kind, for each kind it has, and at the right for those
// that are on or off, which another press takes back.
void WorkshopScreen::DrawFilters(const WorkshopFrame& f) {
  struct Filter {
    int id;
    std::string name;
    bool chosen;
    float width = 0.0f;
  };
  int all = 0, of[static_cast<size_t>(ModKind::Other) + 1] = {};
  for (const WorkshopMod& m : mods_) {
    if (m.gameId == GameId()) ++all, ++of[static_cast<size_t>(m.kind)];
  }
  std::vector<Filter> filters = {{0, std::format("All {}", all), !kind_}};
  for (const auto& [kind, name] : kKindFilters) {
    if (const int n = of[static_cast<size_t>(kind)]; n > 0) filters.push_back({1 + static_cast<int>(kind), std::format("{} {}", name, n), kind_ == kind});
  }
  filters.push_back({kFilterOn, "On", on_ == true});
  filters.push_back({kFilterOff, "Off", on_ == false});

  constexpr float kPx = 25.0f, kPad = 22.0f, kBetween = 10.0f;
  float wide = kBetween * static_cast<float>(filters.size());
  for (Filter& filter : filters) wide += filter.width = std::max(70.0f, f.canvas.MeasureText(theme_.fontSemiBold, kPx * f.s, filter.name) / f.s + 2 * kPad);
  const float k = std::min(1.0f, f.listWidth / wide);
  ui::Context& ui = f.ui;
  float x = kMargin;
  for (size_t i = 0; i < filters.size(); ++i) {
    const Filter& filter = filters[i];
    if (filter.id == kFilterOn) x = kMargin + f.listWidth - (filter.width + kBetween + filters[i + 1].width) * k;
    const Rect rect = f.R(x, kPageTop, filter.width * k, kFilterHeight);
    const ui::Interaction ia = ui.Interact(FilterId(filter.id), rect);
    const float hot = ui.Animate(FilterId(filter.id) ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    const Rect line = f.R(x + 14, kPageTop + kFilterHeight - 5, filter.width * k - 28, 4);
    f.canvas.FillRect(rect, theme_.RowFill(theme_.Ink((filter.chosen ? 0.14f : 0.05f) + 0.06f * hot), hot), theme_.Round(10 * f.s));
    if (filter.chosen) f.canvas.FillRect(line, theme_.OnRow(theme_.accent, hot), theme_.Round(2 * f.s));
    if (ia.focused && ui.UsingNav()) f.canvas.StrokeRect(rect, theme_.accent, 2 * f.s, theme_.Round(10 * f.s));
    f.Say(theme_.fontSemiBold, kPx, x + filter.width * k * 0.5f, kPageTop + kFilterHeight * 0.5f, (filter.width - 16) * k, theme_.OnRow(filter.chosen || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot),
          filter.name, WorkshopFrame::Side::Centre);
    ui.LinkNav(FilterId(filter.id), ui::NavDirection::Up, GameTabId(game_));
    ui.LinkNav(FilterId(filter.id), ui::NavDirection::Left, FilterId(filters[i > 0 ? i - 1 : 0].id));
    ui.LinkNav(FilterId(filter.id), ui::NavDirection::Right, FilterId(filters[std::min(i + 1, filters.size() - 1)].id));
    if (ia.clicked && !Carrying()) {
      if (const bool on = filter.id == kFilterOn; on || filter.id == kFilterOff) SetFilter(kind_, on_ == on ? std::optional<bool>() : on);
      else SetFilter(filter.id == 0 ? std::optional<ModKind>() : static_cast<ModKind>(filter.id - 1), on_);
    }
    x += (filter.width + kBetween) * k;
  }
}

void WorkshopScreen::Scroll(const WorkshopFrame& f, int lines, int visible, int columns, int count) {
  if (const ui::InputFrame& in = f.ui.Input(); in.wheel != 0.0f && f.R(kMargin, f.listTop, f.listWidth, f.pageBottom - f.listTop).Contains(in.mousePos)) {
    scroll_ -= static_cast<int>(std::lround(in.wheel));
  }
  if (f.ui.FocusedId() != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (f.ui.FocusedId() == ItemId(i) || f.ui.FocusedId() == GripId(i)) scroll_ = std::clamp(scroll_, i / columns - visible + 1, i / columns);
    }
  }
  scroll_ = std::clamp(scroll_, 0, std::max(0, lines - visible));
}

// The switch at the right of a mod; whether it was clicked. With a controller the mod itself is pressed.
bool WorkshopScreen::DrawSwitch(const WorkshopFrame& f, float right, float middle, bool on, int index, ui::WidgetId slide, float hot) {
  constexpr float kW = 64.0f, kH = 34.0f;
  const float s = f.s, slid = f.ui.Animate(slide, on ? 1.0f : 0.0f);
  const Rect at = f.R(right - kW, middle - kH * 0.5f, kW, kH);
  const Color off = theme_.OnRow(theme_.Ink(0.22f), hot), lit = theme_.FillsFocus() ? Color::Lerp(theme_.accent, theme_.focusText.WithAlpha(0.45f), hot) : theme_.accent;
  f.canvas.FillRect(at, Color::Lerp(off, lit, slid), kH * 0.5f * s);
  f.canvas.FillCircle(Vec2(at.x + (kH * 0.5f + (kW - kH) * slid) * s, at.Center().y), 13 * s, Color(1, 1, 1, 1));
  return f.ui.Interact(ui::HashId("workshop_switch", index), at, ui::InteractFlags::NoFocus).clicked;
}

// Its picture, or where there is little room its icon, whole; without either, its first letter.
void WorkshopScreen::DrawPicture(const WorkshopFrame& f, const Rect& at, const Item& item, bool small) {
  render::Canvas& c = f.canvas;
  c.FillRect(at, theme_.Ink(0.07f), theme_.Round(8 * f.s));
  if (item.fresh) return f.Say(theme_.fontBold, at.h / f.s * 0.6f, at.Center().x / f.s, at.Center().y / f.s, at.w / f.s, theme_.Ink(0.45f), "+", WorkshopFrame::Side::Centre);
  const WorkshopMod* m = item.mod < 0 ? nullptr : &mods_[static_cast<size_t>(item.mod)];
  const std::string none;
  const std::string& file = item.board ? none : !m ? item.rider->image : m->picture.empty() || (small && !m->icon.empty()) ? m->icon : m->picture;
  const render::CanvasImage* picture = file.empty() ? nullptr : c.LoadImageFile(file);
  if (item.board && boardPictures_) {
    const auto of = boardPictures_->find(item.board->contentId);
    picture = of != boardPictures_->end() ? &of->second : nullptr;
    if (!picture) return;  // on its way
  }
  if (m && (m->iconPng || m->picturePng)) {
    const bool icon = !m->picturePng || (small && m->iconPng);
    picture = c.ImageFrom(kPictures + ("/" + m->stamp) + (icon ? "/icon" : "/picture"), [&] {
      Image png;
      platform::DecodePng(icon ? *m->iconPng : *m->picturePng, 4096, png);  // one that can't be read is left empty: as if there were none
      return png;
    });
  }
  if (picture && picture->width > 0 && picture->height > 0) {
    const float k = std::min(at.w / static_cast<float>(picture->width), at.h / static_cast<float>(picture->height));
    const Vec2 size(static_cast<float>(picture->width) * k, static_cast<float>(picture->height) * k);
    c.DrawImage(*picture, Rect(at.Center().x - size.x * 0.5f, at.Center().y - size.y * 0.5f, size.x, size.y));
    return;
  }
  const std::string& name = item.mod < 0 ? item.Name() : mods_[static_cast<size_t>(item.mod)].name;
  size_t first = 1;
  while (first < name.size() && (static_cast<u8>(name[first]) & 0xC0) == 0x80) ++first;  // a whole letter, whatever the alphabet
  f.Say(theme_.fontBold, at.h / f.s * 0.5f, at.Center().x / f.s, at.Center().y / f.s, at.w / f.s, theme_.Ink(0.35f), name.substr(0, first), WorkshopFrame::Side::Centre);
}

void WorkshopScreen::DrawList(const WorkshopFrame& f, const std::vector<Item>& items) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, height = f.pageBottom - f.listTop;
  const int count = static_cast<int>(items.size()), visible = std::max(1, static_cast<int>((height + kGap) / (kRowHeight + kGap)));
  const float rowH = (height + kGap) / static_cast<float>(visible) - kGap, pitch = rowH + kGap;
  Scroll(f, count, visible, 1, count);
  int held = Carry(f, items, rowH, visible);
  const bool dragging = held >= 0 && byPointer_;
  const float width = f.listWidth - (count > visible ? 22.0f : 0.0f);
  c.PushClip(f.R(kMargin - 4, f.listTop - 4, f.listWidth + 8, height + 8));

  const auto draw = [&](int i, float y) {
    const int mod = items[static_cast<size_t>(i)].mod;
    const WorkshopMod m = mods_[static_cast<size_t>(mod)];
    const float middle = y + rowH * 0.5f;
    const Rect rect = f.R(kMargin, y, width, rowH);
    const bool inView = i >= scroll_ && i < scroll_ + visible, lifted = i == held;
    const ui::Interaction ia = ui.Interact(ItemId(i), rect, inView && held < 0 ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    if (((ia.focused && ui.UsingNav()) || ia.clicked) && held < 0 && i != item_) item_ = i, sure_ = false;

    // --- The grip: the pointer drags by it, a controller picks up and puts down on it ---
    const Rect grip = f.R(kMargin, y, kGrip, rowH);
    const bool usable = m.fault.empty();  // what isn't has no place in the order
    const ui::Interaction pointed = usable && held < 0 && inView ? ui.Interact(ui::HashId("workshop_drag", i), grip, ui::InteractFlags::NoFocus) : ui::Interaction{};
    if (pointed.hovered && ui.Input().mousePressed) {
      PickUp(items, i, true);
      grabbed_ = ui.Input().mousePos.y / s - y;
      heldTop_ = y;
    }
    const ui::Interaction taken = usable ? ui.Interact(GripId(i), grip, ui::InteractFlags::NavOnly) : ui::Interaction{};
    if (taken.focused && ui.UsingNav() && carried_.empty() && i != item_) item_ = i, sure_ = false;
    if (taken.clicked && !dragging) carried_.empty() ? PickUp(items, i, false) : PutDown(items, true);

    const bool shown = item_ == i, ringed = (ia.focused || taken.focused) && ui.UsingNav();
    const float hot = ui.Animate(ItemId(i) ^ 0x51ED270Bu, held >= 0 ? (lifted ? 1.0f : 0.0f) : ia.focused || taken.focused ? 1.0f : 0.0f);
    if (lifted) c.FillRect(rect, theme_.panel, theme_.Round(10 * s));  // over the others
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + (shown ? 0.06f : 0.0f) + 0.05f * hot), hot), theme_.Round(10 * s));
    if (shown) c.FillRect(Rect(rect.x, rect.y + 16 * s, 5 * s, rect.h - 32 * s), theme_.accent, 2.5f * s);
    if (ringed || lifted) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    const bool lit = pointed.hovered || lifted || (taken.focused && ui.UsingNav());
    if (lit && !lifted) c.FillRect(f.R(kMargin + 9, y + 9, kGrip - 12, rowH - 18), theme_.OnRow(theme_.Ink(0.10f), hot).WithAlpha(0.14f), theme_.Round(8 * s));
    for (int dot = 0; usable && dot < 6; ++dot) {
      c.FillCircle(Vec2((kMargin + 24 + 13 * static_cast<float>(dot % 2)) * s, (middle + 13 * static_cast<float>(dot / 2 - 1)) * s), 3.5f * s,
                   theme_.OnRow(lit ? theme_.accent : theme_.Ink(0.40f), hot));
    }

    if (usable) f.Say(theme_.fontBold, 28, kMargin + kGrip + 20, middle, 40, theme_.OnRow(theme_.textDim, hot), std::to_string(items[static_cast<size_t>(i)].place), WorkshopFrame::Side::Centre);
    const float art = rowH - 20, artX = kMargin + kGrip + 46;
    DrawPicture(f, f.R(artX, y + 10, art, art), items[static_cast<size_t>(i)], true);
    const float textX = artX + art + 22, right = kMargin + width - 24;
    const float room = right - 64 - 180 - textX;
    f.Say(theme_.fontSemiBold, 31, textX, usable && ByLine(m).empty() ? middle : middle - 15, room, theme_.OnRow(m.enabled || hot > 0.5f ? theme_.textPrimary : Color::Lerp(theme_.textDim, theme_.textPrimary, 0.3f), hot), m.name);
    if (usable) f.Say(theme_.fontRegular, 24, textX, middle + 18, room, theme_.OnRow(theme_.textDim, hot), ByLine(m));
    else f.Say(theme_.fontSemiBold, 24, textX, middle + 18, room, theme_.OnRow(FaultColor(theme_), hot), "Can't be used");
    const ModRelations& with = relations_[static_cast<size_t>(mod)];
    const char* const note = !usable || !m.enabled ? "" : !with.needs.empty() ? "Needs a mod" : with.hidden ? "Overridden" : !with.others.empty() ? "Overlaps" : "";
    if (usable) f.Say(theme_.fontSemiBold, 24, right - 64 - 24, *note ? middle - 15 : middle, 150, theme_.OnRow(theme_.textDim, hot), ModKindName(m.kind), WorkshopFrame::Side::Right);
    if (*note) f.Say(theme_.fontSemiBold, 22, right - 64 - 24, middle + 18, 150, theme_.OnRow(with.needs.empty() ? theme_.accent : FaultColor(theme_), hot), note, WorkshopFrame::Side::Right);
    if (usable && (DrawSwitch(f, right, middle, m.enabled, i, ui::HashId("workshop_slide_" + m.gameId + m.id), hot) || (ia.clicked && ui.AcceptedByNav(ItemId(i)))) && held < 0) Toggle(mod), item_ = i;
    const bool carrying = !carried_.empty();
    const bool usableNext = i + 1 < count && mods_[static_cast<size_t>(items[static_cast<size_t>(i + 1)].mod)].fault.empty();
    ui.LinkNav(ItemId(i), ui::NavDirection::Up, i > 0 ? ItemId(i - 1) : AboveItems());
    ui.LinkNav(ItemId(i), ui::NavDirection::Down, i + 1 < count ? ItemId(i + 1) : BackId());
    ui.LinkNav(ItemId(i), ui::NavDirection::Left, usable ? GripId(i) : ItemId(i));
    ui.LinkNav(ItemId(i), ui::NavDirection::Right, ActionId(0));
    if (!usable) return;
    ui.LinkNav(GripId(i), ui::NavDirection::Up, i > 0 ? GripId(i - 1) : carrying ? GripId(i) : AboveItems());
    ui.LinkNav(GripId(i), ui::NavDirection::Down, usableNext ? GripId(i + 1) : carrying ? GripId(i) : i + 1 < count ? ItemId(i + 1) : BackId());
    ui.LinkNav(GripId(i), ui::NavDirection::Left, GripId(i));
    ui.LinkNav(GripId(i), ui::NavDirection::Right, carrying ? GripId(i) : ItemId(i));
  };
  for (int i = 0; i < count; ++i) {
    // Each slides to its new place when another is moved past it.
    const WorkshopMod& m = mods_[static_cast<size_t>(items[static_cast<size_t>(i)].mod)];
    const float place = ui.Animate(ui::HashId("workshop_place_" + m.gameId + m.id), i == held && dragging ? static_cast<float>(scroll_) + (heldTop_ - f.listTop) / pitch : static_cast<float>(i), i == held && dragging ? 1000.0f : 18.0f);
    if (i != held && i >= scroll_ - 1 && i <= scroll_ + visible) draw(i, f.listTop + (place - static_cast<float>(scroll_)) * pitch);
  }
  if (held >= 0) draw(held, dragging ? heldTop_ : f.listTop + static_cast<float>(held - scroll_) * pitch);
  c.PopClip();
  ui::ScrollBar(ui, c, theme_, ui::HashId("workshop_scroll"), f.R(kMargin + f.listWidth - 8, f.listTop, 8, height), scroll_, visible, count);
}

void WorkshopScreen::DrawGrid(const WorkshopFrame& f, const std::vector<Item>& items) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, height = f.pageBottom - f.listTop;
  const int count = static_cast<int>(items.size());
  const int columns = std::max(2, static_cast<int>((f.listWidth + kCardGap) / 260.0f));
  const float room = f.listWidth - 22.0f;
  const float cardW = (room - kCardGap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
  const int lines = (count + columns - 1) / columns;
  const int visible = std::max(1, static_cast<int>((height + kCardGap) / (cardW * 0.62f + kCardText + kCardGap)));
  const float cardH = (height + kCardGap) / static_cast<float>(visible) - kCardGap;
  Scroll(f, lines, visible, columns, count);
  c.PushClip(f.R(kMargin - 4, f.listTop - 4, f.listWidth + 8, height + 8));
  for (int i = std::max(0, (scroll_ - 1) * columns); i < std::min(count, (scroll_ + visible + 1) * columns); ++i) {
    const Item& item = items[static_cast<size_t>(i)];
    const int line = i / columns, column = i % columns;
    const float x = kMargin + static_cast<float>(column) * (cardW + kCardGap), y = f.listTop + static_cast<float>(line - scroll_) * (cardH + kCardGap);
    const Rect rect = f.R(x, y, cardW, cardH);
    const bool inView = line >= scroll_ && line < scroll_ + visible;
    const ui::Interaction ia = ui.Interact(ItemId(i), rect, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    if (((ia.focused && ui.UsingNav()) || ia.clicked) && i != item_) item_ = i, sure_ = false;
    const bool shown = item_ == i;
    const float hot = ui.Animate(ItemId(i) ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + (shown ? 0.07f : 0.0f) + 0.05f * hot), hot), theme_.Round(12 * s));
    if (shown || (ia.focused && ui.UsingNav())) c.StrokeRect(rect, theme_.accent.WithAlpha(ia.focused ? 1.0f : 0.45f), 2 * s, theme_.Round(12 * s));
    DrawPicture(f, f.R(x + 10, y + 10, cardW - 20, cardH - kCardText - 14), item, false);
    const float textY = y + cardH - kCardText;
    const bool accepted = ia.clicked && ui.AcceptedByNav(ItemId(i));
    if (item.mod < 0) {
      f.Say(theme_.fontSemiBold, 28, x + 18, textY + 26, cardW - 36, theme_.OnRow(theme_.textPrimary, hot), item.Name());
      f.Say(theme_.fontRegular, 23, x + 18, textY + 58, cardW - 36, theme_.OnRow(theme_.textDim, hot), page_ == WorkshopPage::Characters ? (item.fresh ? "Mix your own" : "Yours") : item.rider ? "Rider" : "Board type");
      if (accepted) asked_ = {page_ == WorkshopPage::Characters ? Ask::MakeCharacter : Ask::Dress, item.ContentId()};
    } else {
      const WorkshopMod m = mods_[static_cast<size_t>(item.mod)];
      f.Say(theme_.fontSemiBold, 28, x + 18, textY + 26, cardW - 36, theme_.OnRow(theme_.textPrimary, hot), m.name);
      f.Say(theme_.fontRegular, 23, x + 18, textY + 58, cardW - 36 - 76, theme_.OnRow(theme_.textDim, hot), m.author);
      if (DrawSwitch(f, x + cardW - 14, textY + 58, m.enabled, i, ui::HashId("workshop_slide_" + m.gameId + m.id), hot) || accepted) Toggle(item.mod), item_ = i;
    }
    ui.LinkNav(ItemId(i), ui::NavDirection::Up, line > 0 ? ItemId(i - columns) : AboveItems());
    ui.LinkNav(ItemId(i), ui::NavDirection::Down, line + 1 < lines ? ItemId(std::min(i + columns, count - 1)) : BackId());
    ui.LinkNav(ItemId(i), ui::NavDirection::Left, column > 0 ? ItemId(i - 1) : ItemId(i));
    ui.LinkNav(ItemId(i), ui::NavDirection::Right, column + 1 < columns && i + 1 < count ? ItemId(i + 1) : ActionId(0));
  }
  c.PopClip();
  ui::ScrollBar(ui, c, theme_, ui::HashId("workshop_scroll"), f.R(kMargin + f.listWidth - 8, f.listTop, 8, height), scroll_, visible, lines);
}

void WorkshopScreen::DrawDetails(const WorkshopFrame& f, const std::vector<Item>& items) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  constexpr float kPad = 24.0f;
  const float s = f.s, x = f.detailX, width = f.detailWidth, inner = width - 2 * kPad, left = x + kPad;
  const Item item = items[static_cast<size_t>(item_)];
  c.FillRect(f.R(x, kPageTop, width, f.pageBottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));

  struct Action {
    std::string text;
    bool primary = false;
  };
  std::vector<Action> actions;
  if (item.fresh) {
    actions = {{"Create character", true}};
  } else if (page_ == WorkshopPage::Characters) {
    actions = {{"Change", true}, {sure_ ? "Press again to delete them" : "Delete"}};
  } else if (item.mod < 0) {
    actions = {{item.rider ? "Create outfit" : "Create board", true}};
  } else {
    // A folder is somebody's work on a mod: it isn't deleted from here.
    const bool folder = mods_[static_cast<size_t>(item.mod)].folder;
    if (!mods_[static_cast<size_t>(item.mod)].listedFrom.empty()) actions.push_back({"Show in its game's list"});
    else actions.push_back({folder ? "Open its folder" : sure_ ? "Press again to remove it" : "Remove"});
  }
  const float rows = static_cast<float>(actions.size());
  // --- How it goes with others: over the buttons ---
  struct Told {
    std::string text;
    Color color;
  };
  std::vector<Told> told;
  if (item.mod >= 0) {
    const ModRelations& with = relations_[static_cast<size_t>(item.mod)];
    const bool on = mods_[static_cast<size_t>(item.mod)].enabled;
    for (const std::string& need : with.needs) told.push_back({"Needs " + need, FaultColor(theme_)});
    if (with.hidden) told.push_back({on ? "Others change all that it does, and win" : "Others would win in all that it changes", theme_.accent});
    for (const ModRelations::Other& o : with.others) {
      const std::string things = o.count == 1 ? std::string("1 thing") : std::format("{} things", o.count);
      told.push_back({o.wins ? std::format("{} {} in {}", o.name, on ? "wins" : "would win", things) : std::format("{} over {} in {}", on ? "Wins" : "Would win", o.name, things), theme_.textDim});
    }
    constexpr size_t kMost = 4;
    if (told.size() > kMost) {
      const size_t left_ = told.size() - kMost + 1;
      told.resize(kMost - 1);
      told.push_back({std::format("And {} more like that", left_), theme_.textDim});
    }
  }
  const float buttons = f.pageBottom - kPad - rows * kButtonHeight - (rows - 1.0f) * kGap;
  const float top = buttons - (told.empty() ? 0.0f : 32.0f * static_cast<float>(told.size()) + 14.0f);
  for (size_t i = 0; i < told.size(); ++i) f.Say(theme_.fontSemiBold, 23, left, top + 14 + 32.0f * static_cast<float>(i), inner, told[i].color, told[i].text);

  // --- What it is ---
  const float art = std::min(inner * 0.56f, (top - kPageTop) * (item.mod < 0 || mods_[static_cast<size_t>(item.mod)].tags.empty() ? 0.5f : 0.42f));
  DrawPicture(f, f.R(left, kPageTop + kPad, inner, art), item, false);
  float y = kPageTop + kPad + art + 40;
  const WorkshopMod* m = item.mod < 0 ? nullptr : &mods_[static_cast<size_t>(item.mod)];
  f.Say(theme_.fontBold, 44, left, y, inner, theme_.textPrimary, m ? m->name : item.Name());
  y += 42;
  f.Say(theme_.fontSemiBold, 25, left, y, inner, theme_.textDim, page_ == WorkshopPage::Characters ? std::string() : m ? (ByLine(*m).empty() ? std::string() : ByLine(*m) + kDot) + (m->fault.empty() ? ModKindName(m->kind) : "Can't be used") + (m->folder ? kDot + std::string("Folder") : "") : content_.games[static_cast<size_t>(game_)].name);
  y += 44;
  if (m && !m->tags.empty()) {
    float tagX = left;
    for (const std::string& tag : m->tags) {
      const float w = c.MeasureText(theme_.fontSemiBold, 22 * s, tag) / s + 28;
      if (tagX + w > left + inner) break;
      c.FillRect(f.R(tagX, y - 17, w, 34), theme_.Ink(0.10f), theme_.Round(17 * s));
      f.Say(theme_.fontSemiBold, 22, tagX + 14, y, w, theme_.textPrimary, tag);
      tagX += w + 8;
    }
    y += 44;
  }
  std::istringstream words(m ? !m->fault.empty() ? m->fault : m->about : std::string(item.fresh ? "Pick a body, then whose head, top, hands, legs and feet they have, and how tall and wide they are. It works across all your games."
                                                                                         : page_ == WorkshopPage::Characters ? "They ride in SSX Online, by the rules of any of your games."
                                                                                         : item.rider ? "Paint them an outfit of your own. It becomes a mod, and you pick it in the game, where their outfits are."
                                                                                         : "Paint a board of this type. All riders share its shape, so it isn't made for any one of them. It becomes a mod."));
  std::string line, word;
  const auto say = [&](bool last) {  // the last there is room for ends with dots if there is more
    if (y < top - 34) f.Say(theme_.fontRegular, 26, left, y, inner, m && !m->fault.empty() ? FaultColor(theme_) : theme_.textPrimary, y + 34 < top - 34 || last ? line : line + " \xE2\x80\xA6");
    y += 34, line.clear();
  };
  while (words >> word) {
    if (const std::string longer = line.empty() ? word : line + " " + word; c.MeasureText(theme_.fontRegular, 26 * s, longer) <= inner * s) line = longer;
    else say(false), line = word;
  }
  if (!line.empty()) say(true);
  if (m && m->files > 0 && y + 6 < top - 20) f.Say(theme_.fontSemiBold, 24, left, y + 6, inner, theme_.accent, m->levels == 1 ? std::string("Adds a course: Mod courses, on Select Venue") : m->levels > 1 ? std::format("Adds {} courses: Mod courses, on Select Venue", m->levels) : m->files == 1 ? std::string("Changes 1 file") : std::format("Changes {} files", m->files));

  // --- What can be done with it ---
  y = buttons;
  int pressed = -1;
  for (int i = 0; i < static_cast<int>(actions.size()); ++i) {
    const Action& a = actions[static_cast<size_t>(i)];
    if (ui::Button(ui, c, theme_, ActionId(i), f.R(left, y, inner, kButtonHeight), a.text, a.primary)) pressed = i;
    ui.LinkNav(ActionId(i), ui::NavDirection::Left, ItemId(item_));
    y += kButtonHeight + kGap;
  }
  const int last = static_cast<int>(actions.size()) - 1;
  ui.LinkNav(ActionId(0), ui::NavDirection::Up, AboveItems());
  ui.LinkNav(ActionId(last), ui::NavDirection::Down, BackId());
  if (sure_ && ui.FocusedId() != ActionId(last)) sure_ = false;
  if (pressed < 0) return;
  if (page_ == WorkshopPage::Characters && pressed == 1 && !sure_) sure_ = true;
  else if (page_ == WorkshopPage::Characters && pressed == 1) asked_ = {Ask::RemoveCharacter, item.ContentId()}, sure_ = false, focusNext_ = ItemId(item_ - 1);
  else if (page_ == WorkshopPage::Characters) asked_ = {Ask::MakeCharacter, item.ContentId()};
  else if (item.mod < 0) asked_ = {Ask::Dress, item.ContentId()};
  else if (!m->listedFrom.empty()) Show(std::string(m->listedFrom), std::string(m->id));
  else if (m->folder) asked_ = {Ask::OpenFolder, m->id, m->gameId, m->file};
  else if (!sure_) sure_ = true;
  else asked_ = {Ask::Remove, m->id, m->gameId, m->file}, sure_ = false, focusNext_ = items.size() > 1 ? ItemId(std::min(item_, static_cast<int>(items.size()) - 2)) : AboveItems();
}

}  // namespace ssx::launcher
