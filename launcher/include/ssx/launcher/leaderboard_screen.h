#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

// One finished run, as the app hands it over: best first among those of the same map, game and kind of event.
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
};

std::string RunTimeText(double seconds);  // 83.456 as "1:23.45"
std::string PointsText(u32 points);       // 1234567 as "1,234,567"

// The leaderboards of SSX Online, opened from its menu and from an event's lobby:
//   left     drop-downs for whose maps and the kind of event, and under them that game's maps, each with the best run in that
//            kind of event. Only the drop-down changes the kind, never a map
//   top      drop-downs: the game the runs were played as, and whose runs
//   right    the map that has the focus: its picture and its runs, this player's or those in files from others. One with a
//            ghost can be raced against, watched, checked, handed on as a file or, if it is somebody else's, removed
//   bottom   Back
// They hold this machine's runs until SSX Online has its services.
class LeaderboardScreen {
public:
  explicit LeaderboardScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  // The installed games, with their maps, and who has portraits.
  void SetContent(LobbyContent content);
  void SetRuns(std::vector<LeaderboardRun> runs) { runs_ = std::move(runs); }

  void Open();  // on the latest run, or else the first map
  void OpenAt(const std::string& courseId, EventType type, const std::string& playedAs);

  // What was asked for with a run.
  enum class Ask { None, Race, Watch, Validate, Export, Remove };
  struct Asked {
    Ask what = Ask::None;
    LeaderboardRun run;
  };
  Asked TakeAsked() { return std::exchange(asked_, {}); }
  void SetCanRace(bool can) { canRace_ = can; }  // or watch; not in a party
  ui::WidgetId LastRunId() const { return RunId(run_); }  // of the one whose menu was open last
  void ShowShared(bool shared) { shared_ = shared; }

  // False once the player leaves.
  bool Update(ui::Context& ui, render::Canvas& canvas);

  static ui::WidgetId MapsChoiceId();  // each opens a drop-down
  static ui::WidgetId EventChoiceId();
  static ui::WidgetId PlayedChoiceId();
  static ui::WidgetId WhoseChoiceId();
  static ui::WidgetId RunId(int place);
  static ui::WidgetId EntryId(int entry);  // of the one that is open
  static ui::WidgetId MapId(int index);
  static ui::WidgetId BackId();

  const LobbyContent& Content() const { return content_; }
  std::string CourseId() const;  // of the map that is shown
  EventType Event() const { return type_; }
  std::string PlayedAs() const;  // a game's id
  // The runs that are shown for a map.
  std::vector<const LeaderboardRun*> Runs(const std::string& courseId) const { return Runs(courseId, type_); }
  std::vector<const LeaderboardRun*> Runs(const std::string& courseId, EventType type) const;

private:
  enum class Choice { None, Maps, Event, Played, Whose, Run };
  const std::vector<LobbyMap>& Maps() const;
  std::vector<int> PlayedGames() const;  // those that events can be played as
  void ShowTab(int tab);
  std::vector<int> Listed() const;  // which of Maps() are listed for the kind of event: each course once
  ui::WidgetId FirstChoiceOnRight() const;
  void DrawChoices(const struct LeaderboardFrame& f);
  void DrawOpenChoice(const struct LeaderboardFrame& f);  // over everything else
  void DrawMaps(const struct LeaderboardFrame& f);
  void DrawBoard(const struct LeaderboardFrame& f);

  ui::Theme theme_;
  LobbyContent content_;
  std::vector<LeaderboardRun> runs_;
  int tab_ = 0;     // whose maps
  int map_ = 0;     // which of them
  int played_ = 0;  // index into content_.games
  EventType type_ = EventType::Race;
  int scroll_ = 0;
  bool shared_ = false;  // others' runs instead of this player's
  bool canRace_ = true;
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
