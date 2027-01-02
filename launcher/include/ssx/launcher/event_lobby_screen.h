#pragma once

#include "ssx/launcher/game_catalog.h"
#include "ssx/launcher/join_screen.h"
#include "ssx/launcher/text_keyboard.h"
#include "ssx/launcher/settings.h"
#include "ssx/render/button_images.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <array>
#include <map>
#include <set>
#include <span>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

// What an event can be set up with, per installed game. The real lists come from each
// game's content provider once games can be hosted (ROADMAP Phase 9); the launcher never
// names a game's maps or characters itself.
// A map (course) as the lobby shows it.
// `image` is a picture for each: relative to the game's art folder in GameEventLists
// (e.g. "courses/ARA1.tga"), a full path once BuildLobbyContent has resolved it, empty if none.
struct LobbyMap {
  std::string name;
  std::string detail;  // a short line beside it, e.g. "Peak 1 · Race"; may be empty
  std::string image;
  std::string contentId = {};  // what SSX Online loads it by ("<game>/course/<code>"); empty if it can't yet
  EventType event = EventType::Race;  // the kind of event its game has it for; any kind can be held on it.
                                      // Listed once for each kind (MapFor), it is only held as that kind
  bool onlyFreeride = false;          // nothing but a freeride can be held on it, and it is only listed for one
  bool operator==(const LobbyMap&) const = default;
};
// Which of `maps` to show for a kind of event on the one at `index`: another with the same content id if that is the one
// for it, such as the race and the showoff down the same peak, else the same one; or the first, for an event that can't be
// held on it (LobbyMap::onlyFreeride).
int MapFor(const std::vector<LobbyMap>& maps, int index, EventType type);
// Whether it is listed once for each kind of event.
bool HasMapForEach(const std::vector<LobbyMap>& maps, int index);
struct LobbyCharacter {
  std::string name;
  std::string image;
  std::string contentId = {};  // what SSX Online loads them by ("<game>/rider/<name>"); empty if it can't yet
  bool cheat = false;          // no computer rider is them
  bool extra = false;          // nobody that a player of the game itself can choose without a cheat: no outfits are made for them
  bool operator==(const LobbyCharacter&) const = default;
};
// Characters that players made have ids that begin like this. Only who made one knows its name.
inline constexpr std::string_view kCustomCharacterIds = "made/";
inline constexpr const char* kCustomCharacter = "Custom character";

// Something to choose about events that are played as a game, which only that game knows the meaning of.
struct LobbyOption {
  std::string key, name;
  struct Choice {
    std::string id, name;
    std::string about = {};  // what it does, in a line under the settings
  };
  std::vector<Choice> choices;
  std::string standard;
  bool forOpponents = false;  // only matters with computer riders
  bool modifier = false;      // on the page of modifiers
  bool everyGame = false;     // the same one in every game: a choice stays when the game changes, and is only said once it isn't the usual one
  bool notInKnockdown = false;
};

// A type of board of a game's riders, for who paints one (the Workshop's Board Studio).
struct LobbyBoard {
  std::string name;
  std::string contentId;  // "<game>/board/<type>"
  bool operator==(const LobbyBoard&) const = default;
};

struct LobbyGame {
  std::string id;    // game id, e.g. "ssx3"
  std::string name;  // shown to the player
  std::vector<LobbyMap> maps;
  std::vector<LobbyCharacter> characters;
  std::vector<LobbyOption> options;
  std::vector<LobbyBoard> boards = {};
  // Lists that are numbered stand-ins (the game gave none); the screen says so.
  bool listedOnly = false;  // SSX Online can't play as this game yet
  bool placeholderMaps = false;
  bool placeholderCharacters = false;
};
struct LobbyContent {
  std::vector<LobbyGame> games;
  // Player-made content (mod support, ROADMAP); none yet.
  std::vector<LobbyMap> customMaps;
  std::vector<LobbyCharacter> customCharacters;
};

// Lists a game supplies for its events. The app gathers these from the game modules; an
// empty list means the game gave none.
struct GameEventLists {
  std::string gameId;
  std::vector<LobbyMap> maps;
  std::vector<LobbyCharacter> characters;
  std::vector<LobbyOption> options = {};
  std::vector<LobbyBoard> boards = {};
  bool listedOnly = false;  // SSX Online can't play as this game yet
};

// The lobby's content: every installed game, with the lists its module gave and numbered
// stand-ins for the rest. Pictures resolve against each entry's art folder (GameEntry::artDir);
// without one they are dropped.
LobbyContent BuildLobbyContent(const std::vector<GameEntry>& entries, const std::vector<GameEventLists>& lists);

// An earlier run that can be raced against, best first among those of the same map, game and kind of event, the player's own
// before others'.
struct LobbyGhost {
  std::string courseId, gameId;
  EventType type = EventType::Race;
  std::string name;  // what it came to, and who rode it
  std::string file;
  bool shared = false;  // somebody else's
};

// Event settings every SSX game shares; the others are each game's LobbyOptions.
const char* EventTypeName(EventType type);
inline constexpr int kMaxOpponents = 5;  // in a party
inline constexpr int kMostOpponentsKept = 6;  // with more, players or computers, a run leaves no ghost and no best run
struct EventSettings {
  EventType type = EventType::Race;
  int opponents = kMaxOpponents;  // computer-controlled riders; a full field by default
};

// Single Event uses this lobby locally. In an online party the right side lists everybody in it, only the host chooses
// the game and the map, and the others say that they are ready instead of starting.
enum class LobbyKind { SingleEvent, Online };

// An entry picked from a tabbed list: a tab per installed game, then Custom. Maps and
// characters are not tied to the event's game: mixing them is the point of SSX Online.
struct ListChoice {
  int tab = 0;    // index into LobbyContent::games, or games.size() for Custom
  int index = 0;  // into that tab's list
  bool operator==(const ListChoice&) const = default;
};
using MapChoice = ListChoice;
using CharacterChoice = ListChoice;

// One seat in the lobby. Seat 0 is the host (keyboard or whichever controller drives the
// menus); seats after it are splitscreen guests, each on a controller of their own.
inline constexpr int kMaxLocalPlayers = 4;
struct LobbySeat {
  bool taken = false;
  ui::InputSource source = ui::kNoInputSource;  // the device a guest plays on
  CharacterChoice character;
  std::map<std::string, std::string> outfits;  // what a guest put on whom here, by content id; gone when they leave
};

// Start: in a party, the host's only. Ready itself is kept by the screen.
enum class LobbyAction { None, Back, Start, Outfits, Leaderboard, RemovePlayer, ReportPicture, ReportChat, SignInToChat, HidePicture, Order, CloseParty, Watch };
// Order: `order` for a room that no player hosts, "pick" (with the map and the kind of event), "start" or "end",
// and who has control of it: "take", "give" (to whom is in `slot`) or "release".
struct LobbyResult {
  LobbyAction action = LobbyAction::None;
  int seat = 0;  // Outfits: whose
  int slot = 0;  // RemovePlayer, HidePicture: whom, by PartyPlayer::slot; ReportPicture, ReportChat: which, by its number in the PartyView
  std::string order, courseId;
  EventType eventType = EventType::Race;
};

// A party shown together in the picture behind their lobby, which the app draws. The launcher only knows where each of them
// is in it.
struct LobbyScene {
  struct Person {
    bool placed = false;  // there is a place for them in the picture
    bool shown = false;   // and they can be seen there
    Vec2 head;            // just over it, 0 to 1 across the picture and down it
    Rect body;            // what they take of the picture, as `head`; empty if that isn't known
    float away = 1.0f;    // metres from the eye
  };
  bool shown = false;
  bool turns = false;    // it is being looked at from another side: names keep up with who they belong to
  std::vector<Person> people;  // as PartyView::players
};

// A name to be put over somebody in a picture.
struct NameTag {
  Vec2 head;        // what it belongs to
  Vec2 size;
  Rect body;        // of theirs, which the others' names keep off
  Vec2 before;      // where it was from its usual place, which is worth keeping
  Vec2 end = head;  // where a line from it leads: the head, or what is to be seen of them if that is hidden
};
// Where they go, one after the other: over their own heads, or, where that would hide somebody else or another name, beside
// it or further up, inside `area`.
std::vector<Rect> PlaceNameTags(std::span<const NameTag> tags, const Rect& area, float gap);
// Moves names a `part` of the way (0 to 1) to where they go. Where two would run into each other on the way, they go there at once.
void GlideNameTags(std::span<Rect> shown, std::span<const Rect> places, float part);

// Lobby in the spirit of a console shooter's pre-game lobby:
//   top right     X: leave the lobby
//   left          Game, Map, Character, Outfits, Event settings, Room settings (in a party), Leaderboard
//   below that    the selected character and map
//   right         who is in the lobby; another controller joins with Start (splitscreen). In an online party they stand
//                 there together (LobbyScene), each with their name over their head
//   bottom right  Start
// Map opens a dropdown and Character a popup of portraits, each with a tab per installed
// game plus Custom. Event settings swap the left list for their own rows. Back closes
// whichever is open, then leaves.
//
// Guests' controllers are claimed (InputFrame::claimedNav): their West button opens the
// characters for them, North or accept their character's outfits, and back gives up the
// seat. Directions do nothing. They never move the host's menu focus.
class EventLobbyScreen {
public:
  EventLobbyScreen(ui::Theme theme, LobbyKind kind);
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  // Keeps the selections where the same game, map and character still exist.
  void SetContent(LobbyContent content);
  const LobbyContent& Content() const { return content_; }

  // Call when the lobby opens: clears guests and closes any open panel.
  void Reset(LobbyKind kind = LobbyKind::SingleEvent);
  LobbyKind Kind() const { return kind_; }
  // The party this lobby is for, each frame before Update. A guest's game and map follow its host's.
  void SetParty(const PartyView& party);
  // Too many for the games' rooms, which were made for a race of theirs: they are only listed, and no picture is needed.
  static constexpr size_t kMostInScene = 6;
  bool ListsPlayers() const { return party_.players.size() > kMostInScene; }
  // The party's picture behind this frame's screen, or one that isn't shown: then the players are listed.
  void SetScene(LobbyScene scene) { scene_ = std::move(scene); }
  // What this player would play next, where the winner chooses it or all of them vote, for the party's turn it is of. The rows
  // for the game and the map then set that, and the host takes over what comes of it: TakePick, once for each, or at the
  // start TakeVotes.
  PartyPick Pick() const;
  u32 Turn() const { return party_.turn; }
  bool Has(const PartyPick& pick) const;  // it can be played here
  void TakePick(const PartyPick& pick);  // without a game or a map, that stays
  // What won the votes, each empty if nobody voted on it and kAnyPick for any. What is set stays without votes, if everybody
  // has it, and so does what isn't voted on. `chance` picks where that is left to it.
  void TakeVotes(const PartyPick& won, u32 chance);
  // By vote: each player's word counts, for a game or a map that all of them have.
  enum class Part { Game, Map };
  bool Votes(Part part) const { return kind_ == LobbyKind::Online && (NextOf(part) == NextEvent::Vote || NextOf(part) == NextEvent::VoteRandom); }
  bool Votes() const { return Votes(Part::Game) || Votes(Part::Map); }
  bool HasMap(const PartyPick& pick) const { return FindMap(pick).has_value(); }
  const LobbyMap* MapOf(const PartyPick& pick) const;  // null if it isn't here
  // The games and the maps that a vote can be for: what everybody has.
  std::vector<std::string> VoteGames() const;
  std::vector<PartyPick> VoteMaps() const;
  // No longer drawn: a name being typed is as it is.
  void StopTyping(ui::Context& ui);
  // What this player said to the party since, to be sent, and whether they can: with the West button or M, from anywhere here.
  std::vector<std::string> TakeSaid() { return std::exchange(said_, {}); }
  void Mute(const std::string& name) { muted_.insert(name); }  // hides what they write
  bool CanChat() const { return HasChat() && party_.room.chat && party_.chatPasses; }
  bool KeyboardOpen() const { return keyboard_.IsOpen() || chatKeyboard_.IsOpen(); }
  bool SaysWithKeyboard() const { return chatKeyboard_.IsOpen(); }
  // This player said that they are ready, for what the host has chosen now.
  bool Ready() const { return ready_; }
  void SetReady(bool ready) { ready_ = ready; }
  // Whether the party's event can be played here: its game and course are installed.
  bool CanPlay() const;
  // What of the choices SSX Online itself can't play yet, for the player; empty if it can.
  std::string NotYet() const;
  // Selects by content id. False if there is none such here.
  bool PickGame(const std::string& id);
  bool PickMap(const std::string& contentId);
  bool PickCharacter(const std::string& contentId);
  // Whom the player chose last, by content id. SetContent selects them if they are there; if not, they are still remembered.
  void SetLastCharacter(std::string contentId) { lastCharacter_ = std::move(contentId); }
  const std::string& LastCharacter() const { return lastCharacter_; }
  // The event played last, which SetContent selects as far as it is there, until the player has picked something else.
  // Only the first one counts: after that the lobby itself knows.
  void SetLastEvent(const OnlineSettings::LastEvent& last);
  // What is selected now, to be kept as that.
  OnlineSettings::LastEvent ThisEvent() const;

  // Single Event's ghost: none, the best run there is, or one picked for this map, game and kind of event.
  void SetGhosts(std::vector<LobbyGhost> ghosts) { ghosts_ = std::move(ghosts); }
  void SetRaceGhost(bool on) { raceGhost_ = on; }
  bool RaceGhost() const { return raceGhost_; }
  void PickGhost(std::string file) { pickedGhost_ = std::move(file); }
  std::string PickedGhost() const;  // its file; empty for the best
  std::string GhostFile() const;    // of the one to race against; empty for none

  LobbyResult Update(ui::Context& ui, render::Canvas& canvas, const OnlineSettings& online);

  int Game() const { return game_; }
  const LobbyGame* CurrentGame() const;  // null without any
  const MapChoice& Map() const { return map_; }
  // Name and detail of the selected map, and the game (or "Custom") it comes from; empty if none.
  std::string MapName() const;
  std::string MapImage() const;  // the file of its picture; may be empty
  std::string MapDetail() const;
  std::string MapSourceName() const;
  std::string MapContentId() const;
  const LobbySeat& Seat(int i) const { return seats_[static_cast<size_t>(i)]; }
  // A seat's character, and the game (or "Custom") it comes from; empty if none.
  std::string CharacterName(int seat) const;
  std::string CharacterContentId(int seat) const;  // empty if SSX Online can't load them
  // What a guest put on their character; nothing if they left them as they are.
  std::optional<std::string> GuestOutfit(int seat, const std::string& characterId) const;
  void SetGuestOutfit(int seat, const std::string& characterId, std::string outfit);
  // A controller is gone: so is the guest on it.
  void DropGuest(ui::InputSource source);
  // Who drives the menus before the lobby opens: their Start doesn't make them a guest of their own.
  void SetHost(ui::InputSource source) { hostSource_ = source; }
  std::string CharacterSourceName(int seat) const;
  int PlayerCount() const;
  // Why this player's next run leaves no ghost or doesn't go on the server's leaderboards, for them; empty if nothing is in the way.
  std::string NotKept() const;
  // Devices the app should claim for guests (InputMapper::SetClaimedSources).
  std::vector<ui::InputSource> GuestSources() const;
  // Whose character is being picked: a guest's controller then moves about the window as the host's does.
  int PickerSeat() const { return pickerSeat_; }
  void SetGuestButtons(render::ButtonImages* buttons) { guestButtons_ = buttons; }  // for what guests can press
  const EventSettings& Settings() const { return settings_; }
  int Opponents() const { return WithoutOpponents(settings_.type) ? 0 : std::min(settings_.opponents, Free()); }
  int Free() const;  // places for computer riders: in a party, those that the players leave
  int MostPlayers() const;  // that this player may set
  // Goes to the same map listed for that kind, if there is one (MapFor).
  void SetEventType(EventType type);
  // What was chosen of the current game's options; nothing for those that are as the game has them.
  std::map<std::string, std::string> Choices() const;
  bool InEventSettings() const { return panel_ == Panel::EventSettings; }
  // How a party hosted here is kept: from the settings when the lobby opens, and changed on its page.
  void SetRoom(const RoomSettings& room) { room_ = room; }
  const RoomSettings& Room() const { return room_; }
  bool InRoomSettings() const { return panel_ == Panel::Room; }
  bool InModifiers() const { return panel_ == Panel::Modifiers; }
  bool Modified() const { return !ModifierSummary().empty(); }  // the game is turned into another one
  bool PickerOpen() const { return MapPickerOpen() || CharacterPickerOpen(); }
  bool MapPickerOpen() const { return panel_ == Panel::MapPicker; }
  bool CharacterPickerOpen() const { return panel_ == Panel::CharacterPicker; }
  // The tab showing in whichever picker is open.
  int PickerTab() const { return pickerTab_; }

  enum class Item { Game, Map, Character, Outfits, EventSettings, RoomSettings, Leaderboard, Count };
  static ui::WidgetId ItemId(Item item);
  Item FirstItem() const { return Chooses(Part::Game) ? Item::Game : Chooses(Part::Map) ? Item::Map : Item::Character; }  // that this player can change
  static ui::WidgetId StartId();
  bool Watchable() const { return kind_ == LobbyKind::Online && party_.canWatch && CurrentGame(); }
  static ui::WidgetId WatchId();  // beside it, while a race is on that this player isn't in
  static ui::WidgetId CloseId();
  static ui::WidgetId SettingsDoneId();  // of the modifiers, too
  static ui::WidgetId ModifiersId();
  static ui::WidgetId EventTypeId();  // the row that opens the drop-down of the kinds of event
  static ui::WidgetId EventEntryId(int index);
  static ui::WidgetId GameEntryId(int index);
  static ui::WidgetId RoomNameId();
  static ui::WidgetId RemoveId();  // the page to remove somebody on, for the host of a party on the server
  static ui::WidgetId RemovePlayerId(int slot);
  static ui::WidgetId StaffId();   // the page for those whom the server lets look after parties, and for whose room it is
  static ui::WidgetId StaffRowId(int row);  // map, kind of event, start or end, remove, hide, close, take or give back, give
  static ui::WidgetId ChatId();
  static ui::WidgetId MuteId();    // the row of the room settings that opens the list of whom to mute
  static ui::WidgetId MutePlayerId(std::string_view name);
  static ui::WidgetId ReportId();  // and the one to report what somebody wrote or painted, for everybody there
  static ui::WidgetId ReportChatId(int number);
  static ui::WidgetId ReportPictureId(int number);
  static ui::WidgetId GhostId();
  static ui::WidgetId GhostEntryId(int index);  // off, the best, and each run
  static ui::WidgetId OptionId(const std::string& key);
  static ui::WidgetId MapTabId(int tab);
  static ui::WidgetId MapEntryId(int index);
  static ui::WidgetId CharacterTabId(int tab);
  static ui::WidgetId CharacterEntryId(int index);
  static ui::WidgetId ScrollBarId();
  // First visible map, or first visible row of characters, in the open picker.
  int PickerScroll() const { return pickerScroll_; }

private:
  enum class Panel { None, EventSettings, Modifiers, Room, Remove, Report, Mute, Staff, Hide, Give, MapPicker, CharacterPicker };
  struct Frame;
  void HandleSeats(const ui::InputFrame& in, bool enabled, ui::WidgetId focus, LobbyResult& result);
  void DrawMenu(Frame& f, LobbyResult& result);
  bool HasChat() const { return kind_ == LobbyKind::Online && chat_ && party_.state == PartyView::State::Open; }  // unless the room has it off
  bool CanMute() const { return CanChat() && party_.players.size() > 1; }
  void DrawMute(Frame& f);
  bool DrawChat(Frame& f);  // whether somebody who only reads it pressed on it
  void Say();
  void DrawEventSettings(Frame& f);
  void DrawEventList(Frame& f);
  struct GameRow {
    std::string label = "Game";
    std::vector<std::string> names, ids;
    int now = 0;
    bool can = false;  // be changed
  };
  GameRow GameChoices() const;
  void DrawGameList(Frame& f);
  std::optional<int> AnyGameOf(const PartyPick& pick) const;
  void DrawModifiers(Frame& f);
  void DrawRoom(Frame& f);
  void DrawRemove(Frame& f, LobbyResult& result);
  bool CanRemove() const;  // there is somebody whom this player could
  void DrawReport(Frame& f, LobbyResult& result);
  bool CanReport() const;
  void DrawStaff(Frame& f, LobbyResult& result);
  void DrawGive(Frame& f, LobbyResult& result);
  void DrawHide(Frame& f, LobbyResult& result);
  bool Orders() const { return party_.roomHosts && party_.powers.rooms; }
  std::vector<PartyView::Seat> Removable() const;
  void DrawGhost(Frame& f, int row, std::string& about);
  void DrawGhostList(Frame& f);
  std::vector<const LobbyGhost*> Ghosts() const;  // of what is chosen now
  void DrawChosen(Frame& f, ui::WidgetId id, int row, std::string_view label, std::string_view value);
  void DrawOption(Frame& f, const LobbyOption& o, int row, std::string& about);
  void EndSettings(Frame& f, ui::WidgetId first, int row, const std::string& about);
  const std::string& Chosen(const LobbyOption& o) const;  // of its choices
  // Modifiers are for rooms whose host picks both the game and the map. Who only follows is shown what the host has.
  bool MayModify() const { return kind_ != LobbyKind::Online || Follows() || (room_.nextGame == NextEvent::Host && room_.nextMap == NextEvent::Host); }
  std::string ModifierSummary() const;                    // empty for none
  void DrawMapPicker(Frame& f);
  void DrawCharacterPicker(Frame& f);
  // The tab bar both pickers share; `count` is the number of entries in the shown tab, for
  // the link down into them. Moving onto a tab switches to it (SyncTabWithFocus, called
  // before the entries are laid out).
  void DrawTabs(Frame& f, float x, float y, float width, ui::WidgetId (*tabId)(int), ui::WidgetId down);
  void SyncTabWithFocus(ui::Context& ui, ui::WidgetId (*tabId)(int));
  void DrawPreviews(Frame& f);
  void DrawLobby(Frame& f, const OnlineSettings& online);
  void DrawParty(Frame& f);
  void DrawNames(Frame& f);
  bool HasScene() const { return kind_ == LobbyKind::Online && scene_.shown && !ListsPlayers(); }
  std::string EventNotYet() const;  // as NotYet, but for this player's character
  bool Lacks(const PartyPlayer& p) const;  // the game or map that the host chose
  std::string NameOfCharacter(const std::string& contentId) const;
  // Of the next game and map: the player's to set, as in Single Event; only to say, by a vote or as the winner; or neither.
  NextEvent NextOf(Part part) const { return part == Part::Game ? party_.room.nextGame : party_.room.nextMap; }
  bool ByWinner(Part part) const { return kind_ == LobbyKind::Online && NextOf(part) == NextEvent::Winner; }
  bool Direct(Part part) const { return kind_ != LobbyKind::Online || ((party_.host || party_.sets) && !Votes(part) && (!ByWinner(part) || party_.picker.empty())); }
  bool Won(Part part) const { return ByWinner(part) && Follows() && party_.won; }
  bool Proposes(Part part) const { return Votes(part) || Won(part); }
  bool Chooses(Part part) const { return Direct(part) || Proposes(part); }
  bool MapIsHere() const;  // the one that is set
  std::string NextSummary(const RoomSettings& room) const;
  std::optional<MapChoice> FindMap(const PartyPick& pick) const;
  int VotesFor(const PartyPick& pick) const;
  bool EverybodyHas(int tab) const;
  std::string VotedFor(const PartyPick& pick) const;
  MapChoice ShownMap() const;  // what the player picked, else what is set
  int ShownGame() const;
  EventType OwnEvent() const;
  bool Guest() const { return kind_ == LobbyKind::Online && !party_.host; }  // says that they are ready, and somebody else starts it
  bool Follows() const { return Guest() && !party_.sets; }  // the host chooses, not this player
  void OpenPanel(Panel panel);
  void ClosePanel();
  const std::vector<LobbyMap>* TabMaps(int tab) const;
  const std::vector<LobbyCharacter>* TabCharacters(int tab) const;
  // The selected map's and a seat's character's picture paths; empty if none.
  std::string CharacterImage(int seat) const;
  std::string TabName(int tab) const;
  int CustomTab() const { return static_cast<int>(content_.games.size()); }
  int TabCount() const { return CustomTab() + 1; }
  int FirstGame() const;  // for who hasn't chosen one

  ui::Theme theme_;
  LobbyKind kind_;
  PartyView party_;
  LobbyScene scene_;
  struct Tag {
    std::string whose;  // the character, as a sign that somebody else is there
    // In this screen's units: where the name is, where it goes from over their head, and that head, evened out.
    Vec2 at, wanted, head;
  };
  std::vector<Tag> tags_;  // as party_.players
  std::string lastCharacter_;
  OnlineSettings::LastEvent last_;
  bool mapChosen_ = false;
  std::vector<LobbyGhost> ghosts_;
  bool raceGhost_ = true;
  std::string pickedGhost_;
  bool ready_ = false;
  bool hasEvent_ = false;  // what the host chose is there
  LobbyContent content_;
  int game_ = 0;
  bool gameChosen_ = false;  // by the player or their host
  MapChoice map_;
  EventSettings settings_;
  int otherOpponents_ = 0;  // of the other kind of lobby
  std::map<std::string, std::map<std::string, std::string>> choices_, otherChoices_;  // by game and option; the other kind of lobby's
  std::vector<const LobbyOption*> Options() const;  // that matter in this kind of event
  std::string EventSummary() const;
  std::array<LobbySeat, kMaxLocalPlayers> seats_{};
  ui::InputSource hostSource_ = ui::kNoInputSource;
  Panel panel_ = Panel::None;
  bool couldWatch_ = false;
  ui::WidgetId startFrom_ = ui::kNoWidget;  // the row Start was last reached from
  Panel closedPanel_ = Panel::None;  // just closed: put focus back on the row that opened it
  int reportFrom_ = 0;  // the latest line as the page to report opened: no newer ones come in between while somebody picks
  bool fromReport_ = false, fromMute_ = false;
  bool chat_ = false;  // the setting
  float chatEnd_ = 0.0f;  // how far down it goes, for the names to stay under it
  std::string draft_;  // what this player is about to say
  std::vector<std::string> said_;
  std::set<std::string> muted_;  // by name, for as long as the program runs
  TextKeyboard chatKeyboard_;
  ui::WidgetId chatEditing_ = ui::kNoWidget;
  bool staff_ = false;      // the open panel belongs to the staff's page
  int staffKind_ = 0;       // how what they pick is held: as the map is for, mirrored, freeride
  std::optional<LobbyResult> order_;  // from the map picker
  bool fromPage_ = false;            // back in the event or room settings from a page of theirs
  RoomSettings room_;
  PartyPick pick_, taken_;
  TextKeyboard keyboard_;
  bool keyboardNew_ = false;
  ui::WidgetId editing_ = ui::kNoWidget;
  bool focusPanel_ = false;          // just opened: put focus inside it
  bool pickingGame_ = false;         // the same of the games
  bool pickingEvent_ = false;        // the kinds of event are listed under their row
  bool pickingGhost_ = false;        // the same of the ghosts
  int ghostRow_ = 0, ghostScroll_ = 0;
  bool focusList_ = false;           // and have only just been
  int pickerTab_ = 0;
  int pickerSeat_ = 0;                         // who the character window is for
  ui::WidgetId focusBefore_ = ui::kNoWidget;  // where the host was when a guest opened it
  render::ButtonImages* guestButtons_ = nullptr;
  int pickerScroll_ = 0;  // first visible map, or first visible row of characters
  // Focus seen last frame in the open picker: the list follows focus only when it moves, so
  // scrolling with the wheel or the scroll bar is not undone.
  ui::WidgetId pickerFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
