#include "ssx/launcher/leaderboard_screen.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kBottom = 64.0f;
constexpr float kTabsTop = 196.0f;
constexpr float kTabHeight = 56.0f;
constexpr float kTabGap = 6.0f;
constexpr float kPageTop = 276.0f;
constexpr float kMapHeight = 60.0f;  // at least; as many as there is room for share it all
constexpr float kMapGap = 6.0f;
constexpr float kColumnGap = 36.0f;
constexpr float kBackWidth = 260.0f;
constexpr float kBackHeight = 76.0f;
constexpr int kPlaces = 10;  // rows a board has

const char* const kDot = "  \xC2\xB7  ";
const char* const kEmDash = "\xE2\x80\x94";

std::string DateText(i64 unix) {
  if (unix <= 0) return {};
  const std::time_t t = static_cast<std::time_t>(unix);
  std::tm tm{};
#if defined(_WIN32)
  if (localtime_s(&tm, &t) != 0) return {};
#else
  if (!localtime_r(&t, &tm)) return {};
#endif
  char text[32];
  std::strftime(text, sizeof text, "%Y-%m-%d", &tm);
  return text;
}

i64 Hundredths(double seconds) { return static_cast<i64>(std::max(seconds, 0.0) * 100.0 + 1e-6); }

std::string MainText(const LeaderboardRun& r) { return r.type == EventType::Slopestyle ? PointsText(r.points) : RunTimeText(r.time); }

}  // namespace

struct LeaderboardFrame : detail::ScreenFrame {
  float listWidth = 0.0f, boardX = 0.0f, boardWidth = 0.0f, pageBottom = 0.0f;

  enum class Side { Left, Right, Centre };
  // A line of text centred on `y` (virtual units, as `x` and `room`), made smaller if it is wider than `room`.
  void Say(render::FontId font, float px, float x, float y, float room, Color colour, const std::string& text, Side side = Side::Left) const {
    px *= s;
    if (const float w = canvas.MeasureText(font, px, text); w > room * s && w > 0.0f) px *= std::max(0.0f, room * s) / w;
    const float w = side == Side::Left ? 0.0f : canvas.MeasureText(font, px, text);
    canvas.DrawTextBaseline(font, px, Vec2(x * s - (side == Side::Right ? w : side == Side::Centre ? w * 0.5f : 0.0f), CapBaseline(font, px, y * s)), colour, text);
  }
};

std::string RunTimeText(double seconds) {
  const i64 hundredths = Hundredths(seconds);
  return std::format("{}:{:02}.{:02}", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
}

std::string PointsText(u32 points) {
  const std::string digits = std::to_string(points);
  std::string out;
  for (size_t i = 0; i < digits.size(); ++i) {
    if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
    out += digits[i];
  }
  return out;
}

ui::WidgetId LeaderboardScreen::MapsTabId(int tab) { return ui::HashId("boards_maps", tab); }
ui::WidgetId LeaderboardScreen::EventTabId(EventType type) { return ui::HashId("boards_event", static_cast<int>(type)); }
ui::WidgetId LeaderboardScreen::PlayedTabId(int tab) { return ui::HashId("boards_played", tab); }
ui::WidgetId LeaderboardScreen::MapId(int index) { return ui::HashId("boards_map", index); }
ui::WidgetId LeaderboardScreen::BackId() { return ui::HashId("boards_back"); }

const std::vector<LobbyMap>& LeaderboardScreen::Maps() const {
  static const std::vector<LobbyMap> kNone;
  return tab_ < static_cast<int>(content_.games.size()) ? content_.games[static_cast<size_t>(tab_)].maps : kNone;
}

std::string LeaderboardScreen::CourseId() const {
  const std::vector<LobbyMap>& maps = Maps();
  return map_ < static_cast<int>(maps.size()) ? maps[static_cast<size_t>(map_)].contentId : std::string();
}

std::string LeaderboardScreen::PlayedAs() const {
  return played_ < static_cast<int>(content_.games.size()) ? content_.games[static_cast<size_t>(played_)].id : std::string();
}

std::vector<int> LeaderboardScreen::PlayedGames() const {
  std::vector<int> games;
  for (size_t i = 0; i < content_.games.size(); ++i) {
    if (!content_.games[i].listedOnly) games.push_back(static_cast<int>(i));
  }
  return games;
}

std::vector<const LeaderboardRun*> LeaderboardScreen::Runs(const std::string& courseId) const {
  std::vector<const LeaderboardRun*> found;
  const std::string played = PlayedAs();
  for (const LeaderboardRun& r : runs_) {
    if (!courseId.empty() && r.courseId == courseId && r.type == type_ && r.gameId == played) found.push_back(&r);
  }
  return found;
}

void LeaderboardScreen::SetContent(LobbyContent content) {
  // A map that can't be played has no runs, and never will.
  for (LobbyGame& g : content.games) std::erase_if(g.maps, [](const LobbyMap& m) { return m.contentId.empty(); });
  const std::string course = CourseId(), played = PlayedAs();
  content_ = std::move(content);
  tab_ = map_ = scroll_ = 0;
  const std::vector<int> games = PlayedGames();
  played_ = games.empty() ? 0 : games.front();
  if (course.empty()) Open();  // opened before the installs were known
  else OpenAt(course, type_, played);  // as far as it is still there
}

void LeaderboardScreen::Open() {
  tab_ = map_ = scroll_ = 0;
  focusMap_ = true;
  const auto latest = std::max_element(runs_.begin(), runs_.end(), [](const LeaderboardRun& a, const LeaderboardRun& b) { return a.when < b.when; });
  if (latest != runs_.end()) OpenAt(latest->courseId, latest->type, latest->gameId);
}

void LeaderboardScreen::OpenAt(const std::string& courseId, EventType type, const std::string& playedAs) {
  type_ = type;
  focusMap_ = true;
  for (const int g : PlayedGames()) {
    if (content_.games[static_cast<size_t>(g)].id == playedAs) played_ = g;
  }
  for (size_t g = 0; g < content_.games.size() && !courseId.empty(); ++g) {
    const std::vector<LobbyMap>& maps = content_.games[g].maps;
    const auto at = std::find_if(maps.begin(), maps.end(), [&](const LobbyMap& m) { return m.contentId == courseId; });
    if (at != maps.end()) tab_ = static_cast<int>(g), map_ = static_cast<int>(at - maps.begin());
  }
}

void LeaderboardScreen::ShowTab(int tab) {
  if (tab == tab_) return;
  tab_ = tab;
  map_ = scroll_ = 0;
}

bool LeaderboardScreen::Update(ui::Context& ui, render::Canvas& canvas) {
  LeaderboardFrame f{detail::MakeFrame(ui, canvas)};
  const float s = f.s;
  detail::DrawBackground(f, theme_, true);
  f.listWidth = std::min(600.0f, (f.W - 2 * kMargin) * 0.36f);
  f.boardX = kMargin + f.listWidth + kColumnGap;
  f.boardWidth = f.W - kMargin - f.boardX;
  f.pageBottom = f.H - kBottom - kBackHeight - 28.0f;

  // A tab shows its page as soon as the focus is on it. Before anything is laid out, so that this frame is the new page's.
  if (ui.UsingNav()) {
    for (int i = 0; i < static_cast<int>(content_.games.size()); ++i) {
      if (ui.FocusedId() == MapsTabId(i)) ShowTab(i);
    }
    for (int i = 0; i < static_cast<int>(EventType::Count); ++i) {
      if (ui.FocusedId() == EventTabId(static_cast<EventType>(i))) type_ = static_cast<EventType>(i);
    }
    for (const int g : PlayedGames()) {
      if (ui.FocusedId() == PlayedTabId(g)) played_ = g;
    }
  }
  if (focusMap_) ui.SetFocus(Maps().empty() ? BackId() : MapId(map_));
  focusMap_ = false;
  ui.SetDefaultFocus(Maps().empty() ? BackId() : MapId(map_));

  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, 92 * s)), theme_.textPrimary, "LEADERBOARDS");
  canvas.FillRect(f.R(kMargin, 140, 160, 6), theme_.accent, theme_.Round(3 * s));

  DrawTabs(f);
  DrawMaps(f);
  DrawBoard(f);

  const float y = f.H - kBottom - kBackHeight;
  f.Say(theme_.fontRegular, 26, kMargin, y + kBackHeight * 0.5f, f.W - 2 * kMargin - kBackWidth - 40, theme_.textDim,
        "Your ten best runs on each map, from this computer. Everybody's come with SSX Online's services.");
  bool leave = ui::Button(ui, canvas, theme_, BackId(), f.R(f.W - kMargin - kBackWidth, y, kBackWidth, kBackHeight), "Back", false);
  leave = leave || ui.Input().navCancel;
  if (!Maps().empty()) {
    ui.LinkNav(BackId(), ui::NavDirection::Up, MapId(map_));
    ui.LinkNav(BackId(), ui::NavDirection::Left, MapId(map_));
  }
  return !leave;
}

void LeaderboardScreen::DrawTabs(const LeaderboardFrame& f) {
  struct Tab {
    ui::WidgetId id;
    std::string name;
    bool selected;
    Rect rect;
  };
  std::vector<Tab> tabs;
  // `count` tabs side by side in what there is from x to x + width.
  const auto row = [&](float x, float width, const std::vector<std::pair<ui::WidgetId, std::string>>& names, int selected) {
    const float w = (width - static_cast<float>(names.size() - 1) * kTabGap) / static_cast<float>(names.size());
    for (size_t i = 0; i < names.size(); ++i) {
      tabs.push_back({names[i].first, names[i].second, static_cast<int>(i) == selected, f.R(x + static_cast<float>(i) * (w + kTabGap), kTabsTop, w, kTabHeight)});
    }
  };
  std::vector<std::pair<ui::WidgetId, std::string>> names;
  for (size_t i = 0; i < content_.games.size(); ++i) names.push_back({MapsTabId(static_cast<int>(i)), content_.games[i].name});
  if (!names.empty()) row(kMargin, f.listWidth, names, tab_);

  names.clear();
  for (int i = 0; i < static_cast<int>(EventType::Count); ++i) names.push_back({EventTabId(static_cast<EventType>(i)), EventTypeName(static_cast<EventType>(i))});
  const std::vector<int> games = PlayedGames();
  const bool choosesGame = games.size() > 1;
  row(f.boardX, choosesGame ? f.boardWidth * 0.42f : std::min(f.boardWidth, 460.0f), names, static_cast<int>(type_));
  if (choosesGame) {
    names.clear();
    int selected = 0;
    for (const int g : games) {
      if (g == played_) selected = static_cast<int>(names.size());
      names.push_back({PlayedTabId(g), content_.games[static_cast<size_t>(g)].name});
    }
    const float width = std::min(f.boardWidth * 0.42f, 230.0f * static_cast<float>(games.size()));
    const float x = f.boardX + f.boardWidth - width;
    f.Say(theme_.fontSemiBold, 24, x - 16, kTabsTop + kTabHeight * 0.5f, f.boardWidth * 0.14f, theme_.textDim, "PLAYED AS", LeaderboardFrame::Side::Right);
    row(x, width, names, selected);
  }

  const float s = f.s;
  for (size_t i = 0; i < tabs.size(); ++i) {
    const Tab& t = tabs[i];
    const ui::Interaction ia = f.ui.Interact(t.id, t.rect);
    if (ia.clicked) {
      for (int g = 0; g < static_cast<int>(content_.games.size()); ++g) {
        if (t.id == MapsTabId(g)) ShowTab(g);
        if (t.id == PlayedTabId(g)) played_ = g;
      }
      for (int e = 0; e < static_cast<int>(EventType::Count); ++e) {
        if (t.id == EventTabId(static_cast<EventType>(e))) type_ = static_cast<EventType>(e);
      }
    }
    const float hot = f.ui.Animate(t.id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
    const Rect& r = t.rect;
    f.canvas.FillRect(r, theme_.RowFill(theme_.Ink(0.05f + (t.selected ? 0.10f : 0.0f) + 0.06f * hot), hot), theme_.Round(10 * s));
    if (t.selected) f.canvas.FillRect(Rect(r.x + 12 * s, r.y + r.h - 6 * s, r.w - 24 * s, 4 * s), theme_.accent, theme_.Round(2 * s));
    if (ia.focused && f.ui.UsingNav()) f.canvas.StrokeRect(r, theme_.accent, 2 * s, theme_.Round(10 * s));
    f.Say(theme_.fontSemiBold, 28, r.Center().x / s, r.Center().y / s - 1, r.w / s - 16, theme_.OnRow(t.selected || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot),
          t.name, LeaderboardFrame::Side::Centre);
    if (i > 0) f.ui.LinkNav(t.id, ui::NavDirection::Left, tabs[i - 1].id);
    if (i + 1 < tabs.size()) f.ui.LinkNav(t.id, ui::NavDirection::Right, tabs[i + 1].id);
    f.ui.LinkNav(t.id, ui::NavDirection::Down, Maps().empty() ? BackId() : MapId(map_));
  }
}

void LeaderboardScreen::DrawMaps(const LeaderboardFrame& f) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const std::vector<LobbyMap>& maps = Maps();
  const int count = static_cast<int>(maps.size());
  const float height = f.pageBottom - kPageTop;
  if (count == 0) {
    f.Say(theme_.fontSemiBold, 28, kMargin + f.listWidth * 0.5f, kPageTop + 60, f.listWidth, theme_.textDim, "This game has no maps for SSX Online.", LeaderboardFrame::Side::Centre);
    return;
  }
  const int visible = std::max(1, static_cast<int>((height + kMapGap) / (kMapHeight + kMapGap)));
  const float rowH = (height + kMapGap) / static_cast<float>(visible) - kMapGap;
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(kMargin, kPageTop, f.listWidth, height).Contains(in.mousePos)) {
    scroll_ -= static_cast<int>(std::lround(in.wheel));
  }
  if (ui.FocusedId() != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() == MapId(i)) scroll_ = std::clamp(scroll_, i - visible + 1, i);
    }
  }
  lastFocus_ = ui.FocusedId();
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));
  const bool scrolls = count > visible;
  const float width = f.listWidth - (scrolls ? 20.0f : 0.0f);

  c.PushClip(f.R(kMargin - 4, kPageTop - 4, f.listWidth + 8, height + 8));
  // One more either side of the view, for the focus to step onto.
  for (int i = std::max(0, scroll_ - 1); i <= std::min(count - 1, scroll_ + visible); ++i) {
    const LobbyMap& m = maps[static_cast<size_t>(i)];
    const float y = kPageTop + static_cast<float>(i - scroll_) * (rowH + kMapGap);
    const Rect rect = f.R(kMargin, y, width, rowH);
    const ui::WidgetId id = MapId(i);
    const bool inView = i >= scroll_ && i < scroll_ + visible;
    const ui::Interaction ia = ui.Interact(id, rect, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    if ((ia.focused && ui.UsingNav()) || ia.clicked) map_ = i;
    const bool shown = map_ == i;
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.04f + (shown ? 0.07f : 0.0f) + 0.06f * hot), hot), theme_.Round(10 * s));
    if (shown) c.FillRect(Rect(rect.x, rect.y + 14 * s, 5 * s, rect.h - 28 * s), theme_.accent, 2.5f * s);
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    // The best run on the right; a map without one is dimmer.
    const std::vector<const LeaderboardRun*> runs = Runs(m.contentId);
    const std::string best = runs.empty() ? kEmDash : MainText(*runs.front());
    const float middle = y + rowH * 0.5f, right = kMargin + width - 20;
    const float bestWidth = c.MeasureText(theme_.fontSemiBold, 28 * s, best) / s;
    f.Say(theme_.fontSemiBold, 28, right, middle, width * 0.4f, theme_.OnRow(runs.empty() ? theme_.textDim : theme_.accent, hot), best, LeaderboardFrame::Side::Right);
    f.Say(theme_.fontSemiBold, 30, kMargin + 24, middle, width - 64 - std::min(bestWidth, width * 0.4f),
          theme_.OnRow(shown || hot > 0.5f ? theme_.textPrimary : Color::Lerp(theme_.textDim, theme_.textPrimary, runs.empty() ? 0.3f : 0.7f), hot), m.name);
    if (i == 0) ui.LinkNav(id, ui::NavDirection::Up, MapsTabId(tab_));
    else ui.LinkNav(id, ui::NavDirection::Up, MapId(i - 1));
    ui.LinkNav(id, ui::NavDirection::Down, i + 1 < count ? MapId(i + 1) : BackId());
    ui.LinkNav(id, ui::NavDirection::Right, EventTabId(type_));
  }
  c.PopClip();
  if (scrolls) ui::ScrollBar(ui, c, theme_, ui::HashId("boards_scroll"), f.R(kMargin + f.listWidth - 8, kPageTop, 8, height), scroll_, visible, count);
}

void LeaderboardScreen::DrawBoard(const LeaderboardFrame& f) {
  const std::vector<LobbyMap>& maps = Maps();
  if (map_ >= static_cast<int>(maps.size())) return;
  using Side = LeaderboardFrame::Side;
  const LobbyMap& map = maps[static_cast<size_t>(map_)];
  const std::vector<const LeaderboardRun*> runs = Runs(map.contentId);
  render::Canvas& c = f.canvas;
  const float s = f.s, x = f.boardX, width = f.boardWidth;
  c.FillRect(f.R(x, kPageTop, width, f.pageBottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));

  // --- The map ---
  constexpr float kPad = 20.0f;
  const float head = std::min(132.0f, (f.pageBottom - kPageTop) * 0.24f);
  float textX = x + kPad + 4;
  if (const render::CanvasImage* picture = map.image.empty() ? nullptr : c.LoadImageFile(map.image); picture && picture->height > 0) {
    // Whole, whatever shape its game's pictures have.
    const float shape = static_cast<float>(picture->width) / static_cast<float>(picture->height);
    const float w = std::min(head * shape, width * 0.4f), h = w / shape;
    c.DrawImage(*picture, f.R(x + kPad, kPageTop + kPad + (head - h) * 0.5f, w, h));
    textX = x + kPad + w + 26;
  }
  const float room = x + width - kPad - textX;
  f.Say(theme_.fontBold, 52, textX, kPageTop + kPad + head * 0.26f, room, theme_.textPrimary, map.name);
  std::string about = map.detail;
  if (const std::string& from = content_.games[static_cast<size_t>(tab_)].name; about.empty()) about = from;
  else about = from + kDot + about;
  f.Say(theme_.fontSemiBold, 26, textX, kPageTop + kPad + head * 0.60f, room, theme_.textDim, about);
  f.Say(theme_.fontSemiBold, 26, textX, kPageTop + kPad + head * 0.88f, room, theme_.accent,
        runs.empty() ? std::string("Not finished yet") : std::format("Your best: {} by {}", runs.front()->type == EventType::Slopestyle ? MainText(*runs.front()) + " points" : MainText(*runs.front()), runs.front()->character));

  // --- Its runs ---
  const float columnsY = kPageTop + kPad + head + 34;
  const float top = columnsY + 22;
  const float rowH = std::min(54.0f, (f.pageBottom - 12 - top) / static_cast<float>(kPlaces));
  const bool points = type_ == EventType::Slopestyle, dates = width > 760.0f;
  const float px = std::min(28.0f, rowH * 0.62f);
  const float rankX = x + kPad + 40, nameX = x + kPad + 76 + rowH, dateX = x + width - kPad - 12;
  const float secondX = dates ? dateX - 170 : dateX, mainX = secondX - (width > 760.0f ? 190.0f : 130.0f);
  const auto heading = [&](float at, const char* text, Side side) { f.Say(theme_.fontSemiBold, 22, at, columnsY, 170, theme_.textDim, text, side); };
  heading(rankX, "#", Side::Centre);
  heading(nameX, "RIDER", Side::Left);
  heading(mainX, points ? "POINTS" : "TIME", Side::Right);
  heading(secondX, points ? "TIME" : "BEHIND", Side::Right);
  if (dates) heading(dateX, "DATE", Side::Right);

  for (int i = 0; i < kPlaces; ++i) {
    const float y = top + static_cast<float>(i) * rowH, middle = y + rowH * 0.5f;
    if (i % 2 == 0) c.FillRect(f.R(x + kPad, y, width - 2 * kPad, rowH), theme_.Ink(0.04f), theme_.Round(8 * s));
    const bool there = i < static_cast<int>(runs.size());
    f.Say(theme_.fontBold, px, rankX, middle, 60, !there ? theme_.textDim.MulAlpha(0.5f) : i == 0 ? theme_.accent : theme_.textPrimary, std::to_string(i + 1), Side::Centre);
    if (!there) continue;
    const LeaderboardRun& r = *runs[static_cast<size_t>(i)];
    for (const LobbyGame& g : content_.games) {
      for (const LobbyCharacter& who : g.characters) {
        if (who.contentId != r.characterId || who.image.empty()) continue;
        if (const render::CanvasImage* face = c.LoadImageFile(who.image); face && face->height > 0) {
          const float h = rowH - 6, w = std::min(h * static_cast<float>(face->width) / static_cast<float>(face->height), h * 1.2f);
          c.DrawImage(*face, f.R(nameX - 14 - rowH * 0.5f - w * 0.5f, y + 3, w, h));
        }
      }
    }
    f.Say(theme_.fontSemiBold, px, nameX, middle, mainX - 150 - nameX, theme_.textPrimary, r.character);
    f.Say(theme_.fontBold, px, mainX, middle, 150, i == 0 ? theme_.accent : theme_.textPrimary, MainText(r), Side::Right);
    const double behind = static_cast<double>(Hundredths(r.time) - Hundredths(runs.front()->time)) / 100.0;  // between the times as shown
    f.Say(theme_.fontSemiBold, px, secondX, middle, 150, theme_.textDim, points ? RunTimeText(r.time) : i == 0 ? std::string(kEmDash) : "+" + RunTimeText(behind), Side::Right);
    if (dates) f.Say(theme_.fontRegular, px * 0.9f, dateX, middle, 150, theme_.textDim, r.when > 0 ? DateText(r.when) : std::string(kEmDash), Side::Right);
  }
}

}  // namespace ssx::launcher
