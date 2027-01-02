#include "ssx/launcher/mod_download_screen.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <sstream>
#include <utility>

namespace ssx::launcher {
namespace {

// Virtual layout units, as in the Workshop, which it is a page of.
constexpr float kMargin = 80.0f;
constexpr float kBottom = 64.0f;
constexpr float kGamesTop = 148.0f;
constexpr float kGamesHeight = 60.0f;
constexpr float kFiltersTop = 222.0f;
constexpr float kFilterHeight = 52.0f;
constexpr float kPageTop = 290.0f;
constexpr float kColumnGap = 36.0f;
constexpr float kGap = 10.0f;
constexpr float kRowHeight = 112.0f;  // for pictures that can be made out
constexpr float kButtonHeight = 68.0f;
constexpr float kBackWidth = 260.0f;
constexpr float kBackHeight = 76.0f;
constexpr float kSourceWidth = 420.0f;

const char* const kDot = "  \xC2\xB7  ";

constexpr std::pair<ModKind, const char*> kKinds[] = {{ModKind::Outfit, "Outfits"}, {ModKind::Board, "Boards"}, {ModKind::Music, "Music"},
                                                       {ModKind::Level, "Levels"}, {ModKind::Texture, "Textures"}, {ModKind::Other, "Other"}};

std::string SizeText(u64 bytes) {
  const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
  return mb >= 1024.0 ? std::format("{:.1f} GB", mb / 1024.0) : mb >= 10.0 ? std::format("{:.0f} MB", mb) : mb >= 0.1 ? std::format("{:.1f} MB", mb) : std::format("{} KB", std::max<u64>(1, bytes / 1024));
}

// What the canvas keeps of a picture, by its number.
std::string PictureFolder(u32 number) { return std::format("listed mods/{}", number); }

ui::WidgetId SourceEntryId(int i) { return ui::HashId("download_source_entry", i); }

}  // namespace

struct DownloadFrame : detail::ScreenFrame {
  float listWidth = 0.0f, detailX = 0.0f, detailWidth = 0.0f, pageBottom = 0.0f;

  enum class Side { Left, Right, Centre };
  void Say(render::FontId font, float px, float x, float y, float room, Color colour, const std::string& text, Side side = Side::Left) const {
    px *= s;
    if (const float w = canvas.MeasureText(font, px, text); w > room * s && w > 0.0f) px *= std::max(0.0f, room * s) / w;
    const float w = side == Side::Left ? 0.0f : canvas.MeasureText(font, px, text);
    canvas.DrawTextBaseline(font, px, Vec2(x * s - (side == Side::Right ? w : side == Side::Centre ? w * 0.5f : 0.0f), CapBaseline(font, px, y * s)), colour, text);
  }
};

ui::WidgetId ModDownloadScreen::GameTabId(int game) { return ui::HashId("download_game", game); }
ui::WidgetId ModDownloadScreen::KindId(int which) { return ui::HashId("download_kind", which); }
ui::WidgetId ModDownloadScreen::SourceId() { return ui::HashId("download_source"); }
ui::WidgetId ModDownloadScreen::ItemId(int index) { return ui::HashId("download_item", index); }
ui::WidgetId ModDownloadScreen::ActionId() { return ui::HashId("download_action"); }
ui::WidgetId ModDownloadScreen::RefreshId() { return ui::HashId("download_refresh"); }
ui::WidgetId ModDownloadScreen::BackId() { return ui::HashId("download_back"); }

void ModDownloadScreen::Open(const LobbyContent& installed, std::vector<std::pair<std::string, std::string>> catalog, const std::string& gameId) {
  catalog_ = std::move(catalog);
  games_.clear();
  game_ = 0;
  for (const LobbyGame& g : installed.games) {
    if (g.id == kOnlineMods) continue;  // whose mods are the games'
    games_.emplace_back(g.id, g.name);
    if (g.id == gameId) game_ = static_cast<int>(games_.size());
  }
  kind_ = {};
  source_.clear();
  picksSource_ = false;
  Reset();
  focusNext_ = GameTabId(game_);
}

ModDownloadScreen::Have ModDownloadScreen::Has(const std::vector<WorkshopMod>& mods, const ListedMod& mod, std::string* version) {
  for (const WorkshopMod& m : mods) {
    if (m.id != mod.id || m.gameId != mod.gameId || !m.fault.empty()) continue;
    if (version) *version = m.version;
    return m.version == mod.version ? Have::Same : Have::Other;
  }
  return Have::No;
}

std::string ModDownloadScreen::GameName(const std::string& id) const {
  const auto it = std::find_if(catalog_.begin(), catalog_.end(), [&](const auto& g) { return g.first == id; });
  return it == catalog_.end() ? id : it->second;
}

std::vector<const ListedMod*> ModDownloadScreen::Items(const ModCatalog& catalog) const {
  std::vector<const ListedMod*> items;
  for (const ListedMod& m : catalog.mods) {
    if (game_ > 0 && m.gameId != games_[static_cast<size_t>(game_ - 1)].first) continue;
    // Of games that this version doesn't know there is nothing to do with them.
    if (std::none_of(catalog_.begin(), catalog_.end(), [&](const auto& g) { return g.first == m.gameId; })) continue;
    if ((!kind_ || m.kind == *kind_) && (source_.empty() || m.source == source_)) items.push_back(&m);
  }
  return items;
}

void ModDownloadScreen::ShowGame(int game) {
  if (game == game_) return;
  game_ = game;
  Reset();
}

bool ModDownloadScreen::Update(ui::Context& ui, render::Canvas& canvas, ModDownloads& downloads, const std::vector<WorkshopMod>& mods) {
  downloads.Pictures().Update();
  DownloadFrame f{detail::MakeFrame(ui, canvas)};
  const float s = f.s;
  detail::DrawBackground(f, theme_, true);
  f.detailWidth = std::min(700.0f, (f.W - 2 * kMargin) * 0.42f);
  f.detailX = f.W - kMargin - f.detailWidth;
  f.listWidth = f.detailX - kColumnGap - kMargin;
  f.pageBottom = f.H - kBottom - kBackHeight - 28.0f;
  const ModCatalog& catalog = downloads.Catalog();
  if (!source_.empty() && !catalog.Source(source_)) source_.clear(), Reset();

  const bool active = ui.InteractionEnabled();
  if (picksSource_) ui.SetInteractionEnabled(false);
  const int tabs = static_cast<int>(games_.size()) + 1;
  if (const int step = (ui.Input().navNextTab ? 1 : 0) - (ui.Input().navPrevTab ? 1 : 0); step != 0 && ui.InteractionEnabled()) {
    ShowGame((game_ + step + tabs) % tabs);
    focusNext_ = Items(catalog).empty() ? GameTabId(game_) : ItemId(0);
    ui.AddCue(ui::Cue::Move);
  }
  if (focusNext_ != ui::kNoWidget) ui.SetFocus(std::exchange(focusNext_, ui::kNoWidget));
  ui.SetDefaultFocus(GameTabId(game_));

  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, 92 * s)), theme_.textPrimary, "DOWNLOAD MODS");
  DrawGames(f);
  std::vector<const ListedMod*> items = Items(catalog);
  DrawFilters(f, catalog, static_cast<int>(items.size()));
  items = Items(catalog);
  item_ = std::clamp(item_, 0, std::max(0, static_cast<int>(items.size()) - 1));

  const float middle = f.W * 0.5f, room = f.W - 2 * kMargin;
  const auto tell = [&](const std::string& what, const std::string& more) {
    f.Say(theme_.fontSemiBold, 34, middle, kPageTop + 150, room, theme_.textPrimary, what, DownloadFrame::Side::Centre);
    f.Say(theme_.fontRegular, 28, middle, kPageTop + 200, room, theme_.textDim, more, DownloadFrame::Side::Centre);
  };
  using State = ModDownloads::State;
  if (!items.empty()) {
    DrawList(f, items, downloads, mods);
    DrawDetails(f, *items[static_cast<size_t>(item_)], downloads, mods);
  } else if (downloads.Now() == State::Failed) {
    tell("No list of mods", downloads.Error());
  } else if (downloads.Now() != State::Here) {
    tell("Getting the list of mods...", "");
  } else if (kind_ || !source_.empty()) {
    tell("No mods like that here", "");
  } else {
    tell(game_ > 0 ? std::format("No mods for {} yet", games_[static_cast<size_t>(game_ - 1)].second) : std::string("No mods yet"), "You can still add ones you have: Import mods, in the Workshop.");
  }

  const float y = f.H - kBottom - kBackHeight;
  const std::string note = !items.empty() && downloads.Now() == State::Failed ? downloads.Error() : "Mods are made by players and downloaded from their own pages. Downloaded ones are off until you turn them on.";
  f.Say(theme_.fontRegular, 26, kMargin, y + kBackHeight * 0.5f, room - 2 * kBackWidth - 60, theme_.textDim, note);
  const ui::WidgetId up = items.empty() ? AboveItems() : ItemId(item_);
  if (ui::Button(ui, canvas, theme_, RefreshId(), f.R(f.W - kMargin - 2 * kBackWidth - 20, y, kBackWidth, kBackHeight), "Refresh", false)) asked_ = {Asked::What::Refresh, {}};
  bool leave = ui::Button(ui, canvas, theme_, BackId(), f.R(f.W - kMargin - kBackWidth, y, kBackWidth, kBackHeight), "Back", false);
  if (ui.Input().navCancel && ui.InteractionEnabled()) {
    if (ui.FocusedId() == ActionId() && ui.UsingNav()) focusNext_ = up;
    else leave = true;
  }
  ui.LinkNav(RefreshId(), ui::NavDirection::Up, up);
  ui.LinkNav(RefreshId(), ui::NavDirection::Left, up);
  ui.LinkNav(RefreshId(), ui::NavDirection::Right, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Left, RefreshId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, items.empty() ? AboveItems() : ActionId());
  lastFocus_ = ui.FocusedId();

  if (picksSource_) {
    ui.SetInteractionEnabled(active);
    std::vector<std::string> names = {"All"};
    int chosen = 0;
    for (const ModSource& from : catalog.sources) {
      names.push_back(from.name);
      if (from.id == source_) chosen = static_cast<int>(names.size()) - 1;
    }
    const detail::DropDownPick pick = detail::LongDropDownList(f, theme_, sourceAt_, sourceAt_.y, names, chosen, &SourceEntryId, pickScroll_);
    if (pick.entry >= 0) source_ = pick.entry == 0 ? std::string() : catalog.sources[static_cast<size_t>(pick.entry - 1)].id, Reset();
    if (pick.close) picksSource_ = false, focusNext_ = SourceId();
    return true;
  }
  return !leave;
}

void ModDownloadScreen::DrawGames(const DownloadFrame& f) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const int count = static_cast<int>(games_.size()) + 1, before = game_;
  const float s = f.s, tabW = (f.W - 2 * kMargin) / static_cast<float>(count);
  c.FillRect(f.R(kMargin, kGamesTop, f.W - 2 * kMargin, kGamesHeight), theme_.Ink(0.05f), theme_.Round(12 * s));
  for (int i = 0; i < count; ++i) {
    const Rect rect = f.R(kMargin + tabW * static_cast<float>(i), kGamesTop, tabW, kGamesHeight);
    const ui::WidgetId id = GameTabId(i);
    const ui::Interaction ia = ui.Interact(id, rect);
    const bool shown = before == i;
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink((shown ? 0.10f : 0.0f) + 0.06f * hot), hot), theme_.Round(12 * s));
    if (shown) c.FillRect(Rect(rect.x + 20 * s, rect.y + rect.h - 6 * s, rect.w - 40 * s, 5 * s), theme_.OnRow(theme_.accent, hot), theme_.Round(2.5f * s));
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(12 * s));
    f.Say(theme_.fontSemiBold, 30, rect.Center().x / s, kGamesTop + kGamesHeight * 0.5f, tabW - 24, theme_.OnRow(shown || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot),
          i == 0 ? std::string("All games") : games_[static_cast<size_t>(i - 1)].second, DownloadFrame::Side::Centre);
    if (ia.clicked || (ia.focused && ui.UsingNav())) ShowGame(i);
    ui.LinkNav(id, ui::NavDirection::Left, GameTabId(std::max(i - 1, 0)));
    ui.LinkNav(id, ui::NavDirection::Right, GameTabId(std::min(i + 1, count - 1)));
    ui.LinkNav(id, ui::NavDirection::Down, AboveItems());
  }
}

void ModDownloadScreen::DrawFilters(const DownloadFrame& f, const ModCatalog& catalog, int items) {
  ui::Context& ui = f.ui;
  const bool sources = catalog.sources.size() > 1;
  const float right = f.W - kMargin - (sources ? kSourceWidth + 30.0f : 0.0f);
  constexpr float kPx = 25.0f, kPad = 24.0f, kBetween = 10.0f;
  constexpr int kCount = static_cast<int>(std::size(kKinds)) + 1;
  float widths[kCount], wide = kBetween * (kCount - 1);
  const auto name = [](int i) { return std::string(i == 0 ? "All" : kKinds[i - 1].second); };
  const auto idOf = [](int i) { return KindId(i == 0 ? 0 : 1 + static_cast<int>(kKinds[i - 1].first)); };
  for (int i = 0; i < kCount; ++i) wide += widths[i] = std::max(80.0f, f.canvas.MeasureText(theme_.fontSemiBold, kPx * f.s, name(i)) / f.s + 2 * kPad);
  const float k = std::min(1.0f, (right - kMargin) / wide);
  const ui::WidgetId down = items > 0 ? ItemId(item_) : RefreshId();
  float x = kMargin;
  for (int i = 0; i < kCount; ++i) {
    const ui::WidgetId id = idOf(i);
    const bool chosen = i == 0 ? !kind_ : kind_ == kKinds[i - 1].first;
    const Rect rect = f.R(x, kFiltersTop, widths[i] * k, kFilterHeight);
    const ui::Interaction ia = ui.Interact(id, rect);
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    f.canvas.FillRect(rect, theme_.RowFill(theme_.Ink((chosen ? 0.14f : 0.05f) + 0.06f * hot), hot), theme_.Round(10 * f.s));
    if (chosen) f.canvas.FillRect(f.R(x + 14, kFiltersTop + kFilterHeight - 5, widths[i] * k - 28, 4), theme_.OnRow(theme_.accent, hot), theme_.Round(2 * f.s));
    if (ia.focused && ui.UsingNav()) f.canvas.StrokeRect(rect, theme_.accent, 2 * f.s, theme_.Round(10 * f.s));
    f.Say(theme_.fontSemiBold, kPx, x + widths[i] * k * 0.5f, kFiltersTop + kFilterHeight * 0.5f, (widths[i] - 16) * k, theme_.OnRow(chosen || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot), name(i), DownloadFrame::Side::Centre);
    if (ia.clicked) kind_ = i == 0 ? std::optional<ModKind>() : kKinds[i - 1].first, Reset();
    ui.LinkNav(id, ui::NavDirection::Up, GameTabId(game_));
    ui.LinkNav(id, ui::NavDirection::Down, down);
    ui.LinkNav(id, ui::NavDirection::Left, idOf(std::max(i - 1, 0)));
    ui.LinkNav(id, ui::NavDirection::Right, i + 1 < kCount ? idOf(i + 1) : sources ? SourceId() : id);
    x += (widths[i] + kBetween) * k;
  }
  if (!sources) return;
  const ModSource* const from = catalog.Source(source_);
  sourceAt_ = Rect(f.W - kMargin - kSourceWidth, kFiltersTop, kSourceWidth, kFilterHeight);
  if (detail::DropDownButton(f, theme_, SourceId(), sourceAt_, "Source", from ? from->name : "All", picksSource_)) {
    picksSource_ = true, pickScroll_ = 0;
    const auto at = std::find_if(catalog.sources.begin(), catalog.sources.end(), [&](const ModSource& one) { return one.id == source_; });
    focusNext_ = SourceEntryId(at == catalog.sources.end() ? 0 : static_cast<int>(at - catalog.sources.begin()) + 1);
  }
  ui.LinkNav(SourceId(), ui::NavDirection::Left, idOf(kCount - 1));
  ui.LinkNav(SourceId(), ui::NavDirection::Up, GameTabId(game_));
  ui.LinkNav(SourceId(), ui::NavDirection::Down, items > 0 ? ActionId() : RefreshId());
}

// Whole, as large as it fits. While there is none, or none yet, the first letter of its name.
void ModDownloadScreen::DrawPicture(const DownloadFrame& f, const Rect& at, const ListedMod& mod, ModPictures& pictures) {
  if (!mod.picture.empty()) {
    ModPictures::Picture& p = pictures.Of(mod.picture);
    const render::CanvasImage* const image = p.state != ModPictures::State::Here ? nullptr : f.canvas.ImageFrom(PictureFolder(p.number) + "/picture", [&] { return std::exchange(p.image, {}); });
    if (image && image->width > 0 && image->height > 0) {
      const float k = std::min(at.w / static_cast<float>(image->width), at.h / static_cast<float>(image->height));
      const Vec2 size(static_cast<float>(image->width) * k, static_cast<float>(image->height) * k);
      return f.canvas.DrawImage(*image, Rect(at.Center().x - size.x * 0.5f, at.Center().y - size.y * 0.5f, size.x, size.y));
    }
  }
  f.canvas.FillRect(at, theme_.Ink(0.07f), theme_.Round(8 * f.s));
  size_t first = 1;
  while (first < mod.name.size() && (static_cast<u8>(mod.name[first]) & 0xC0) == 0x80) ++first;  // a whole letter, whatever the alphabet
  f.Say(theme_.fontBold, at.h / f.s * 0.5f, at.Center().x / f.s, at.Center().y / f.s, at.w / f.s, theme_.Ink(0.35f), mod.name.substr(0, first), DownloadFrame::Side::Centre);
}

void ModDownloadScreen::ForgetPictures(render::Canvas& canvas, ModPictures& pictures) {
  for (const u32 number : pictures.TakeGone()) canvas.ForgetImageFiles(PictureFolder(number));
}

void ModDownloadScreen::DrawList(const DownloadFrame& f, const std::vector<const ListedMod*>& items, ModDownloads& downloads, const std::vector<WorkshopMod>& mods) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, height = f.pageBottom - kPageTop;
  const int count = static_cast<int>(items.size()), visible = std::max(1, static_cast<int>((height + kGap) / (kRowHeight + kGap)));
  const float rowH = (height + kGap) / static_cast<float>(visible) - kGap;
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && ui.InteractionEnabled() && f.R(kMargin, kPageTop, f.listWidth, height).Contains(in.mousePos)) scroll_ -= static_cast<int>(std::lround(in.wheel));
  if (ui.FocusedId() != lastFocus_ && ui.FocusedId() == ItemId(item_)) scroll_ = std::clamp(scroll_, item_ - visible + 1, item_);
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));
  const float width = f.listWidth - (count > visible ? 22.0f : 0.0f);
  const bool manySources = downloads.Catalog().sources.size() > 1;
  // Only those in view and one on either side, which the focus steps onto: there can be thousands.
  for (int i = std::max(0, scroll_ - 1); i < std::min(count, scroll_ + visible + 1); ++i) {
    const ListedMod& m = *items[static_cast<size_t>(i)];
    const float y = kPageTop + static_cast<float>(i - scroll_) * (rowH + kGap), middle = y + rowH * 0.5f;
    const Rect rect = f.R(kMargin, y, width, rowH);
    const bool inView = i >= scroll_ && i < scroll_ + visible;
    const ui::Interaction ia = ui.Interact(ItemId(i), rect, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    if ((ia.focused && ui.UsingNav()) || ia.clicked) item_ = i;
    if (ia.clicked && ui.AcceptedByNav(ItemId(i))) focusNext_ = ActionId();
    ui.LinkNav(ItemId(i), ui::NavDirection::Up, i > 0 ? ItemId(i - 1) : AboveItems());
    ui.LinkNav(ItemId(i), ui::NavDirection::Down, i + 1 < count ? ItemId(i + 1) : BackId());
    ui.LinkNav(ItemId(i), ui::NavDirection::Left, ItemId(i));
    ui.LinkNav(ItemId(i), ui::NavDirection::Right, ActionId());
    if (!inView) continue;
    const bool shown = item_ == i;
    const float hot = ui.Animate(ItemId(i) ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + (shown ? 0.06f : 0.0f) + 0.05f * hot), hot), theme_.Round(10 * s));
    if (shown) c.FillRect(Rect(rect.x, rect.y + 16 * s, 5 * s, rect.h - 32 * s), theme_.accent, 2.5f * s);
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    std::string by;
    for (const std::string& part : {m.author, m.version, game_ == 0 ? GameName(m.gameId) : std::string(), manySources && source_.empty() ? downloads.Catalog().Source(m.source)->name : std::string()}) {
      if (!part.empty()) by += (by.empty() ? "" : kDot) + part;
    }
    const float picture = rowH - 16;
    DrawPicture(f, f.R(kMargin + 14, y + 8, picture, picture), m, downloads.Pictures());
    const float textX = kMargin + 14 + picture + 22, right = kMargin + width - 24, room = right - 210 - textX;
    f.Say(theme_.fontSemiBold, 31, textX, middle - 15, room, theme_.OnRow(theme_.textPrimary, hot), m.name);
    f.Say(theme_.fontRegular, 24, textX, middle + 18, room, theme_.OnRow(theme_.textDim, hot), by);
    const ModDownloads::Progress p = downloads.Of(m);
    const Have have = Has(mods, m);
    using Step = ModDownloads::Step;
    const std::string state = p.step == Step::Waiting ? "Waiting" : p.step == Step::Checking ? "Checking" : p.step == Step::Loading ? p.part < 0.0f ? SizeText(p.got) : std::format("{:.0f}%", std::floor(p.part * 100.0f)) : have == Have::Same ? "You have it" : have == Have::Other ? "Other version" : "";
    f.Say(theme_.fontSemiBold, 24, right, state.empty() ? middle : middle - 15, 190, theme_.OnRow(theme_.textDim, hot), ModKindName(m.kind), DownloadFrame::Side::Right);
    if (!state.empty()) f.Say(theme_.fontSemiBold, 23, right, middle + 18, 190, theme_.OnRow(theme_.accent, hot), state, DownloadFrame::Side::Right);
    if (p.step == Step::Loading) c.FillRect(f.R(kMargin + 10, y + rowH - 5, (width - 20) * std::clamp(p.part, 0.0f, 1.0f), 4), theme_.OnRow(theme_.accent, hot), 2 * s);
  }
  ui::ScrollBar(ui, c, theme_, ui::HashId("download_scroll"), f.R(kMargin + f.listWidth - 8, kPageTop, 8, height), scroll_, visible, count);
}

void ModDownloadScreen::DrawDetails(const DownloadFrame& f, const ListedMod& m, ModDownloads& downloads, const std::vector<WorkshopMod>& mods) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  constexpr float kPad = 24.0f;
  const float s = f.s, inner = f.detailWidth - 2 * kPad, left = f.detailX + kPad;
  c.FillRect(f.R(f.detailX, kPageTop, f.detailWidth, f.pageBottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float button = f.pageBottom - kPad - kButtonHeight;

  const float picture = std::clamp(f.pageBottom - kPageTop - 400.0f, 130.0f, std::min(300.0f, inner * 0.52f));  // smaller where the rest needs the room
  DrawPicture(f, f.R(left, kPageTop + kPad, picture, picture), m, downloads.Pictures());
  float y = kPageTop + kPad + picture + 42;
  f.Say(theme_.fontBold, 40, left, y, inner, theme_.textPrimary, m.name);
  y += 40;
  std::string by = m.author;
  for (const std::string& part : {m.version, std::string(ModKindName(m.kind))}) by += (by.empty() || part.empty() ? "" : kDot) + part;
  f.Say(theme_.fontSemiBold, 25, left, y, inner, theme_.textDim, by);
  y += 42;

  // --- Facts about it, beside the picture ---
  std::string had;
  const Have have = Has(mods, m, &had);
  const bool installed = std::any_of(games_.begin(), games_.end(), [&](const auto& g) { return g.first == m.gameId; });
  const ModSource& from = *downloads.Catalog().Source(m.source);
  std::vector<std::pair<std::string, std::string>> facts = {{"Game", GameName(m.gameId) + (installed ? "" : " (not installed)")}, {"Listed by", from.name}};
  if (m.size) facts.push_back({"Size", SizeText(m.size)});
  if (!m.madeFor.empty()) {  // it is converted as it is added
    std::string programs;
    for (const std::string& p : m.madeFor) programs += (programs.empty() ? "" : ", ") + p;
    facts.push_back({"Made for", programs});
  }
  if (!m.updated.empty()) facts.push_back({"Updated", m.updated});
  if (have != Have::No) facts.push_back({"You have", had.empty() ? std::string("Another version") : had});
  const float factX = left + picture + 24, factH = std::min(58.0f, picture / static_cast<float>(facts.size()));
  for (size_t i = 0; i < facts.size(); ++i) {
    const float at = kPageTop + kPad + factH * static_cast<float>(i);
    if (factH < 42.0f) {  // no room for two lines each
      f.Say(theme_.fontRegular, 20, factX, at + factH * 0.5f, 90, theme_.textDim, facts[i].first);
      f.Say(theme_.fontSemiBold, 22, factX + 100, at + factH * 0.5f, inner - picture - 124, theme_.textPrimary, facts[i].second);
      continue;
    }
    f.Say(theme_.fontRegular, 20, factX, at + factH * 0.22f, inner - picture - 24, theme_.textDim, facts[i].first);
    f.Say(theme_.fontSemiBold, 25, factX, at + factH * 0.62f, inner - picture - 24, theme_.textPrimary, facts[i].second);
  }

  std::istringstream words(m.about);
  std::string line, word;
  const auto say = [&](bool last) {  // the last there is room for ends with dots if there is more
    if (y < button - 20) f.Say(theme_.fontRegular, 24, left, y, inner, theme_.textPrimary, y + 31 < button - 20 || last ? line : line + " \xE2\x80\xA6");
    y += 31, line.clear();
  };
  while (words >> word) {
    if (const std::string longer = line.empty() ? word : line + " " + word; c.MeasureText(theme_.fontRegular, 24 * s, longer) <= inner * s) line = longer;
    else say(false), line = word;
  }
  if (!line.empty()) say(true);

  using Step = ModDownloads::Step;
  using What = Asked::What;
  const bool busy = downloads.Of(m).step != Step::None;
  const bool shows = !busy && have == Have::Same;
  if (ui::Button(ui, c, theme_, ActionId(), f.R(left, button, inner, kButtonHeight), busy ? "Cancel" : shows ? "Show in the Mod List" : have == Have::Other ? "Download this version" : "Download", !busy && !shows) && !(shows && !installed))
    asked_ = {busy ? What::Cancel : shows ? What::Show : What::Download, m};
  ui.LinkNav(ActionId(), ui::NavDirection::Left, ItemId(item_));
  ui.LinkNav(ActionId(), ui::NavDirection::Up, downloads.Catalog().sources.size() > 1 ? SourceId() : AboveItems());
  ui.LinkNav(ActionId(), ui::NavDirection::Down, BackId());
}

}  // namespace ssx::launcher
