#pragma once

#include "ssx/launcher/settings.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <map>
#include <string>
#include <vector>

namespace ssx::launcher {

// One of those in an online party, for the lobby.
struct PartyPlayer {
  std::string name;
  std::string characterId;  // a content id; what this machine doesn't know is shown without a name
  bool me = false;
  bool host = false;
  bool ready = false;
  bool canPlay = false;     // has what the event needs
  bool riding = false;      // in a race that is on
  enum class Signal { Good, Poor, Bad, Lost } signal = Signal::Good;  // of their connection
};

// The kinds of event every SSX game has, as the menus list them.
enum class EventType { Race, Slopestyle, MirrorRace, MirrorSlopestyle, Freeride, Count };  // those without a leaderboard last
constexpr bool ByPoints(EventType type) { return type == EventType::Slopestyle || type == EventType::MirrorSlopestyle; }
constexpr bool OnLeaderboards(EventType type) { return type != EventType::Freeride; }
// Of the two that a map can be for, race or slopestyle, the one that this is held like.
constexpr EventType MapEvent(EventType type) { return ByPoints(type) ? EventType::Slopestyle : EventType::Race; }

// How the host keeps the party, whatever is played (Room settings).
struct RoomSettings {
  int most = kMostRoomPlayers;  // players
  bool open = true;             // others can still come in; a new party always is
  int toFinish = 60;            // seconds for the others once somebody has finished
  bool operator==(const RoomSettings&) const = default;
};

// The online party this player is in, as the app tells the launcher every frame: the launcher knows nothing of networks.

struct PartyView {
  enum class State { None, Connecting, Open };
  State state = State::None;
  bool host = false;
  bool askSharing = false;  // whether to share outfits from mods hasn't been said yet, and somebody wears one
  bool raceOn = false;      // without this player, who can join the next one
  int most = 0;             // players there is room for
  RoomSettings room;        // the host's
  std::string address;      // for the host to give to the others; while connecting, where to
  std::string gameId, courseId;  // what the host chose
  std::map<std::string, std::string> choices;  // of the game's event options
  EventType eventType = EventType::Race;
  int opponents = 0;  // computer riders, whom the host rides
  std::vector<PartyPlayer> players;
};

enum class JoinAction { None, Back, Host, Join, Cancel };

// Direct Connect before there is a party: host one, or join one by its host's address, which can be put in with a controller
// on the keypad beside it.
class JoinScreen {
public:
  explicit JoinScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  // Edits `online` (the address) in place. While connecting, all there is to do is to stop it.
  JoinAction Update(ui::Context& ui, render::Canvas& canvas, OnlineSettings& online, const PartyView& party);

  static ui::WidgetId HostId();
  static ui::WidgetId AddressId();
  static ui::WidgetId JoinId();
  static ui::WidgetId KeyId(int key);  // 0 to 11, row by row
  static ui::WidgetId BackId();

private:
  ui::Theme theme_;
  ui::WidgetId editing_ = ui::kNoWidget;
  bool wasConnecting_ = false;
};

}  // namespace ssx::launcher
