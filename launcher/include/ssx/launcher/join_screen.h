#pragma once

#include "ssx/launcher/settings.h"
#include "ssx/launcher/text_keyboard.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ssx::launcher {

// The kinds of event. A room's is told on the network by its number, so new ones go at the end.
enum class EventType { Race, Slopestyle, MirrorRace, MirrorSlopestyle, Freeride, Knockdown, TimeChallenge, Count };
// As the menus list them.
inline constexpr EventType kListedEvents[] = {EventType::Race, EventType::Slopestyle, EventType::MirrorRace, EventType::MirrorSlopestyle, EventType::TimeChallenge, EventType::Knockdown, EventType::Freeride};
// Whether picking a map that is listed for a race and for points leaves it as it is, rather than picking that event.
constexpr bool OnAnyMap(EventType type) { return type == EventType::Knockdown || type == EventType::TimeChallenge; }
constexpr bool WithoutOpponents(EventType type) { return type == EventType::Freeride || type == EventType::TimeChallenge; }  // no computer riders
constexpr bool ByPoints(EventType type) { return type == EventType::Slopestyle || type == EventType::MirrorSlopestyle; }
constexpr bool OnLeaderboards(EventType type) { return type < EventType::Freeride || type == EventType::TimeChallenge; }
// The event whose board it is on: a time challenge's runs are among the races'.
constexpr EventType BoardOf(EventType type) { return type == EventType::TimeChallenge ? EventType::Race : type; }
// Of the two that a map can be for, race or slopestyle, the one that this is held like.
constexpr EventType MapEvent(EventType type) { return ByPoints(type) ? EventType::Slopestyle : EventType::Race; }

// In place of a game or a map in a vote: any of them, whichever chance picks.
inline constexpr const char* kAnyPick = "*";
// Or, for a map, any of one game's.
inline std::string AnyMapOf(const std::string& gameId) { return gameId + "/" + kAnyPick; }

// What a player of a party would play next, where they have a say in it.
struct PartyPick {
  std::string gameId, courseId;  // empty: nothing yet, or no vote on it
  EventType event = EventType::Race;  // race or slopestyle, for a map that is listed for each
  bool Empty() const { return courseId.empty(); }
  bool operator==(const PartyPick&) const = default;
};

// One of those in an online party, for the lobby.
struct PartyPlayer {
  std::string name;
  std::string characterId;  // a content id; what this machine doesn't know is shown without a name
  bool me = false;
  bool host = false;
  bool ready = false;
  bool canPlay = false;     // has what the event needs
  bool riding = false;      // in a race that is on
  PartyPick pick;           // for the next event
  std::vector<std::string> games;  // that they have, by id; empty: not known
  enum class Signal { Good, Poor, Bad, Lost } signal = Signal::Good;  // of their connection
  int ping = -1;            // of it, there and back in ms: to the host, and the host's to the server, 0 without one; below 0: not known
  std::string tag;          // what the server says they are, such as "Admin"; empty for most
  int slot = 0;             // what the server knows them by, for the host to remove them; 0: they can't be
};

// A party that others can find: on this network, or on the official server's list.
struct ListedRoom {
  std::string id;            // to join it by: its address on this network, or the server's name for it
  std::string name;          // its own; often empty
  std::string host;          // the player's name
  std::string gameId;        // the game it is played as
  std::string courseId;      // content id; one that isn't installed here is shown as such
  EventType type = EventType::Race;
  int players = 0, most = 0;
  bool raceOn = false;       // who joins now waits for the next one
  bool otherVersion = false; // of SSX Universe: they can't play together
  int ping = -1;             // ms; -1 if it isn't known
  std::string tag;           // of its host, as PartyPlayer::tag
  std::string owner;         // of a room that no player hosts: whose it is, if it is a player's
  bool mine = false;         // that is this player
  bool direct = false;       // on its owner's machine, which sees the address of who joins
};

// What the server lets a player do in parties there: it checks each time, so this is only which buttons to show.
struct StaffPowers {
  bool remove = false, hide = false, close = false, rooms = false;
  bool control = false;  // of rooms, for themselves or to give to others, and larger ones
  bool Any() const { return remove || hide || close || rooms || control; }
};

struct LobbyContent;  // event_lobby_screen.h

// How the host keeps the party, whatever is played (Room settings).
struct RoomSettings {
  int most = kUsualRoomPlayers;  // players
  bool open = true;             // others can still come in; a new party always is
  bool listed = false;          // others find it in the list of rooms; only its host knows
  int toFinish = 60;            // seconds for the others once somebody has finished
  NextEvent nextGame = NextEvent::Host, nextMap = NextEvent::Host;
  bool chat = true;             // players can write to each other in the lobby
  std::string name;             // empty for none; see SanitizeRoomName
  bool operator==(const RoomSettings&) const = default;
};

// The online party this player is in, as the app tells the launcher every frame: the launcher knows nothing of networks.

// What can be typed to say in a lobby (online::kChatMaxChars).
inline constexpr size_t kChatMaxChars = 120;

struct PartyView {
  enum class State { None, Connecting, Open };
  State state = State::None;
  bool host = false;
  bool askSharing = false;  // whether to share outfits from mods hasn't been said yet, and somebody wears one
  bool sharesThere = false;  // they would go through the official server
  bool raceOn = false;      // without this player, who can join the next one
  bool canWatch = false;    // and look on at this one meanwhile
  int most = 0;             // players there is room for
  RoomSettings room;        // the host's
  u32 turn = 0;             // another one for each event: what was picked before is over
  bool won = false;         // what the winner picks (RoomSettings) is this player's to pick
  std::string picker;       // or that of somebody else than the host: whose
  std::string address;      // for the host to give to the others; while connecting, where to
  bool server = false;      // through the official server
  bool roomHosts = false;   // which holds the party itself (online::PartyRoom::server): no player is its host
  bool sets = false;        // but it takes the event and room settings from this player, who made it or was given control of it
  bool mine = false;        // who made it is this player
  bool large = false;       // it can have more players than most rooms, if this player sets it to
  std::string keeper;       // the other player from whom it takes them
  bool settling = false;    // and hasn't answered yet to what they changed
  std::optional<int> startsIn;  // seconds until it starts the next event by itself
  std::string code;         // to join it by, for the host to give to the others
  std::string gameId, courseId;  // what the host chose
  std::map<std::string, std::string> choices;  // of the game's event options
  EventType eventType = EventType::Race;
  int opponents = 0;  // computer riders
  bool ridesComputers = false;  // no player hosts, and it is this player who says how many there are
  std::vector<PartyPlayer> players;
  // What somebody painted that was seen here, which can be reported to the server; they may have left since.
  struct Painted {
    int number = 0;
    std::string name, characterId;
  };
  std::vector<Painted> painted;
  // What was said in the lobby, the latest last, as it may be shown.
  struct Line {
    std::string name, text;
    bool me = false;
  };
  std::vector<Line> chat;
  // What can be reported to the server of it, the latest last, with what goes along: what they wrote before.
  struct Reportable {
    int number = 0;
    std::string name, text;
    std::vector<std::string> before;
  };
  std::vector<Reportable> reportable;
  bool chatPasses = true;  // off: whoever runs the server has turned chat off, whatever the room has
  bool canSay = false;  // this player can say something: not too much at once
  bool onlyReads = false;  // of the chat: they aren't signed in to the server that the party is on
  StaffPowers powers;  // this player's here
  // Who is in it besides this player by the server's word, for those with powers.
  struct Seat {
    int slot = 0;
    std::string name;
  };
  std::vector<Seat> seats;
};

enum class JoinAction { None, Back, Host, Join, JoinRoom, Cancel };

// Direct Connect before there is a party: host one, join a public one on this network from a list, or any by its host's
// address, which can be put in with a controller on the keypad beside it. The name that the others see is at the bottom left:
// Online Play has the account's instead.
class JoinScreen {
public:
  explicit JoinScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  // Edits `online` (the address and the username) in place. While connecting, all there is to do is to stop it.
  JoinAction Update(ui::Context& ui, render::Canvas& canvas, OnlineSettings& online, const PartyView& party, const std::vector<ListedRoom>& rooms, const LobbyContent& content);
  const std::string& Room() const { return room_; }  // JoinRoom: its id

  static ui::WidgetId HostId();
  static ui::WidgetId RoomId(int index);
  static ui::WidgetId AddressId();
  static ui::WidgetId JoinId();
  static ui::WidgetId KeyId(int key);  // 0 to 11, row by row
  static ui::WidgetId UsernameId();
  static ui::WidgetId BackId();
  bool EditingUsername() const { return editing_ == UsernameId(); }
  bool KeyboardOpen() const { return keyboard_.IsOpen(); }  // the letters a controller types the username with

private:
  ui::Theme theme_;
  ui::WidgetId editing_ = ui::kNoWidget;
  bool wasConnecting_ = false;
  TextKeyboard keyboard_;
  bool keyboardNew_ = false;  // opened in this frame
  std::string room_;
  int scroll_ = 0;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
