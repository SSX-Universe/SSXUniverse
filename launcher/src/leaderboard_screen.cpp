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
constexpr float kTabGap = 10.0f;
constexpr float kPageTop = 276.0f;
constexpr float kEventTop = kTabsTop + kTabHeight + kTabGap;  // the second drop-down on the left
constexpr float kMapsTop = kEventTop + kTabHeight + 18.0f;
constexpr float kMapHeight = 60.0f;  // at least; as many as there is room for share it all
constexpr float kMapGap = 6.0f;
constexpr float kColumnGap = 36.0f;
constexpr float kBackWidth = 260.0f;
constexpr float kBackHeight = 76.0f;
constexpr int kPlaces = 10;  // rows a board shows at once

const char* const kWhose[] = {"All", "Mine", "Others'"};  // as LeaderboardScreen::Whose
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

std::string MainText(const LeaderboardRun& r) { return ByPoints(r.type) ? PointsText(r.points) : RunTimeText(r.time); }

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

static std::vector<EventType> Modes() {
  std::vector<EventType> all;
  std::copy_if(std::begin(kListedEvents), std::end(kListedEvents), std::back_inserter(all), [](EventType t) { return OnLeaderboards(t) && BoardOf(t) == t; });
  return all;
}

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

ui::WidgetId LeaderboardScreen::MapsChoiceId() { return ui::HashId("boards_maps"); }
ui::WidgetId LeaderboardScreen::EventChoiceId() { return ui::HashId("boards_event"); }
ui::WidgetId LeaderboardScreen::PlayedChoiceId() { return ui::HashId("boards_played"); }
ui::WidgetId LeaderboardScreen::WhoseChoiceId() { return ui::HashId("boards_whose"); }
ui::WidgetId LeaderboardScreen::RiderChoiceId() { return ui::HashId("boards_rider"); }
ui::WidgetId LeaderboardScreen::RunId(int place) { return ui::HashId("boards_run", place); }
ui::WidgetId LeaderboardScreen::EntryId(int entry) { return ui::HashId("boards_entry", entry); }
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

std::vector<int> LeaderboardScreen::Listed() const {
  std::vector<int> listed;
  for (int i = 0; i < static_cast<int>(Maps().size()); ++i) {
    if (MapFor(Maps(), i, type_) == i) listed.push_back(i);
  }
  return listed;
}

ui::WidgetId LeaderboardScreen::FirstChoiceOnRight() const { return PlayedGames().size() > 1 ? PlayedChoiceId() : WhoseChoiceId(); }

std::vector<const LeaderboardRun*> LeaderboardScreen::Runs(const std::string& courseId, EventType type) const {
  return Runs(courseId, type, whose_);
}

std::vector<const LeaderboardRun*> LeaderboardScreen::Runs(const std::string& courseId, EventType type, Whose whose) const {
  std::vector<const LeaderboardRun*> found;
  const std::string played = PlayedAs();
  if (whose == Whose::All && ShowsServer()) {
    BoardAsk ask{courseId, played, type, rider_};
    const bool all = online_.loaded && online_.ask == ask;
    ask.courseId = online_.ask.courseId;  // the best runs are of every map
    if (!all && ask != online_.ask) return found;
    for (const LeaderboardRun& r : all ? online_.runs : online_.bests) {
      if (!courseId.empty() && r.courseId == courseId) found.push_back(&r);
    }
    return found;  // in the server's order
  }
  for (const LeaderboardRun& r : runs_) {
    if (!courseId.empty() && r.courseId == courseId && BoardOf(r.type) == type && r.gameId == played && (whose == Whose::All || r.shared == (whose == Whose::Others))) found.push_back(&r);
  }
  if (!rider_.empty()) std::erase_if(found, [&](const LeaderboardRun* r) { return r->characterId != rider_; });
  // Among everybody's, a run of this player's that is in a file as well counts once.
  if (whose == Whose::All) {
    std::erase_if(found, [&](const LeaderboardRun* r) {
      return r->shared && r->when > 0 && std::any_of(runs_.begin(), runs_.end(), [&](const LeaderboardRun& own) {
               return !own.shared && own.when == r->when && own.courseId == r->courseId && own.type == r->type && own.gameId == r->gameId && own.characterId == r->characterId &&
                      own.points == r->points && Hundredths(own.time) == Hundredths(r->time);
             });
    });
  }
  std::stable_sort(found.begin(), found.end(), [points = ByPoints(type)](const LeaderboardRun* a, const LeaderboardRun* b) {
    if (points && a->points != b->points) return a->points > b->points;
    return a->time < b->time;
  });
  return found;
}

std::string LeaderboardScreen::Board() const { return std::format("{} {} {} {} {}", CourseId(), static_cast<int>(type_), PlayedAs(), static_cast<int>(whose_), rider_); }

std::vector<std::pair<std::string, std::string>> LeaderboardScreen::Riders() const {
  std::vector<std::pair<std::string, std::string>> riders;
  const std::string course = CourseId(), played = PlayedAs();
  if (ShowsServer()) {
    if (ridersOf_ == BoardAsk{course, played, type_, {}}) riders = onlineRiders_;
    if (!rider_.empty() && std::none_of(riders.begin(), riders.end(), [&](const auto& known) { return known.first == rider_; })) riders.emplace_back(rider_, rider_);
    for (const LobbyGame& g : content_.games) {
      for (const LobbyCharacter& c : g.characters) {
        if (c.contentId == rider_ && !riders.empty() && riders.back().first == rider_) riders.back().second = c.name;
      }
    }
  }
  for (const LeaderboardRun& r : ShowsServer() ? std::vector<LeaderboardRun>{} : runs_) {
    const bool here = r.courseId == course && BoardOf(r.type) == type_ && r.gameId == played;
    if ((here || r.characterId == rider_) && std::none_of(riders.begin(), riders.end(), [&](const auto& known) { return known.first == r.characterId; })) riders.emplace_back(r.characterId, r.character);
  }
  std::sort(riders.begin(), riders.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
  riders.insert(riders.begin(), {std::string(), "All"});
  return riders;
}

int LeaderboardScreen::BestPlace(Whose whose) const {
  const std::vector<const LeaderboardRun*> runs = Runs(CourseId(), type_, whose);
  const auto best = std::find_if(runs.begin(), runs.end(), [](const LeaderboardRun* r) { return !r->shared; });
  return best == runs.end() ? -1 : static_cast<int>(best - runs.begin());
}

bool LeaderboardScreen::HasBest() const {
  if (open_ == Choice::None && ShowsServer() && BestPlace(Whose::All) >= 0) return true;
  return open_ == Choice::None && std::any_of(runs_.begin(), runs_.end(), [course = CourseId(), played = PlayedAs(), this](const LeaderboardRun& r) {
           return !r.shared && !course.empty() && r.courseId == course && BoardOf(r.type) == type_ && r.gameId == played;
         });
}

void LeaderboardScreen::SetOnline(OnlineBoards online) {
  online_ = std::move(online);
  if (!online_.loaded || !online_.ask.riderId.empty()) return;
  ridersOf_ = online_.ask;
  onlineRiders_.clear();
  for (const LeaderboardRun& r : online_.runs) {
    if (std::none_of(onlineRiders_.begin(), onlineRiders_.end(), [&](const auto& known) { return known.first == r.characterId; })) onlineRiders_.emplace_back(r.characterId, r.character);
  }
}

void LeaderboardScreen::GoToBest() {
  if (whose_ == Whose::Others) whose_ = Whose::All;
  if (BestPlace(whose_) < 0) rider_.clear();  // it is another rider's
  if (BestPlace(whose_) < 0) whose_ = Whose::Mine;  // the server doesn't have it
  const int place = BestPlace(whose_);
  board_ = Board();
  runScroll_ = place - kPlaces / 2;  // about the middle, as far as there are runs around it
  focusNext_ = RunId(place);
}

void LeaderboardScreen::SetContent(LobbyContent content) {
  // A map that can't be played has no runs, and never will.
  for (LobbyGame& g : content.games) std::erase_if(g.maps, [](const LobbyMap& m) { return m.contentId.empty() || m.onlyFreeride; });
  const std::string course = CourseId(), played = PlayedAs();
  content_ = std::move(content);
  tab_ = map_ = scroll_ = 0;
  open_ = Choice::None;
  const std::vector<int> games = PlayedGames();
  played_ = games.empty() ? 0 : games.front();
  if (course.empty()) Open();  // opened before the installs were known
  else OpenAt(course, type_, played);  // as far as it is still there
}

void LeaderboardScreen::Open() {
  tab_ = scroll_ = 0;
  open_ = Choice::None;
  map_ = MapFor(Maps(), 0, type_);
  focusMap_ = true;
  whose_ = Whose::All;
  rider_.clear();
  const auto latest = std::max_element(runs_.begin(), runs_.end(), [](const LeaderboardRun& a, const LeaderboardRun& b) { return a.when < b.when; });
  if (latest != runs_.end()) OpenAt(latest->courseId, latest->type, latest->gameId);
}

void LeaderboardScreen::OpenAt(const std::string& courseId, EventType type, const std::string& playedAs) {
  type_ = BoardOf(type);
  open_ = Choice::None;
  focusMap_ = true;
  for (const int g : PlayedGames()) {
    if (content_.games[static_cast<size_t>(g)].id == playedAs) played_ = g;
  }
  for (size_t g = 0; g < content_.games.size() && !courseId.empty(); ++g) {
    const std::vector<LobbyMap>& maps = content_.games[g].maps;
    const auto at = std::find_if(maps.begin(), maps.end(), [&](const LobbyMap& m) { return m.contentId == courseId; });
    if (at != maps.end()) tab_ = static_cast<int>(g), map_ = MapFor(maps, static_cast<int>(at - maps.begin()), type);
  }
}

void LeaderboardScreen::ShowTab(int tab) {
  if (tab == tab_) return;
  tab_ = tab;
  scroll_ = 0;
  map_ = MapFor(Maps(), 0, type_);
  // Its maps start with the runs of the game itself: that is where most are, and an empty board looks like missing runs.
  if (tab_ < static_cast<int>(content_.games.size()) && !content_.games[static_cast<size_t>(tab_)].listedOnly) played_ = tab_;
}

bool LeaderboardScreen::Update(ui::Context& ui, render::Canvas& canvas) {
  LeaderboardFrame f{detail::MakeFrame(ui, canvas)};
  const float s = f.s;
  detail::DrawBackground(f, theme_, true);
  f.listWidth = std::min(600.0f, (f.W - 2 * kMargin) * 0.36f);
  f.boardX = kMargin + f.listWidth + kColumnGap;
  f.boardWidth = f.W - kMargin - f.boardX;
  f.pageBottom = f.H - kBottom - kBackHeight - 28.0f;

  if (const int step = (ui.Input().navNextTab ? 1 : 0) - (ui.Input().navPrevTab ? 1 : 0), count = static_cast<int>(content_.games.size());
      step != 0 && count > 1 && open_ == Choice::None && ui.InteractionEnabled()) {
    ShowTab((tab_ + step + count) % count);
    focusMap_ = true;
    ui.AddCue(ui::Cue::Move);
  }
  if (ui.Input().navPickUp && HasBest() && ui.InteractionEnabled()) {
    GoToBest();
    focusMap_ = false;
    ui.AddCue(ui::Cue::Move);
  }
  if (focusMap_) ui.SetFocus(Maps().empty() ? BackId() : MapId(map_));
  else if (focusNext_ != ui::kNoWidget) ui.SetFocus(focusNext_);
  focusMap_ = false;
  focusNext_ = ui::kNoWidget;
  // Everything behind an open drop-down is inert.
  const bool enabled = ui.InteractionEnabled(), choosing = open_ != Choice::None;
  if (choosing) ui.SetInteractionEnabled(false);
  ui.SetDefaultFocus(Maps().empty() ? BackId() : MapId(map_));

  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, 92 * s)), theme_.textPrimary, "LEADERBOARDS");
  canvas.FillRect(f.R(kMargin, 140, 160, 6), theme_.accent, theme_.Round(3 * s));

  DrawChoices(f);
  DrawMaps(f);
  DrawBoard(f);

  const float y = f.H - kBottom - kBackHeight;
  f.Say(theme_.fontRegular, 26, kMargin, y + kBackHeight * 0.5f, f.W - 2 * kMargin - kBackWidth - 40, theme_.textDim,
        whose_ == Whose::Others ? "Drop a .ghost file on this window to add it, or put it in the Ghosts folder."
        : whose_ == Whose::Mine ? "Your best runs on each map. Select one to race it, watch it, save it as a file or delete its ghost."
        : online_.state == OnlineBoards::State::Ready       ? "Everybody's best runs, from the server. A new one is on here once it has been checked."
        : online_.state == OnlineBoards::State::Loading     ? "Asking the server for everybody's runs. These are the ones on this computer."
        : online_.state == OnlineBoards::State::Unreachable ? online_.wrongVersion ? "Incorrect version for the server. These are the runs on this computer." : online_.offline ? "The official server is offline. These are the runs on this computer." : "The server can't be reached. These are the runs on this computer."
        : online_.state == OnlineBoards::State::SignIn      ? "Sign in under Online Play to see everybody's runs. These are the ones on this computer."
                                                            : "Your best runs on each map, and those others gave you. Select one to race it or watch it.");
  bool leave = ui::Button(ui, canvas, theme_, BackId(), f.R(f.W - kMargin - kBackWidth, y, kBackWidth, kBackHeight), "Back", false);
  leave = !choosing && (leave || ui.Input().navCancel);
  if (!Maps().empty()) {
    ui.LinkNav(BackId(), ui::NavDirection::Up, MapId(map_));
    ui.LinkNav(BackId(), ui::NavDirection::Left, MapId(map_));
  }
  if (choosing) {
    ui.SetInteractionEnabled(enabled);
    DrawOpenChoice(f);
  }
  return !leave;
}

void LeaderboardScreen::DrawChoices(const LeaderboardFrame& f) {
  struct Button {
    ui::WidgetId id;
    Choice opens;
    const char* label;
    std::string value;
    float x, y, width;
    int chosen;  // its entry
  };
  const std::vector<int> games = PlayedGames();
  const int across = games.size() > 1 ? 3 : 2;
  const float width = (f.boardWidth - kTabGap * static_cast<float>(across - 1)) / static_cast<float>(across);
  const std::vector<std::pair<std::string, std::string>> riders = Riders();
  const auto rider = std::max(std::find_if(riders.begin(), riders.end(), [&](const auto& r) { return r.first == rider_; }), riders.begin());
  std::vector<Button> buttons;
  if (!content_.games.empty()) buttons.push_back({MapsChoiceId(), Choice::Maps, "Game", content_.games[static_cast<size_t>(tab_)].name, kMargin, kTabsTop, f.listWidth, tab_});
  buttons.push_back({EventChoiceId(), Choice::Event, "Mode", EventTypeName(type_), kMargin, kEventTop, f.listWidth, static_cast<int>(type_)});
  if (games.size() > 1) {
    buttons.push_back({PlayedChoiceId(), Choice::Played, "Played as", content_.games[static_cast<size_t>(played_)].name, f.boardX, kTabsTop, width,
                       static_cast<int>(std::find(games.begin(), games.end(), played_) - games.begin())});
  }
  buttons.push_back({WhoseChoiceId(), Choice::Whose, "Runs", kWhose[static_cast<size_t>(whose_)], f.boardX + static_cast<float>(across - 2) * (width + kTabGap), kTabsTop, width, static_cast<int>(whose_)});
  buttons.push_back({RiderChoiceId(), Choice::Rider, "Rider", rider == riders.end() ? "All" : rider->second, f.boardX + f.boardWidth - width, kTabsTop, width, rider == riders.end() ? 0 : static_cast<int>(rider - riders.begin())});
  const bool any = !Runs(CourseId()).empty();
  for (size_t i = 0; i < buttons.size(); ++i) {
    const Button& b = buttons[i];
    const Rect at(b.x, b.y, b.width, kTabHeight);
    if (open_ == b.opens) openAt_ = at;
    if (detail::DropDownButton(f, theme_, b.id, at, b.label, b.value, open_ == b.opens)) {
      open_ = b.opens;
      openAt_ = at;
      focusNext_ = EntryId(b.chosen);
    }
    const ui::WidgetId below = Maps().empty() ? BackId() : MapId(map_);
    if (b.opens == Choice::Maps || b.opens == Choice::Event) {  // one over the other
      f.ui.LinkNav(b.id, ui::NavDirection::Right, FirstChoiceOnRight());
      f.ui.LinkNav(b.id, ui::NavDirection::Down, b.opens == Choice::Maps ? EventChoiceId() : below);
      if (b.opens == Choice::Event && !content_.games.empty()) f.ui.LinkNav(b.id, ui::NavDirection::Up, MapsChoiceId());
      continue;
    }
    const bool first = b.id == FirstChoiceOnRight();
    f.ui.LinkNav(b.id, ui::NavDirection::Left, !first ? buttons[i - 1].id : content_.games.empty() ? EventChoiceId() : MapsChoiceId());
    if (i + 1 < buttons.size()) f.ui.LinkNav(b.id, ui::NavDirection::Right, buttons[i + 1].id);
    f.ui.LinkNav(b.id, ui::NavDirection::Down, any ? RunId(runScroll_) : below);
  }
}

void LeaderboardScreen::DrawOpenChoice(const LeaderboardFrame& f) {
  const std::vector<int> games = PlayedGames();
  std::vector<std::string> names;
  int chosen = 0;
  ui::WidgetId button = ui::kNoWidget;
  if (open_ == Choice::Maps) {
    for (const LobbyGame& g : content_.games) names.push_back(g.name);
    chosen = tab_, button = MapsChoiceId();
  } else if (open_ == Choice::Event) {
    for (const EventType type : Modes()) {
      if (type == type_) chosen = static_cast<int>(names.size());
      names.push_back(EventTypeName(type));
    }
    button = EventChoiceId();
  } else if (open_ == Choice::Whose) {
    names.assign(std::begin(kWhose), std::end(kWhose));
    chosen = static_cast<int>(whose_), button = WhoseChoiceId();
  } else if (open_ == Choice::Rider) {
    const std::vector<std::pair<std::string, std::string>> riders = Riders();
    for (size_t i = 0; i < riders.size(); ++i) {
      names.push_back(riders[i].second);
      if (riders[i].first == rider_) chosen = static_cast<int>(i);
    }
    button = RiderChoiceId();
  } else if (open_ == Choice::Run) {
    const std::vector<const LeaderboardRun*> runs = Runs(CourseId());
    if (run_ >= static_cast<int>(runs.size())) {  // it went meanwhile
      open_ = Choice::None;
      focusMap_ = true;
      return;
    }
    std::vector<Ask> asks;
    const LeaderboardRun& run = *runs[static_cast<size_t>(run_)];
    if (canRace_ && !(run.ghost.empty() && run.onServer.empty())) {
      asks.insert(asks.end(), {Ask::Race, Ask::Watch});
      names.insert(names.end(), {"Race this ghost", "Watch replay"});
      // One of another version doesn't ride the same any more, whether it was honest or not.
      if (run.version.empty() && run.onServer.empty()) asks.push_back(Ask::Validate), names.push_back("Validate run");
    }
    if (!run.shared && !run.ghost.empty()) asks.push_back(Ask::Export), names.push_back("Save as a file");
    if (!run.shared) asks.push_back(Ask::Remove), names.push_back("Delete run");
    else if ( run.onServer.empty()) asks.push_back(Ask::Remove), names.push_back(sure_ ? "Select again to remove it" : "Remove");
    const detail::DropDownPick pick = detail::DropDownList(f, theme_, openAt_, names, -1, &EntryId);
    if (pick.entry >= 0 && asks[static_cast<size_t>(pick.entry)] == Ask::Remove && run.shared && !sure_) {
      sure_ = true;
      return;
    }
    if (pick.entry >= 0) asked_ = {asks[static_cast<size_t>(pick.entry)], *runs[static_cast<size_t>(run_)]};
    if (!pick.close) return;
    if (asked_.what == Ask::Remove && asked_.run.shared) focusMap_ = true;
    else focusNext_ = RunId(run_);
    open_ = Choice::None;
    return;
  } else {
    for (const int g : games) names.push_back(content_.games[static_cast<size_t>(g)].name);
    chosen = static_cast<int>(std::find(games.begin(), games.end(), played_) - games.begin()), button = PlayedChoiceId();
  }
  const detail::DropDownPick pick = detail::DropDownList(f, theme_, openAt_, names, chosen, &EntryId);
  if (pick.entry >= 0) {
    if (open_ == Choice::Maps) ShowTab(pick.entry);
    else if (open_ == Choice::Event) type_ = Modes()[static_cast<size_t>(pick.entry)], map_ = MapFor(Maps(), map_, type_);
    else if (open_ == Choice::Whose) whose_ = static_cast<Whose>(pick.entry);
    else if (open_ == Choice::Rider) rider_ = Riders()[static_cast<size_t>(pick.entry)].first;
    else played_ = games[static_cast<size_t>(pick.entry)];
  }
  if (!pick.close) return;
  focusNext_ = button;
  open_ = Choice::None;
}

void LeaderboardScreen::DrawMaps(const LeaderboardFrame& f) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const std::vector<LobbyMap>& maps = Maps();
  const std::vector<int> listed = Listed();
  const int count = static_cast<int>(listed.size());
  const float height = f.pageBottom - kMapsTop;
  if (count == 0) {
    f.Say(theme_.fontSemiBold, 28, kMargin + f.listWidth * 0.5f, kMapsTop + 60, f.listWidth, theme_.textDim, "This game has no maps for SSX Online.", LeaderboardFrame::Side::Centre);
    return;
  }
  const int visible = std::max(1, static_cast<int>((height + kMapGap) / (kMapHeight + kMapGap)));
  const float rowH = (height + kMapGap) / static_cast<float>(visible) - kMapGap;
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(kMargin, kMapsTop, f.listWidth, height).Contains(in.mousePos)) {
    scroll_ -= static_cast<int>(std::lround(in.wheel));
  }
  if (ui.FocusedId() != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() == MapId(listed[static_cast<size_t>(i)])) scroll_ = std::clamp(scroll_, i - visible + 1, i);
    }
  }
  lastFocus_ = ui.FocusedId();
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));
  const bool scrolls = count > visible;
  const float width = f.listWidth - (scrolls ? 20.0f : 0.0f);

  c.PushClip(f.R(kMargin - 4, kMapsTop - 4, f.listWidth + 8, height + 8));
  // One more either side of the view, for the focus to step onto.
  for (int at = std::max(0, scroll_ - 1); at <= std::min(count - 1, scroll_ + visible); ++at) {
    const int i = listed[static_cast<size_t>(at)];
    const LobbyMap& m = maps[static_cast<size_t>(i)];
    const float y = kMapsTop + static_cast<float>(at - scroll_) * (rowH + kMapGap);
    const Rect rect = f.R(kMargin, y, width, rowH);
    const ui::WidgetId id = MapId(i);
    const bool inView = at >= scroll_ && at < scroll_ + visible;
    const ui::Interaction ia = ui.Interact(id, rect, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    if (((ia.focused && ui.UsingNav()) || ia.clicked) ) map_ = i;
    const bool shown = map_ == i;
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.04f + (shown ? 0.07f : 0.0f) + 0.06f * hot), hot), theme_.Round(10 * s));
    if (shown) c.FillRect(Rect(rect.x, rect.y + 14 * s, 5 * s, rect.h - 28 * s), theme_.accent, 2.5f * s);
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    // The best run on the right; a map without any is dimmer.
    const std::vector<const LeaderboardRun*> runs = Runs(m.contentId);
    const std::string best = runs.empty() ? kEmDash : MainText(*runs.front());
    const float middle = y + rowH * 0.5f, right = kMargin + width - 20;
    const float bestWidth = c.MeasureText(theme_.fontSemiBold, 28 * s, best) / s;
    f.Say(theme_.fontSemiBold, 28, right, middle, width * 0.4f, theme_.OnRow(runs.empty() ? theme_.textDim : theme_.accent, hot), best, LeaderboardFrame::Side::Right);
    f.Say(theme_.fontSemiBold, 30, kMargin + 24, middle, width - 64 - std::min(bestWidth, width * 0.4f),
          theme_.OnRow(shown || hot > 0.5f ? theme_.textPrimary : Color::Lerp(theme_.textDim, theme_.textPrimary, runs.empty() ? 0.3f : 0.7f), hot), m.name);
    ui.LinkNav(id, ui::NavDirection::Up, at == 0 ? EventChoiceId() : MapId(listed[static_cast<size_t>(at) - 1]));
    ui.LinkNav(id, ui::NavDirection::Down, at + 1 < count ? MapId(listed[static_cast<size_t>(at) + 1]) : BackId());
    ui.LinkNav(id, ui::NavDirection::Right, Runs(CourseId()).empty() ? FirstChoiceOnRight() : RunId(map_ == i ? runScroll_ : 0));
  }
  c.PopClip();
  if (scrolls) ui::ScrollBar(ui, c, theme_, ui::HashId("boards_scroll"), f.R(kMargin + f.listWidth - 8, kMapsTop, 8, height), scroll_, visible, count);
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
  // This player's best if it is among them, with its place, else the best there is.
  const int count = static_cast<int>(runs.size()), mine = whose_ == Whose::Others ? -1 : BestPlace(whose_);
  const bool server = ShowsServer(), waits = server && !(online_.loaded && online_.ask == Wanted());
  std::string told = whose_ == Whose::Others ? "No ghosts from others here" : waits ? "Asking the server" : server ? "Nobody has a run here yet" : "Not finished yet";
  if (count > 0) {
    const LeaderboardRun& best = *runs[static_cast<size_t>(std::max(mine, 0))];
    told = std::format("{}: {} by {}", mine >= 0 ? "Your best" : "The best", ByPoints(best.type) ? MainText(best) + " points" : MainText(best), mine >= 0 || best.player.empty() ? best.character : best.player);
    if (mine >= 0 && whose_ == Whose::All) told += std::format("{}{} of {}", kDot, best.place > 0 ? best.place : mine + 1, server ? std::max(online_.of, count) : count);
  }
  f.Say(theme_.fontBold, 52, textX, kPageTop + kPad + head * 0.26f, room, theme_.textPrimary, map.name);
  // Not the map's own line, which may name the kind of event its game has it for.
  const std::string about = content_.games[static_cast<size_t>(tab_)].name + kDot + EventTypeName(type_);
  f.Say(theme_.fontSemiBold, 26, textX, kPageTop + kPad + head * 0.60f, room, theme_.textDim, about);
  f.Say(theme_.fontSemiBold, 26, textX, kPageTop + kPad + head * 0.88f, room, theme_.accent,
        told);

  // --- Its runs ---
  const float columnsY = kPageTop + kPad + head + 34;
  const float top = columnsY + 22;
  const float rowH = std::min(54.0f, (f.pageBottom - 12 - top) / static_cast<float>(kPlaces));
  const bool points = ByPoints(type_), dates = width > 760.0f;
  const float px = std::min(28.0f, rowH * 0.62f);
  const float rankX = x + kPad + 40, nameX = x + kPad + 76 + rowH, dateX = x + width - kPad - 12;
  const float secondX = dates ? dateX - 170 : dateX, mainX = secondX - (width > 760.0f ? 190.0f : 130.0f);
  const auto heading = [&](float at, const char* text, Side side) { f.Say(theme_.fontSemiBold, 22, at, columnsY, 170, theme_.textDim, text, side); };
  heading(rankX, "#", Side::Centre);
  heading(nameX, "RIDER", Side::Left);
  heading(mainX, points ? "POINTS" : "TIME", Side::Right);
  heading(secondX, points ? "TIME" : "BEHIND", Side::Right);
  if (dates) heading(dateX, "DATE", Side::Right);

  if (board_ != Board()) board_ = Board(), runScroll_ = 0;
  if (const ui::InputFrame& in = f.ui.Input(); in.wheel != 0.0f && open_ == Choice::None && f.R(x, kPageTop, width, f.pageBottom - kPageTop).Contains(in.mousePos)) runScroll_ -= static_cast<int>(std::lround(in.wheel));
  if (f.ui.FocusedId() != lastRunFocus_) {
    for (int i = 0; i < count; ++i) {
      if (f.ui.FocusedId() == RunId(i)) runScroll_ = std::clamp(runScroll_, i - kPlaces + 1, i);
    }
  }
  lastRunFocus_ = f.ui.FocusedId();
  runScroll_ = std::clamp(runScroll_, 0, std::max(0, count - kPlaces));
  if (count > kPlaces) ui::ScrollBar(f.ui, c, theme_, ui::HashId("boards_runs_scroll"), f.R(x + width - 14, top, 8, rowH * kPlaces), runScroll_, kPlaces, count);
  // Those just outside, for the focus to step onto.
  for (const int i : {runScroll_ - 1, runScroll_ + kPlaces}) {
    if (i < 0 || i >= count) continue;
    f.ui.Interact(RunId(i), f.R(x + kPad, top + static_cast<float>(i - runScroll_) * rowH, width - 2 * kPad, rowH), ui::InteractFlags::NavOnly);
  }
  for (int i = runScroll_; i < runScroll_ + kPlaces; ++i) {
    const float y = top + static_cast<float>(i - runScroll_) * rowH, middle = y + rowH * 0.5f;
    const Rect row = f.R(x + kPad, y, width - 2 * kPad, rowH);
    if (i % 2 == 0) c.FillRect(row, theme_.Ink(0.04f), theme_.Round(8 * s));
    const bool there = i < static_cast<int>(runs.size());
    float hot = 0.0f;
    if (there) {
      ui::Context& ui = f.ui;
      const ui::Interaction ia = ui.Interact(RunId(i), row);
      hot = ui.Animate(RunId(i) ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
      if (hot > 0.0f) c.FillRect(row, theme_.RowFill(theme_.Ink(0.10f * hot), hot), theme_.Round(8 * s));
      if (ia.focused && ui.UsingNav()) c.StrokeRect(row, theme_.accent, 2 * s, theme_.Round(8 * s));
      ui.LinkNav(RunId(i), ui::NavDirection::Left, MapId(map_));
      ui.LinkNav(RunId(i), ui::NavDirection::Up, i > 0 ? RunId(i - 1) : FirstChoiceOnRight());
      ui.LinkNav(RunId(i), ui::NavDirection::Down, i + 1 < count ? RunId(i + 1) : BackId());
      if (ia.clicked && (!runs[static_cast<size_t>(i)]->shared || !runs[static_cast<size_t>(i)]->ghost.empty() || (canRace_ && !runs[static_cast<size_t>(i)]->onServer.empty()))) {
        // Its menu goes under it, or as low as there is room for.
        constexpr float kMenu = 440.0f, kRoom = 290.0f;
        open_ = Choice::Run, run_ = i, sure_ = false;
        openAt_ = Rect(nameX - 14, std::min(y, f.H - kRoom - rowH), kMenu, rowH);
        focusNext_ = EntryId(0);
      }
    }
    f.Say(theme_.fontBold, px, rankX, middle, 60, !there ? theme_.textDim.MulAlpha(0.5f) : i == 0 ? theme_.accent : theme_.textPrimary, std::to_string(there && runs[static_cast<size_t>(i)]->place > 0 ? runs[static_cast<size_t>(i)]->place : i + 1), Side::Centre);
    if (!there) continue;
    const LeaderboardRun& r = *runs[static_cast<size_t>(i)];
    std::vector<const std::vector<LobbyCharacter>*> known{&content_.customCharacters};
    for (const LobbyGame& g : content_.games) known.push_back(&g.characters);
    for (const std::vector<LobbyCharacter>* const some : known) {
      for (const LobbyCharacter& who : *some) {
        if (who.contentId != r.characterId || who.image.empty()) continue;
        if (const render::CanvasImage* face = c.LoadImageFile(who.image); face && face->height > 0) {
          // Never squashed: of a wide picture (a face beside its name) only the part with the face, a little left of its middle.
          constexpr float kWidest = 1.2f, kFace = 0.28f, kEdge = 0.07f;
          const float h = rowH - 6, shape = static_cast<float>(face->width) / static_cast<float>(face->height), w = std::min(h * shape, h * kWidest);
          const float high = shape > 2.0f ? 1.0f - 2.0f * kEdge : 1.0f, wide = std::min(1.0f, kWidest * high / shape);
          const Rect part(std::clamp((shape > 2.0f ? kFace : 0.5f) - wide * 0.5f, 0.0f, 1.0f - wide), (1.0f - high) * 0.5f, wide, high);
          c.DrawImagePart(*face, part, f.R(nameX - 14 - rowH * 0.5f - w * 0.5f, y + 3, w, h));
        }
      }
    }
    // This player's own stand out among everybody's.
    const bool own = whose_ == Whose::All && !r.shared;
    if (own) c.FillRect(Rect(row.x, row.y + 6 * s, 5 * s, row.h - 12 * s), theme_.OnRow(theme_.accent, hot), 2.5f * s);
    // If riding was another then, and whether it has a ghost, which older runs haven't, nor those whose ghost was deleted.
    const std::string note = !fetching_.empty() && r.onServer == fetching_ ? "getting it" : !r.version.empty() ? r.version : r.type == EventType::TimeChallenge ? "time challenge" : !r.shared && r.ghost.empty() && r.onServer.empty() && hot > 0.5f ? "no ghost" : "";
    const float noteWidth = note.empty() ? 0.0f : std::min(150.0f, c.MeasureText(theme_.fontRegular, px * 0.8f * s, note) / s) + 16;
    f.Say(theme_.fontRegular, px * 0.8f, mainX - 160, middle, 150, theme_.OnRow(theme_.textDim, hot), note, Side::Right);
    f.Say(theme_.fontSemiBold, px, nameX, middle, mainX - 150 - nameX - (!r.shared && r.ghost.empty() ? std::max(110.0f, noteWidth) : noteWidth), theme_.OnRow(own ? theme_.accent : theme_.textPrimary, hot),
          own ? "You" + std::string(kDot) + r.character : r.player.empty() ? r.character : r.player + kDot + r.character);
    f.Say(theme_.fontBold, px, mainX, middle, 150, theme_.OnRow(i == 0 ? theme_.accent : theme_.textPrimary, hot), MainText(r), Side::Right);
    const double behind = static_cast<double>(Hundredths(r.time) - Hundredths(runs.front()->time)) / 100.0;  // between the times as shown
    f.Say(theme_.fontSemiBold, px, secondX, middle, 150, theme_.OnRow(theme_.textDim, hot), points ? RunTimeText(r.time) : i == 0 ? std::string(kEmDash) : "+" + RunTimeText(behind), Side::Right);
    if (dates) f.Say(theme_.fontRegular, px * 0.9f, dateX, middle, 150, theme_.OnRow(theme_.textDim, hot), r.when > 0 ? DateText(r.when) : std::string(kEmDash), Side::Right);
  }
}

}  // namespace ssx::launcher
