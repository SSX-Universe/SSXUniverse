#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

// One finished run, as the app hands it over: in any order.
struct LeaderboardRun {
  std::string courseId;     // the map's content id
  std::string gameId;       // the game it was played as
  EventType type = EventType::Race;
  std::string characterId;  // content id
  std::string character;    // their name
  double time = 0.0;        // seconds
  u32 points = 0;
  i64 when = 0;             // Unix time; 0 if it isn't known
  std::string ghost = {};   // the file to race against it by; empty for none
  bool shared = false;      // somebody else's, from a file
  std::string player = {};  // what they call themselves; may be empty
  std::string version = {};  // set if riding was another when it was ridden: "Version 0.0.3", or "Old version" if it isn't known which
  std::string onServer = {};  // what the server knows it by, to get its ghost from there; empty for a run of this machine
  int place = 0;             // on the server's leaderboard; 0 for a run of this machine
  std::string record = {};   // what this machine knows the player's own run by, to delete it; empty if it isn't among their best here
};

// Which leaderboard the player looks at.
struct BoardAsk {
  std::string courseId, gameId;  // of the map; the game it was played as
  EventType type = EventType::Race;
  std::string riderId;           // only their runs; empty for everybody's
  bool operator==(const BoardAsk&) const = default;
};

// The official server's leaderboards as far as the app has them. Whatever isn't Ready, the runs of this machine are shown.
struct OnlineBoards {
  enum class State { None, SignIn, Loading, Ready, Unreachable };  // None: there is no server
  State state = State::None;
  bool wrongVersion = false;         // Unreachable: as the server doesn't take this build
  bool offline = false;              // or as it is switched off
  BoardAsk ask;                      // what the rest is about
  std::vector<LeaderboardRun> bests;  // of every map
  bool loaded = false;               // `runs` and `of` have come
  std::vector<LeaderboardRun> runs;  // best first; `shared` for everybody's but this player's
  int of = 0;                        // how many there are on the server
};

std::string RunTimeText(double seconds);  // 83.456 as "1:23.45"
std::string PointsText(u32 points);       // 1234567 as "1,234,567"

// The leaderboards of SSX Online, opened from its menu and from an event's lobby:
//   left     drop-downs for whose maps and the kind of event, and under them that game's maps, each with the best run in that
//            kind of event. Only the drop-down changes the kind, never a map
//   top      drop-downs: the game the runs were played as, whose runs, and which rider's; everybody is on one board
//   right    the map that has the focus: its picture and its runs, everybody's, this player's or those in files from others,
//            as many as there are; a button (InputFrame::navPickUp) goes to this player's best. One with a
//            ghost can be raced against, watched, checked, handed on as a file, or removed: somebody else's run, or the ghost of one's own
//   bottom   Back
// Everybody's runs are the official server's while it can be reached, and otherwise the runs of this machine with those in files.
class LeaderboardScreen {
public:
  explicit LeaderboardScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  // The installed games, with their maps, and who has portraits.
  void SetContent(LobbyContent content);
  void SetRuns(std::vector<LeaderboardRun> runs) { runs_ = std::move(runs); }

  void SetOnline(OnlineBoards online);
  BoardAsk Wanted() const { return {CourseId(), PlayedAs(), type_, rider_}; }  // for SetOnline
  bool SignedIn() const { return online_.state != OnlineBoards::State::None && online_.state != OnlineBoards::State::SignIn; }
  bool ShowsServer() const { return whose_ == Whose::All && online_.state == OnlineBoards::State::Ready; }

  void Open();  // on the latest run, or else the first map
  void OpenAt(const std::string& courseId, EventType type, const std::string& playedAs);

  // What was asked for with a run.
  enum class Ask { None, Race, Watch, Validate, Export, Remove };
  struct Asked {
    Ask what = Ask::None;
    LeaderboardRun run;
  };
  Asked TakeAsked() { return std::exchange(asked_, {}); }
  void SetFetching(std::string run) { fetching_ = std::move(run); }  // the one whose ghost is on its way (LeaderboardRun::onServer)
  void SetCanRace(bool can) { canRace_ = can; }  // or watch; not in a party
  ui::WidgetId LastRunId() const { return RunId(run_); }  // of the one whose menu was open last
  enum class Whose { All, Mine, Others };
  void Show(Whose whose) { whose_ = whose; }
  void ShowRider(std::string characterId) { rider_ = std::move(characterId); }  // only their runs; empty for everybody's
  const std::string& Rider() const { return rider_; }
  bool HasBest() const;  // whether there is a run of this player's to go to

  // False once the player leaves.
  bool Update(ui::Context& ui, render::Canvas& canvas);

  static ui::WidgetId MapsChoiceId();  // each opens a drop-down
  static ui::WidgetId EventChoiceId();
  static ui::WidgetId PlayedChoiceId();
  static ui::WidgetId WhoseChoiceId();
  static ui::WidgetId RiderChoiceId();
  static ui::WidgetId RunId(int place);
  static ui::WidgetId EntryId(int entry);  // of the one that is open
  static ui::WidgetId MapId(int index);
  static ui::WidgetId BackId();

  const LobbyContent& Content() const { return content_; }
  std::string CourseId() const;  // of the map that is shown
  EventType Event() const { return type_; }
  std::string PlayedAs() const;  // a game's id
  Whose Shown() const { return whose_; }
  // The runs that are shown for a map, best first.
  std::vector<const LeaderboardRun*> Runs(const std::string& courseId) const { return Runs(courseId, type_); }
  std::vector<const LeaderboardRun*> Runs(const std::string& courseId, EventType type) const;
  std::vector<const LeaderboardRun*> Runs(const std::string& courseId, EventType type, Whose whose) const;

private:
  enum class Choice { None, Maps, Event, Played, Whose, Rider, Run };
  const std::vector<LobbyMap>& Maps() const;
  std::vector<int> PlayedGames() const;  // those that events can be played as
  void ShowTab(int tab);
  std::vector<int> Listed() const;  // which of Maps() are listed for the kind of event: each course once
  ui::WidgetId FirstChoiceOnRight() const;
  std::vector<std::pair<std::string, std::string>> Riders() const;  // who can be picked, by content id, with their names: everybody, then who has runs here
  int BestPlace(Whose whose) const;  // of this player's best run among those of the map that is shown; -1 for none
  void GoToBest();
  std::string Board() const;  // which list of runs is shown
  void DrawChoices(const struct LeaderboardFrame& f);
  void DrawOpenChoice(const struct LeaderboardFrame& f);  // over everything else
  void DrawMaps(const struct LeaderboardFrame& f);
  void DrawBoard(const struct LeaderboardFrame& f);

  ui::Theme theme_;
  LobbyContent content_;
  std::vector<LeaderboardRun> runs_;
  OnlineBoards online_;
  BoardAsk ridersOf_;  // the server's board that onlineRiders_ have runs on
  std::vector<std::pair<std::string, std::string>> onlineRiders_;
  int tab_ = 0;     // whose maps
  int map_ = 0;     // which of them
  int played_ = 0;  // index into content_.games
  EventType type_ = EventType::Race;
  int scroll_ = 0;
  Whose whose_ = Whose::All;
  std::string rider_;  // content id
  std::string board_;     // the one that runScroll_ is of
  int runScroll_ = 0;
  ui::WidgetId lastRunFocus_ = ui::kNoWidget;
  bool canRace_ = true;
  std::string fetching_;
  Asked asked_;
  int run_ = 0;       // the one whose menu is open
  bool sure_ = false;  // its Remove was pressed once
  Choice open_ = Choice::None;  // the drop-down
  Rect openAt_{};               // its button, in virtual units
  bool focusMap_ = false;       // on the next frame
  // Too: moved at once, the press that moved the focus would press what gets it as well.
  ui::WidgetId focusNext_ = ui::kNoWidget;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
