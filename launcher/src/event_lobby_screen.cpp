#include "ssx/launcher/event_lobby_screen.h"

#include "screen_common.h"
#include "ssx/platform/filesystem.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <string>
#include <utility>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kTitleY = 110.0f;  // cap centre of the title
constexpr float kListTop = 270.0f;
constexpr float kListWidth = 640.0f;
constexpr float kRowHeight = 64.0f;
constexpr float kRowGap = 8.0f;
constexpr float kPreviewTop = 730.0f;
constexpr float kPreviewWidth = 310.0f;
constexpr float kPreviewGap = 20.0f;
constexpr float kLobbyWidth = 640.0f;
constexpr float kSeatHeight = 104.0f;
constexpr float kSeatGap = 14.0f;
constexpr float kStartWidth = 260.0f, kWatchGap = 24.0f;
constexpr float kStartHeight = 76.0f;
constexpr float kBottomMargin = 64.0f;

// Map dropdown, opening over the list from the Map row down.
constexpr float kPickerPad = 12.0f;
constexpr float kPickerTabHeight = 52.0f;
constexpr float kPickerTabGap = 6.0f;
constexpr float kPickerEntryHeight = 56.0f;
constexpr float kPickerEntryGap = 6.0f;
constexpr int kPickerVisible = 7;  // entries shown at once; the list scrolls past that

// Character popup: a grid of portraits with the name under each, centred over the screen.
constexpr int kCharColumns = 5;
constexpr int kCharRowsVisible = 2;  // rows shown at once; the grid scrolls past that
constexpr float kCharPad = 24.0f;
constexpr float kCharTitleHeight = 46.0f;
constexpr float kCharCardWidth = 196.0f;
constexpr float kCharPortraitHeight = 196.0f;  // most games' portraits are square, and are shown whole
constexpr float kCharNameHeight = 50.0f;
constexpr float kCharGap = 16.0f;

const char* const kEmDash = "\xE2\x80\x94";
const char* const kDot = "  \xC2\xB7  ";

std::string Upper(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

int Wrap(int value, int count) { return count <= 0 ? 0 : ((value % count) + count) % count; }

}  // namespace

LobbyContent BuildLobbyContent(const std::vector<GameEntry>& entries, const std::vector<GameEventLists>& lists) {
  LobbyContent content;
  for (const GameEntry& e : entries) {
    if (e.kind != EntryKind::Game || e.state != InstallState::Installed) continue;
    LobbyGame g;
    g.id = e.id;
    g.name = e.name;
    const auto resolve = [&](std::string& image) {
      image = image.empty() || e.artDir.empty() ? std::string() : platform::JoinPath(e.artDir, image);
    };
    for (const GameEventLists& l : lists) {
      if (l.gameId != e.id) continue;
      g.maps = l.maps;
      g.characters = l.characters;
      g.options = l.options;
      g.boards = l.boards;
      g.listedOnly = l.listedOnly;
      for (LobbyMap& m : g.maps) resolve(m.image);
      for (LobbyCharacter& c : g.characters) resolve(c.image);
    }
    if (g.maps.empty()) {
      g.listedOnly = true;
      g.placeholderMaps = true;
      for (int i = 1; i <= 10; ++i) g.maps.push_back({std::format("Map {}", i), {}});
    }
    if (g.characters.empty()) {
      g.placeholderCharacters = true;
      for (int i = 1; i <= 8; ++i) g.characters.push_back({std::format("Character {}", i), {}});
    }
    content.games.push_back(std::move(g));
  }
  return content;
}

const char* EventTypeName(EventType type) {
  switch (type) {
    case EventType::Race: return "Race";
    case EventType::Slopestyle: return "Slopestyle";
    case EventType::MirrorRace: return "Mirror Race";
    case EventType::MirrorSlopestyle: return "Mirror Slopestyle";
    case EventType::Freeride: return "Freeride";
    case EventType::Knockdown: return "Knockdown";
    case EventType::TimeChallenge: return "Time Challenge";
    case EventType::Count: break;
  }
  return "";
}

struct EventLobbyScreen::Frame : detail::ScreenFrame {
  float rowHeight = kRowHeight, rowGap = kRowGap;
  float RowTop(int i) const { return kListTop + static_cast<float>(i) * (rowHeight + rowGap); }
  // Rect of the i-th row of the left list, in pixels.
  Rect Row(int i) const { return R(kMargin, RowTop(i), kListWidth, rowHeight); }
};

EventLobbyScreen::EventLobbyScreen(ui::Theme theme, LobbyKind kind) : theme_(theme), kind_(kind) {
  if (kind == LobbyKind::Online) std::swap(settings_.opponents, otherOpponents_);
  Reset(kind);
}

ui::WidgetId EventLobbyScreen::ItemId(Item item) { return ui::HashId("lobby_item", static_cast<int>(item)); }
ui::WidgetId EventLobbyScreen::StartId() { return ui::HashId("lobby_start"); }
ui::WidgetId EventLobbyScreen::WatchId() { return ui::HashId("lobby_watch"); }
ui::WidgetId EventLobbyScreen::CloseId() { return ui::HashId("lobby_close"); }
ui::WidgetId EventLobbyScreen::SettingsDoneId() { return ui::HashId("lobby_settings_done"); }
ui::WidgetId EventLobbyScreen::ChatId() { return ui::HashId("lobby_chat"); }
ui::WidgetId EventLobbyScreen::MuteId() { return ui::HashId("lobby_mute"); }
ui::WidgetId EventLobbyScreen::MutePlayerId(std::string_view name) { return ui::HashId("lobby_mute:" + std::string(name)); }
ui::WidgetId EventLobbyScreen::RoomNameId() { return ui::HashId("lobby_room_name"); }
ui::WidgetId EventLobbyScreen::RemoveId() { return ui::HashId("lobby_remove"); }
ui::WidgetId EventLobbyScreen::StaffId() { return ui::HashId("lobby_staff"); }
ui::WidgetId EventLobbyScreen::StaffRowId(int row) { return ui::HashId("lobby_staff_row", row); }
ui::WidgetId EventLobbyScreen::ReportId() { return ui::HashId("lobby_report"); }
ui::WidgetId EventLobbyScreen::ReportChatId(int number) { return ui::HashId("lobby_report_chat", number); }
ui::WidgetId EventLobbyScreen::ReportPictureId(int number) { return ui::HashId("lobby_report_picture", number); }
ui::WidgetId EventLobbyScreen::RemovePlayerId(int slot) { return ui::HashId("lobby_remove_player", slot); }
ui::WidgetId EventLobbyScreen::ModifiersId() { return ui::HashId("lobby_modifiers"); }
ui::WidgetId EventLobbyScreen::EventTypeId() { return ui::HashId("lobby_event_type"); }
ui::WidgetId EventLobbyScreen::GameEntryId(int index) { return ui::HashId("lobby_game_entry", index); }
ui::WidgetId EventLobbyScreen::EventEntryId(int index) { return ui::HashId("lobby_event_entry", index); }
ui::WidgetId EventLobbyScreen::GhostId() { return ui::HashId("lobby_ghost"); }
ui::WidgetId EventLobbyScreen::GhostEntryId(int index) { return ui::HashId("lobby_ghost_entry", index); }
ui::WidgetId EventLobbyScreen::OptionId(const std::string& key) { return ui::HashId("lobby_option_" + key); }
ui::WidgetId EventLobbyScreen::MapTabId(int tab) { return ui::HashId("lobby_map_tab", tab); }
ui::WidgetId EventLobbyScreen::MapEntryId(int index) { return ui::HashId("lobby_map_entry", index); }
ui::WidgetId EventLobbyScreen::CharacterTabId(int tab) { return ui::HashId("lobby_character_tab", tab); }
ui::WidgetId EventLobbyScreen::CharacterEntryId(int index) { return ui::HashId("lobby_character_entry", index); }
ui::WidgetId EventLobbyScreen::ScrollBarId() { return ui::HashId("lobby_picker_scroll"); }

void EventLobbyScreen::Reset(LobbyKind kind) {
  // A party has no computer riders unless the host asks for them; Single Event keeps its own number.
  // Neither has the other's rules, nor those of a party that was somebody else's.
  if (Follows()) choices_.clear();
  if (kind != kind_) std::swap(settings_.opponents, otherOpponents_), std::swap(choices_, otherChoices_);
  kind_ = kind;
  party_ = {};
  pick_ = taken_ = {};
  keyboard_ = chatKeyboard_ = {};
  draft_.clear(), said_.clear();
  ready_ = false;
  const CharacterChoice mine = seats_[0].character;
  seats_ = {};
  seats_[0].character = mine;
  seats_[0].taken = true;  // the host is always in
  panel_ = Panel::None;
  closedPanel_ = Panel::None;
  pickerSeat_ = 0;
  focusBefore_ = ui::kNoWidget;
  focusPanel_ = false;
}

// What an event is, for those that don't say so themselves.
static const char* AboutEvent(EventType type) {
  switch (type) {
    case EventType::MirrorRace: return "A race on the course turned round, left for right. It has a leaderboard of its own.";
    case EventType::MirrorSlopestyle: return "Tricks for points on the course turned round, left for right. It has a leaderboard of its own.";
    case EventType::Freeride: return "Ride for as long as you like, with no clock, no finish and no leaderboard.";
    case EventType::Knockdown: return "Shove the others off their boards on the way down. Whoever has the most hits, less their own falls, wins.";
    case EventType::TimeChallenge: return "Beat your best time, or a ghost's. No computer riders, and everybody starts with a full boost meter.";
    default: return "";
  }
}

int MapFor(const std::vector<LobbyMap>& maps, int index, EventType type) {
  if (index < 0 || index >= static_cast<int>(maps.size())) return index;
  const LobbyMap& map = maps[static_cast<size_t>(index)];
  if (map.onlyFreeride && type != EventType::Freeride) return 0;
  type = MapEvent(type);
  if (map.event == type || map.contentId.empty()) return index;
  const auto other = std::find_if(maps.begin(), maps.end(), [&](const LobbyMap& m) { return m.contentId == map.contentId && m.event == type; });
  return other != maps.end() ? static_cast<int>(other - maps.begin()) : index;
}

bool HasMapForEach(const std::vector<LobbyMap>& maps, int index) {
  if (index < 0 || index >= static_cast<int>(maps.size())) return false;
  const LobbyMap& map = maps[static_cast<size_t>(index)];
  return !map.contentId.empty() && std::any_of(maps.begin(), maps.end(), [&](const LobbyMap& m) { return m.contentId == map.contentId && m.event != map.event; });
}

// Of a map that is listed for a race and for points, picking one also picks the event, but not in place of a
// kind that goes by the race's.
bool MapSetsEvent(const std::vector<LobbyMap>& maps, int index, EventType type) {
  return !OnAnyMap(type) && HasMapForEach(maps, index) && MapEvent(type) != maps[static_cast<size_t>(index)].event;
}
bool ListedFor(const std::vector<LobbyMap>& maps, int index, EventType type) {
  return !OnAnyMap(type) || !HasMapForEach(maps, index) || maps[static_cast<size_t>(index)].event == MapEvent(type);
}

// As the settings file has them.
constexpr const char* kEventIds[] = {"race", "slopestyle", "mirror_race", "mirror_slopestyle", "freeride", "knockdown", "time_challenge"};
static_assert(std::size(kEventIds) == static_cast<size_t>(EventType::Count));

void EventLobbyScreen::SetLastEvent(const OnlineSettings::LastEvent& last) {
  if (!last_.game.empty() || gameChosen_ || mapChosen_) return;
  last_ = last;
  for (size_t i = 0; i < std::size(kEventIds); ++i) {
    if (last.event == kEventIds[i]) settings_ = {static_cast<EventType>(i), std::clamp(last.opponents, 0, kind_ == LobbyKind::SingleEvent ? kMostOpponents : kMaxOpponents)};
  }
}

OnlineSettings::LastEvent EventLobbyScreen::ThisEvent() const {
  const LobbyGame* game = CurrentGame();
  return {game ? game->id : std::string(), MapContentId(), kEventIds[static_cast<size_t>(settings_.type)], settings_.opponents};
}

void EventLobbyScreen::SetEventType(EventType type) {
  settings_.type = type;
  if (const std::vector<LobbyMap>* maps = TabMaps(map_.tab)) map_.index = MapFor(*maps, map_.index, type);
}

bool EventLobbyScreen::PickGame(const std::string& id) {
  for (int i = 0; i < CustomTab(); ++i) {
    if (content_.games[static_cast<size_t>(i)].id != id) continue;
    game_ = i;
    gameChosen_ = true;
    return true;
  }
  return false;
}

std::optional<MapChoice> EventLobbyScreen::FindMap(const PartyPick& pick) const {
  std::optional<MapChoice> found;
  for (int tab = 0; !pick.courseId.empty() && tab < TabCount() && !found; ++tab) {
    const std::vector<LobbyMap>& maps = *TabMaps(tab);
    for (size_t i = 0; i < maps.size(); ++i) {
      if (maps[i].contentId == pick.courseId && (!found || maps[i].event == pick.event)) found = MapChoice{tab, static_cast<int>(i)};
    }
  }
  return found;
}

bool EventLobbyScreen::Has(const PartyPick& pick) const {
  const auto game = std::find_if(content_.games.begin(), content_.games.end(), [&](const LobbyGame& g) { return g.id == pick.gameId; });
  if (pick.gameId.empty() && pick.courseId.empty()) return false;
  return (pick.gameId.empty() || (game != content_.games.end() && !game->listedOnly)) && (pick.courseId.empty() || FindMap(pick).has_value());
}

void EventLobbyScreen::TakePick(const PartyPick& pick) {
  if (pick == taken_ || !Has(pick)) return;
  taken_ = pick;
  if (!pick.gameId.empty()) PickGame(pick.gameId);
  if (pick.courseId.empty()) return;
  map_ = *FindMap(pick);
  mapChosen_ = true;
  if (MapSetsEvent(*TabMaps(map_.tab), map_.index, settings_.type)) settings_.type = pick.event;
  map_.index = MapFor(*TabMaps(map_.tab), map_.index, settings_.type);
}

PartyPick EventLobbyScreen::Pick() const {
  PartyPick pick;
  if (Proposes(Part::Game)) pick.gameId = pick_.gameId;
  if (Proposes(Part::Map)) pick.courseId = pick_.courseId, pick.event = pick_.event;
  return pick;
}

const LobbyMap* EventLobbyScreen::MapOf(const PartyPick& pick) const {
  const std::optional<MapChoice> at = FindMap(pick);
  return at ? &(*TabMaps(at->tab))[static_cast<size_t>(at->index)] : nullptr;
}

bool EventLobbyScreen::EverybodyHas(int tab) const {
  if (tab < 0 || tab >= CustomTab()) return false;
  const std::string& id = content_.games[static_cast<size_t>(tab)].id;
  return std::all_of(party_.players.begin(), party_.players.end(), [&](const PartyPlayer& p) { return p.games.empty() || p.signal == PartyPlayer::Signal::Lost || std::find(p.games.begin(), p.games.end(), id) != p.games.end(); });
}

std::vector<std::string> EventLobbyScreen::VoteGames() const {
  std::vector<std::string> ids;
  for (int i = 0; i < CustomTab(); ++i) {
    if (const LobbyGame& g = content_.games[static_cast<size_t>(i)]; !g.listedOnly && EverybodyHas(i)) ids.push_back(g.id);
  }
  return ids;
}

std::vector<PartyPick> EventLobbyScreen::VoteMaps() const {
  std::vector<PartyPick> picks;
  for (int tab = 0; tab < CustomTab(); ++tab) {
    if (!EverybodyHas(tab)) continue;
    const std::vector<LobbyMap>& maps = *TabMaps(tab);
    for (size_t i = 0; i < maps.size(); ++i) {
      const LobbyMap& m = maps[i];
      if (m.contentId.empty() || (m.onlyFreeride && settings_.type != EventType::Freeride)) continue;
      // Of a map that is there for each kind of event, the one for the event as it is set.
      if (HasMapForEach(maps, static_cast<int>(i)) && m.event != MapEvent(settings_.type)) continue;
      picks.push_back({{}, m.contentId, m.event});
    }
  }
  return picks;
}

void EventLobbyScreen::TakeVotes(const PartyPick& won, u32 chance) {
  const std::vector<std::string> games = VoteGames();
  const std::vector<PartyPick> maps = VoteMaps();
  std::string game = won.gameId.empty() && CurrentGame() ? CurrentGame()->id : won.gameId;
  if (Votes(Part::Game) && !games.empty() && std::find(games.begin(), games.end(), game) == games.end()) game = games[chance % games.size()];
  PartyPick map = won.courseId.empty() ? PartyPick{{}, MapContentId(), OwnEvent()} : won;
  const std::optional<MapChoice> at = FindMap(map);
  if (Votes(Part::Map) && !maps.empty() && (!at || !EverybodyHas(at->tab))) {
    std::vector<PartyPick> of;  // any of one game's
    std::copy_if(maps.begin(), maps.end(), std::back_inserter(of), [&](const PartyPick& p) { return AnyGameOf(won) && FindMap(p)->tab == *AnyGameOf(won); });
    const std::vector<PartyPick>& from = of.empty() ? maps : of;
    map = from[(chance >> 12) % from.size()];
  }
  taken_ = {};
  if (!Votes(Part::Game)) game.clear();
  TakePick(Votes(Part::Map) ? PartyPick{game, map.courseId, map.event} : PartyPick{game});
}

// Which game a vote for any map of one game is for.
std::optional<int> EventLobbyScreen::AnyGameOf(const PartyPick& pick) const {
  for (int i = 0; i < CustomTab(); ++i) {
    if (pick.courseId == AnyMapOf(content_.games[static_cast<size_t>(i)].id)) return i;
  }
  return std::nullopt;
}

// For the list of players: the game and the map they voted for.
std::string EventLobbyScreen::VotedFor(const PartyPick& pick) const {
  std::string said;
  const auto game = std::find_if(content_.games.begin(), content_.games.end(), [&](const LobbyGame& g) { return g.id == pick.gameId; });
  if (game != content_.games.end()) said = game->name;
  else if (pick.gameId == kAnyPick) said = "any game";
  const LobbyMap* map = MapOf(pick);
  const std::optional<int> of = AnyGameOf(pick);
  const std::string on = map ? map->name : of ? "any " + TabName(*of) + " map" : pick.courseId == kAnyPick ? "any map" : "";
  if (!said.empty() && !on.empty()) said += ", ";
  return said + on;
}

int EventLobbyScreen::VotesFor(const PartyPick& pick) const {
  return static_cast<int>(std::count_if(party_.players.begin(), party_.players.end(), [&](const PartyPlayer& p) { return !p.pick.Empty() && p.pick.courseId == pick.courseId && p.pick.event == pick.event; }));
}

// What the map that is set is listed for.
EventType EventLobbyScreen::OwnEvent() const {
  const std::vector<LobbyMap>* maps = TabMaps(map_.tab);
  return maps && map_.index >= 0 && map_.index < static_cast<int>(maps->size()) ? (*maps)[static_cast<size_t>(map_.index)].event : EventType::Race;
}

MapChoice EventLobbyScreen::ShownMap() const {
  const std::optional<MapChoice> mine = Proposes(Part::Map) ? FindMap(pick_) : std::nullopt;
  return mine.value_or(map_);
}

int EventLobbyScreen::ShownGame() const {
  for (int i = 0; Proposes(Part::Game) && !pick_.gameId.empty() && i < CustomTab(); ++i) {
    if (content_.games[static_cast<size_t>(i)].id == pick_.gameId) return i;
  }
  return game_;
}

void EventLobbyScreen::StopTyping(ui::Context& ui) {
  chatKeyboard_ = {};
  if (std::exchange(chatEditing_, ui::kNoWidget) != ui::kNoWidget) ui.SetKeyCapture(false), ui.SetTextInput(false);
  if (std::exchange(editing_, ui::kNoWidget) == ui::kNoWidget) return;
  ui.SetKeyCapture(false);
  ui.SetTextInput(false);
  room_.name = SanitizeRoomName(room_.name);
}

bool EventLobbyScreen::PickMap(const std::string& contentId) {
  for (int tab = 0; !contentId.empty() && tab < TabCount(); ++tab) {
    const std::vector<LobbyMap>& maps = *TabMaps(tab);
    for (size_t i = 0; i < maps.size(); ++i) {
      if (maps[i].contentId != contentId) continue;
      map_ = {tab, MapFor(maps, static_cast<int>(i), settings_.type)};
      mapChosen_ = true;
      return true;
    }
  }
  return false;
}

bool EventLobbyScreen::PickCharacter(const std::string& contentId) {
  for (int tab = 0; !contentId.empty() && tab < TabCount(); ++tab) {
    const std::vector<LobbyCharacter>& names = *TabCharacters(tab);
    for (size_t i = 0; i < names.size(); ++i) {
      if (names[i].contentId != contentId) continue;
      seats_[0].character = {tab, static_cast<int>(i)};
      return true;
    }
  }
  return false;
}

std::string EventLobbyScreen::EventNotYet() const {
  const LobbyGame* game = CurrentGame();
  if (!game || (Follows() && !Votes(Part::Game) && party_.gameId != game->id)) return {};  // the host's may not be installed here
  if (game->listedOnly && !Votes(Part::Game)) return std::format("{} can't be played in SSX Online yet. Choose another game.", game->name);
  if (Votes(Part::Map) || (Follows() ? !party_.courseId.empty() : !MapContentId().empty())) return {};
  return Follows() ? "The host's map can't be played in SSX Online yet." : std::format("{} can't be played in SSX Online yet. Choose another map.", MapName());
}

std::string EventLobbyScreen::NotYet() const {
  if (std::string event = EventNotYet(); !event.empty()) return event;
  return CharacterName(0).empty() || !CharacterContentId(0).empty() ? std::string() : std::format("{} can't ride in SSX Online yet. Choose another character.", CharacterName(0));
}

int EventLobbyScreen::FirstGame() const {
  int playable = -1;
  for (int i = 0; i < CustomTab(); ++i) {
    if (const LobbyGame& g = content_.games[static_cast<size_t>(i)]; g.id == last_.game && !g.listedOnly) return i;
  }
  for (int i = 0; i < CustomTab(); ++i) {
    const LobbyGame& g = content_.games[static_cast<size_t>(i)];
    const bool plays = !g.listedOnly && std::any_of(g.maps.begin(), g.maps.end(), [](const LobbyMap& m) { return !m.contentId.empty(); });
    for (const LobbyCharacter& c : g.characters) {
      if (plays && !lastCharacter_.empty() && c.contentId == lastCharacter_) return i;  // whom they rode as last
    }
    if (plays && playable < 0) playable = i;
  }
  return std::max(0, playable);
}

void EventLobbyScreen::SetParty(const PartyView& party) {
  const bool changed = party.gameId != party_.gameId || party.courseId != party_.courseId || (Guest() && party.eventType != (party.sets ? party_.eventType : settings_.type));
  const bool next = party.turn != party_.turn;
  party_ = party;
  if (next) {  // votes stay for the event after it, what a winner picked doesn't
    taken_ = {};
    if (!Votes(Part::Game)) pick_.gameId.clear();
    if (!Votes(Part::Map)) pick_.courseId.clear(), pick_.event = {};
  }
  if (!Guest()) return;
  if (changed) ready_ = false;  // they were ready for something else
  if (party.sets && party.settling) return;  // what this player changed is on its way to the room
  room_ = party.room;           // which this player goes on with as the next host
  settings_.type = party.eventType;
  if (!party.ridesComputers) settings_.opponents = party.opponents;
  hasEvent_ = false;
  const bool map = PickMap(party.courseId);
  for (int i = 0; i < CustomTab(); ++i) {
    if (content_.games[static_cast<size_t>(i)].id != party.gameId) continue;
    game_ = i;
    gameChosen_ = true;
    hasEvent_ = map && !content_.games[static_cast<size_t>(i)].listedOnly;
    choices_[party.gameId] = party.choices;
    for (const LobbyOption& o : content_.games[static_cast<size_t>(i)].options) {  // or they would be as usual again with another game
      if (!o.everyGame) continue;
      const auto chosen = party.choices.find(o.key);
      for (const LobbyGame& game : content_.games) {
        if (chosen == party.choices.end()) choices_[game.id].erase(o.key);
        else choices_[game.id][o.key] = chosen->second;
      }
    }
  }
  if (!CanPlay()) ready_ = false;
}

std::vector<const LobbyOption*> EventLobbyScreen::Options() const {
  std::vector<const LobbyOption*> options;
  const LobbyGame* game = CurrentGame();
  for (size_t i = 0; game && i < game->options.size(); ++i) {
    if (!game->options[i].notInKnockdown || settings_.type != EventType::Knockdown) options.push_back(&game->options[i]);
  }
  return options;
}

std::map<std::string, std::string> EventLobbyScreen::Choices() const {
  const LobbyGame* game = CurrentGame();
  const auto found = game ? choices_.find(game->id) : choices_.end();
  std::map<std::string, std::string> all = found != choices_.end() ? found->second : std::map<std::string, std::string>{};
  // Said even where nobody changed it: what a run was ridden with has to stay the same when the usual choice becomes another.
  for (const LobbyOption* o : Options()) {
    if (o->everyGame) continue;
    if (!o->modifier) all.try_emplace(o->key, o->standard);
    else if (!MayModify()) all.erase(o->key);
  }
  return all;
}

std::string EventLobbyScreen::EventSummary() const {
  if (kind_ == LobbyKind::SingleEvent) {
    const std::string on = ModifierSummary();
    return (settings_.type == EventType::TimeChallenge ? std::string(EventTypeName(settings_.type))
            : Opponents() == 0 ? std::format("{}{}No AI opponents", EventTypeName(settings_.type), kDot)
                                     : std::format("{}{}{} AI opponent{}", EventTypeName(settings_.type), kDot, Opponents(), Opponents() == 1 ? "" : "s")) +
           (on.empty() ? on : kDot + on);
  }
  // For those who can't look it up in the event settings: what isn't as usual.
  std::string summary = EventTypeName(settings_.type);
  if (Opponents() > 0) summary += std::format("{}{} AI opponent{}", kDot, Opponents(), Opponents() == 1 ? "" : "s");
  const auto chosen = Choices();
  for (const LobbyOption* o : Options()) {
    if (o->modifier) continue;
    const auto mine = chosen.find(o->key);
    for (const LobbyOption::Choice& c : o->choices) {
      if (mine != chosen.end() && mine->second == c.id && c.id != o->standard) summary += std::string(kDot) + (o->everyGame ? o->name + " " + static_cast<char>(std::tolower(static_cast<unsigned char>(c.name[0]))) + c.name.substr(1) : c.name);
    }
  }
  if (const std::string on = ModifierSummary(); !on.empty()) summary += kDot + on;
  return summary;
}

const std::string& EventLobbyScreen::Chosen(const LobbyOption& o) const {
  const LobbyGame* game = CurrentGame();
  const auto of = game ? choices_.find(game->id) : choices_.end();
  if (of == choices_.end()) return o.standard;
  const auto mine = of->second.find(o.key);
  return mine != of->second.end() && std::any_of(o.choices.begin(), o.choices.end(), [&](const LobbyOption::Choice& c) { return c.id == mine->second; }) ? mine->second : o.standard;
}

std::string EventLobbyScreen::ModifierSummary() const {
  int on = 0;
  if (!MayModify()) return {};
  for (const LobbyOption* o : Options()) on += o->modifier && Chosen(*o) != o->standard;
  return on == 0 ? std::string() : std::format("{} modifier{}", on, on == 1 ? "" : "s");
}

bool EventLobbyScreen::CanPlay() const {
  if (Votes()) {  // what it will be isn't known yet
    const LobbyGame* const game = CurrentGame();
    const bool has = game && !game->listedOnly && (!Follows() || game->id == party_.gameId);
    return (Votes(Part::Game) ? !VoteGames().empty() : has) && (Votes(Part::Map) ? !VoteMaps().empty() : MapIsHere());
  }
  return Follows() ? hasEvent_ : CurrentGame() && EventNotYet().empty();
}

bool EventLobbyScreen::MapIsHere() const {
  return Follows() ? FindMap({{}, party_.courseId, EventType::Race}).has_value() : !MapContentId().empty();
}

void EventLobbyScreen::SetContent(LobbyContent content) {
  // Keep the player's picks if they still exist: remember each by its tab's game id (or
  // Custom) and its name, then look them up again.
  const auto tabKey = [&](int tab) -> std::string {
    if (tab == CustomTab()) return "\x01custom";
    return tab >= 0 && tab < CustomTab() ? content_.games[static_cast<size_t>(tab)].id : std::string();
  };
  const LobbyGame* before = CurrentGame();
  const std::string gameId = before ? before->id : std::string();
  const std::string mapTab = tabKey(map_.tab);
  const std::string mapName = MapName();
  std::array<std::string, kMaxLocalPlayers> characterTab;
  std::array<std::string, kMaxLocalPlayers> characterName;
  for (int i = 0; i < kMaxLocalPlayers; ++i) {
    characterTab[static_cast<size_t>(i)] = tabKey(seats_[static_cast<size_t>(i)].character.tab);
    characterName[static_cast<size_t>(i)] = CharacterName(i);
  }

  content_ = std::move(content);
  const auto findTab = [&](const std::string& key) {
    for (int tab = 0; tab < TabCount(); ++tab) {
      if (tabKey(tab) == key) return tab;
    }
    return -1;
  };
  const int same = findTab(gameId);
  game_ = gameChosen_ && same >= 0 && same < CustomTab() ? same : FirstGame();

  map_ = {game_, 0};
  if (const int tab = findTab(mapTab); tab >= 0) {
    const std::vector<LobbyMap>& maps = *TabMaps(tab);
    for (size_t i = 0; i < maps.size(); ++i) {
      if (maps[i].name == mapName) map_ = {tab, static_cast<int>(i)};
    }
  }
  if (!mapChosen_) PickMap(last_.course);

  // A character that is gone falls back to one from the event's game, a different one per seat.
  const int fallbackCount = CurrentGame() ? static_cast<int>(CurrentGame()->characters.size()) : 0;
  for (int i = 0; i < kMaxLocalPlayers; ++i) {
    LobbySeat& seat = seats_[static_cast<size_t>(i)];
    seat.character = {game_, Wrap(i, fallbackCount)};
    if (const int tab = findTab(characterTab[static_cast<size_t>(i)]); tab >= 0) {
      const std::vector<LobbyCharacter>& names = *TabCharacters(tab);
      for (size_t n = 0; n < names.size(); ++n) {
        if (names[n].name == characterName[static_cast<size_t>(i)]) seat.character = {tab, static_cast<int>(n)};
      }
    }
  }
  PickCharacter(lastCharacter_);
  pickerTab_ = std::clamp(pickerTab_, 0, CustomTab());
}

const LobbyGame* EventLobbyScreen::CurrentGame() const {
  if (game_ < 0 || game_ >= static_cast<int>(content_.games.size())) return nullptr;
  return &content_.games[static_cast<size_t>(game_)];
}

const std::vector<LobbyMap>* EventLobbyScreen::TabMaps(int tab) const {
  if (tab == CustomTab()) return &content_.customMaps;
  if (tab < 0 || tab > CustomTab()) return nullptr;
  return &content_.games[static_cast<size_t>(tab)].maps;
}

const std::vector<LobbyCharacter>* EventLobbyScreen::TabCharacters(int tab) const {
  if (tab == CustomTab()) return &content_.customCharacters;
  if (tab < 0 || tab > CustomTab()) return nullptr;
  return &content_.games[static_cast<size_t>(tab)].characters;
}

std::string EventLobbyScreen::TabName(int tab) const {
  if (tab == CustomTab()) return "Custom";
  if (tab < 0 || tab > CustomTab()) return {};
  return content_.games[static_cast<size_t>(tab)].name;
}

std::string EventLobbyScreen::MapName() const {
  const std::vector<LobbyMap>* maps = TabMaps(map_.tab);
  if (!maps || map_.index < 0 || map_.index >= static_cast<int>(maps->size())) return {};
  return (*maps)[static_cast<size_t>(map_.index)].name;
}

std::string EventLobbyScreen::MapDetail() const {
  const std::vector<LobbyMap>* maps = TabMaps(map_.tab);
  if (!maps || map_.index < 0 || map_.index >= static_cast<int>(maps->size())) return {};
  return (*maps)[static_cast<size_t>(map_.index)].detail;
}

std::string EventLobbyScreen::MapContentId() const {
  const std::vector<LobbyMap>* maps = TabMaps(map_.tab);
  if (!maps || map_.index < 0 || map_.index >= static_cast<int>(maps->size())) return {};
  return (*maps)[static_cast<size_t>(map_.index)].contentId;
}

std::string EventLobbyScreen::MapSourceName() const { return MapName().empty() ? std::string() : TabName(map_.tab); }

std::string EventLobbyScreen::CharacterName(int seat) const {
  const CharacterChoice& choice = seats_[static_cast<size_t>(seat)].character;
  const std::vector<LobbyCharacter>* names = TabCharacters(choice.tab);
  if (!names || choice.index < 0 || choice.index >= static_cast<int>(names->size())) return {};
  return (*names)[static_cast<size_t>(choice.index)].name;
}

std::string EventLobbyScreen::CharacterContentId(int seat) const {
  const CharacterChoice& choice = seats_[static_cast<size_t>(seat)].character;
  const std::vector<LobbyCharacter>* names = TabCharacters(choice.tab);
  if (!names || choice.index < 0 || choice.index >= static_cast<int>(names->size())) return {};
  return (*names)[static_cast<size_t>(choice.index)].contentId;
}

std::string EventLobbyScreen::CharacterImage(int seat) const {
  const CharacterChoice& choice = seats_[static_cast<size_t>(seat)].character;
  const std::vector<LobbyCharacter>* names = TabCharacters(choice.tab);
  if (!names || choice.index < 0 || choice.index >= static_cast<int>(names->size())) return {};
  return (*names)[static_cast<size_t>(choice.index)].image;
}

std::string EventLobbyScreen::MapImage() const {
  const std::vector<LobbyMap>* maps = TabMaps(map_.tab);
  if (!maps || map_.index < 0 || map_.index >= static_cast<int>(maps->size())) return {};
  return (*maps)[static_cast<size_t>(map_.index)].image;
}

std::string EventLobbyScreen::CharacterSourceName(int seat) const {
  return CharacterName(seat).empty() ? std::string() : TabName(seats_[static_cast<size_t>(seat)].character.tab);
}

int EventLobbyScreen::PlayerCount() const {
  return static_cast<int>(std::count_if(seats_.begin(), seats_.end(), [](const LobbySeat& s) { return s.taken; }));
}

std::string EventLobbyScreen::NotKept() const {
  const bool online = kind_ == LobbyKind::Online;
  if (settings_.type == EventType::Freeride) return "No ghost or leaderboard in a freeride";
  if (settings_.type == EventType::Knockdown) return "No ghost or leaderboard in a knockdown";
  if (Modified()) return "No ghost or leaderboard with modifiers on";
  if (Opponents() + (online ? static_cast<int>(party_.players.size()) - 1 : 0) > kMostOpponentsKept) return std::format("No ghost or leaderboard with more than {} opponents", kMostOpponentsKept);
  if (online && Opponents() + static_cast<int>(party_.players.size()) > kMostServerPlayers) return std::format("No online leaderboard with more than {} riders", kMostServerPlayers);
  if (!online && PlayerCount() > 1) return "No ghost or online leaderboard in split screen";
  if (CharacterContentId(0).starts_with(kCustomCharacterIds)) return "No online leaderboard with a custom character";
  if (online) {
    for (const PartyPlayer& p : party_.players) {
      if (!p.me && p.characterId.starts_with(kCustomCharacterIds)) return std::format("No online leaderboard: {} has a custom character", p.name);
    }
  }
  return {};
}

std::vector<ui::InputSource> EventLobbyScreen::GuestSources() const {
  std::vector<ui::InputSource> out;
  for (size_t i = 1; i < seats_.size(); ++i) {
    if (seats_[i].taken) out.push_back(seats_[i].source);
  }
  return out;
}

void EventLobbyScreen::OpenPanel(Panel panel) {
  panel_ = panel;
  focusPanel_ = true;
  pickingEvent_ = pickingGame_ = pickingGhost_ = false;
  // Pickers open on the tab of what is selected now.
  if (panel == Panel::MapPicker) pickerTab_ = std::clamp(Votes(Part::Map) ? AnyGameOf(pick_).value_or(ShownMap().tab) : ShownMap().tab, 0, CustomTab());
  if (panel == Panel::CharacterPicker) pickerTab_ = std::clamp(seats_[static_cast<size_t>(pickerSeat_)].character.tab, 0, CustomTab());
  pickerScroll_ = 0;
  pickerFocus_ = ui::kNoWidget;
}

void EventLobbyScreen::ClosePanel() {
  if (staff_ && panel_ != Panel::Staff) return OpenPanel(Panel::Staff);
  staff_ = false;
  if (panel_ == Panel::Staff) {
    fromPage_ = true, fromReport_ = fromMute_ = false;
    return OpenPanel(Panel::Room);
  }
  if (panel_ == Panel::Modifiers || panel_ == Panel::Remove || panel_ == Panel::Report || panel_ == Panel::Mute) {  // back to the page it is part of
    fromPage_ = true, fromReport_ = panel_ == Panel::Report, fromMute_ = panel_ == Panel::Mute;
    OpenPanel(panel_ == Panel::Remove || panel_ == Panel::Report || panel_ == Panel::Mute ? Panel::Room : Panel::EventSettings);
    return;
  }
  closedPanel_ = panel_;
  panel_ = Panel::None;
  pickerSeat_ = 0;
}

// ---------------------------------------------------------------------------
// Splitscreen seats. Start on a controller that isn't the host's takes a free seat, and the
// app then claims that controller: its buttons open the characters and the outfits for the
// guest, and its back button (or unplugging it) gives the seat up.
// ---------------------------------------------------------------------------
std::optional<std::string> EventLobbyScreen::GuestOutfit(int seat, const std::string& characterId) const {
  const LobbySeat& s = seats_[static_cast<size_t>(seat)];
  const auto found = s.outfits.find(characterId);
  return found == s.outfits.end() ? std::nullopt : std::optional(found->second);
}

void EventLobbyScreen::SetGuestOutfit(int seat, const std::string& characterId, std::string outfit) {
  if (LobbySeat& s = seats_[static_cast<size_t>(seat)]; seat > 0 && s.taken) s.outfits[characterId] = std::move(outfit);
}

void EventLobbyScreen::DropGuest(ui::InputSource source) {
  for (size_t i = 1; i < seats_.size(); ++i) {
    if (!seats_[i].taken || seats_[i].source != source) continue;
    seats_[i] = {};
    if (pickerSeat_ == static_cast<int>(i)) ClosePanel();
  }
}

void EventLobbyScreen::HandleSeats(const ui::InputFrame& in, bool enabled, ui::WidgetId focus, LobbyResult& result) {
  if (kind_ == LobbyKind::Online) return;  // one player a machine so far
  auto guestWith = [&](ui::InputSource source) -> LobbySeat* {
    for (size_t i = 1; i < seats_.size(); ++i) {
      if (seats_[i].taken && seats_[i].source == source) return &seats_[i];
    }
    return nullptr;
  };

  // Whoever drives the menus is the host (guests' presses never reach navSource).
  if (in.navSource != ui::kNoInputSource && !guestWith(in.navSource)) hostSource_ = in.navSource;

  for (ui::InputSource source : in.disconnected) {
    DropGuest(source);
  }

  for (const ui::NavPress& press : in.claimedNav) {
    LobbySeat* seat = guestWith(press.source);
    if (!seat) continue;
    switch (press.button) {
      // Only the buttons shown under the seats do anything: a stick is too easily touched (the owner's decision).
      case ui::NavButton::Left:
      case ui::NavButton::Right:
      case ui::NavButton::Up:
      case ui::NavButton::Down: break;
      // Neither of these while the host is in the middle of something, which they would cover.
      case ui::NavButton::PickUp:
        if (!enabled || panel_ != Panel::None || result.action != LobbyAction::None) break;
        focusBefore_ = focus;
        pickerSeat_ = static_cast<int>(seat - seats_.data());
        OpenPanel(Panel::CharacterPicker);
        break;
      case ui::NavButton::Accept:
      case ui::NavButton::Extra: {
        const int number = static_cast<int>(seat - seats_.data());
        if (enabled && panel_ == Panel::None && !CharacterContentId(number).empty()) result = {LobbyAction::Outfits, number};
        break;
      }
      case ui::NavButton::Cancel: *seat = {}; break;
    }
  }

  for (ui::InputSource source : in.startPressed) {
    if (source == ui::kKeyboardSource || source == hostSource_ || guestWith(source)) continue;
    for (size_t i = 1; i < seats_.size(); ++i) {
      if (seats_[i].taken) continue;
      seats_[i].taken = true;
      seats_[i].source = source;
      // From the host's game but not the host's character.
      const CharacterChoice host = seats_[0].character;
      const std::vector<LobbyCharacter>* names = TabCharacters(host.tab);
      seats_[i].character = {host.tab, Wrap(host.index + static_cast<int>(i), names ? static_cast<int>(names->size()) : 0)};
      break;
    }
  }
}

LobbyResult EventLobbyScreen::Update(ui::Context& ui, render::Canvas& canvas, const OnlineSettings& online) {
  Frame f{detail::MakeFrame(ui, canvas)};
  const float s = f.s;
  LobbyResult result;
  const ui::InputFrame& in = ui.Input();
  // A panel opened this frame is drawn from the next one, so the press that opened it
  // can't also activate whatever it puts focus on.
  const Panel panel = panel_;
  const bool page = panel == Panel::Give || panel == Panel::EventSettings || panel == Panel::Modifiers || panel == Panel::Room || panel == Panel::Remove || panel == Panel::Report || panel == Panel::Mute || panel == Panel::Staff || panel == Panel::Hide;
  chat_ = online.chat;
  if (kind_ == LobbyKind::Online && (!page || panel == Panel::Room || panel == Panel::Mute || panel == Panel::Report)) f.rowHeight = panel == Panel::Room ? 48.0f : 56.0f, f.rowGap = panel == Panel::Room ? 5.0f : 6.0f;  // one row more, and three in the room's settings
  // Accept from a controller, which no key came with, gets letters to choose from; keys and the mouse type into the box.
  const bool reachable = ui.InteractionEnabled();
  if ((!CanChat() || party_.onlyReads) && (chatEditing_ != ui::kNoWidget || chatKeyboard_.IsOpen())) StopTyping(ui), chatKeyboard_ = {};
  const bool noRoomName = panel != Panel::Room || Guest();
  if (noRoomName) {
    if (editing_ != ui::kNoWidget) StopTyping(ui);
    keyboard_ = {};
  }
  const bool nothingTyped = reachable && editing_ == ui::kNoWidget && chatEditing_ == ui::kNoWidget && !KeyboardOpen();
  if (const bool wants = in.navPickUp && panel != Panel::MapPicker && panel != Panel::CharacterPicker && !pickingEvent_ && !pickingGame_; nothingTyped && CanChat() && (wants || ui.AcceptedByNav(ChatId())) && party_.onlyReads) {
    result.action = LobbyAction::SignInToChat;
  } else if (nothingTyped && CanChat() && (wants || ui.AcceptedByNav(ChatId()))) {
    if (ui.RawInput().keyPressed == platform::Key::Unknown) {
      focusBefore_ = ui.FocusedId();
      chatKeyboard_.Open(draft_, true);
      keyboardNew_ = true;
    } else if (wants) {  // Enter on the box opens it by itself
      chatEditing_ = ChatId();
      ui.SetKeyCapture(true), ui.SetTextInput(true);
    }
    ui.AddCue(ui::Cue::Accept);
  }
  if (noRoomName) {
  } else if (reachable && editing_ == ui::kNoWidget && !KeyboardOpen() && ui.AcceptedByNav(RoomNameId()) && ui.RawInput().keyPressed == platform::Key::Unknown) {
    keyboard_.Open(room_.name);
    ui.AddCue(ui::Cue::Accept);
    keyboardNew_ = true;  // from the next frame, so that this press doesn't type
  }
  const bool typing = KeyboardOpen();
  if (typing) ui.SetInteractionEnabled(false);

  HandleSeats(in, ui.InteractionEnabled(), ui.FocusedId(), result);
  if (HasScene()) {
    // The rows' side is washed out, for them to be read over any picture.
    const Color wash = theme_.panel;
    const float from = std::round(760 * s), to = std::round(1000 * s);  // whole pixels, for them to meet without a line
    canvas.FillRectGradientH(Rect(0, 0, from, f.H * s), wash.WithAlpha(0.90f), wash.WithAlpha(0.72f));
    canvas.FillRectGradientH(Rect(from, 0, to - from, f.H * s), wash.WithAlpha(0.72f), wash.WithAlpha(0.0f));
  } else {
    detail::DrawBackground(f, theme_, true);
  }

  // --- Title ---
  const std::string& room = Follows() || room_.name.empty() ? party_.room.name : room_.name;
  const std::string title = kind_ == LobbyKind::SingleEvent ? "SINGLE EVENT" : !room.empty() ? room : party_.server ? "ONLINE PLAY" : "DIRECT CONNECT";
  float titlePx = 80 * s;
  if (const float w = canvas.MeasureText(theme_.fontBold, titlePx, title), most = (f.W * 0.62f - kMargin) * s; w > most) titlePx *= most / w;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, kTitleY * s)),
                          theme_.textPrimary, title);
  canvas.FillRect(f.R(kMargin, 160, 160, 6), theme_.accent, theme_.Round(3 * s));
  // Say which of the lists in view are stand-ins: those of the games the selected map and
  // the host's character come from.
  const int characterTab = seats_[0].character.tab;
  const bool stubMaps = map_.tab < CustomTab() && content_.games[static_cast<size_t>(map_.tab)].placeholderMaps;
  const bool stubCharacters = characterTab < CustomTab() && content_.games[static_cast<size_t>(characterTab)].placeholderCharacters;
  const std::string notYet = NotYet();
  if (Guest() && !notYet.empty()) ready_ = false;  // they changed their character since
  const char* note = stubMaps && stubCharacters ? "Preview: maps and characters are placeholders until each game can supply its own."
                     : stubMaps                 ? "Preview: maps are placeholders until this game can supply its own."
                     : stubCharacters           ? "Preview: characters are placeholders until this game can supply its own."
                     : !notYet.empty()          ? notYet.c_str()
                                                : nullptr;
  if (note) detail::DrawNote(f, theme_, kMargin, 200, note);
  else if (kind_ == LobbyKind::Online && (party_.host || party_.roomHosts) && !party_.code.empty()) detail::DrawNote(f, theme_, kMargin, HasScene() ? 184 : 200, "Friends join with the code " + party_.code + ", under Online Play.");
  else if (kind_ == LobbyKind::Online && party_.host && !party_.address.empty()) {
    const std::string here = "Others on your network join at " + party_.address + ".", away = "Over the internet they need your public address and that port open.";
    if (HasScene()) {  // no further than the rows
      detail::DrawNote(f, theme_, kMargin, 184, here);
      detail::DrawNote(f, theme_, kMargin, 212, away);
    } else {
      detail::DrawNote(f, theme_, kMargin, 200, here + " " + away);
    }
  }

  // Everything behind a picker is inert while it is open.
  const bool enabled = ui.InteractionEnabled();
  const bool picker = panel == Panel::MapPicker || panel == Panel::CharacterPicker;
  if (panel != Panel::EventSettings || Follows()) pickingEvent_ = pickingGhost_ = false;
  if (panel != Panel::None || !GameChoices().can) pickingGame_ = false;
  const bool listing = pickingEvent_ || pickingGame_ || pickingGhost_;  // one opened this frame is drawn from the next one, too
  if (picker || listing) ui.SetInteractionEnabled(false);
  if (panel == Panel::EventSettings) DrawEventSettings(f);
  else if (panel == Panel::Modifiers) DrawModifiers(f);
  else if (panel == Panel::Room) DrawRoom(f);
  else if (panel == Panel::Remove) DrawRemove(f, result);
  else if (panel == Panel::Report) DrawReport(f, result);
  else if (panel == Panel::Mute) DrawMute(f);
  else if (panel == Panel::Staff) DrawStaff(f, result);
  else if (panel == Panel::Hide) DrawHide(f, result);
  else if (panel == Panel::Give) DrawGive(f, result);
  else DrawMenu(f, result);
  if (!page) DrawPreviews(f);  // their pages need the room
  if (kind_ == LobbyKind::Online) DrawParty(f);
  else DrawLobby(f, online);
  chatEnd_ = 0.0f;
  if (HasChat() && DrawChat(f)) result.action = LobbyAction::SignInToChat;
  const Rect start = f.R(f.W - kMargin - kStartWidth, f.H - kBottomMargin - kStartHeight, kStartWidth, kStartHeight);
  if (Guest()) {
    if (ui::Button(ui, canvas, theme_, StartId(), start, ready_ ? "Not ready" : "Ready", !ready_)) ready_ = !ready_ && CanPlay() && notYet.empty();
  } else if (ui::Button(ui, canvas, theme_, StartId(), start, "Start", true) && CurrentGame()) {
    result.action = LobbyAction::Start;
  }
  // Who has only just come in, or was about to get ready, is on it at once; nobody is taken away from another row.
  if (const bool can = Watchable(); std::exchange(couldWatch_, can) != can && can && panel == Panel::None && ui.InteractionEnabled()) {
    const ui::WidgetId on = ui.FocusedId();
    if (on == ui::kNoWidget || on == StartId() || on == ItemId(Item::Game) || on == ItemId(Item::Character)) ui.SetFocus(WatchId());
  }
  if (Watchable()) {
    const Rect watch = f.R(f.W - kMargin - kStartWidth - kWatchGap - kStartWidth, f.H - kBottomMargin - kStartHeight, kStartWidth, kStartHeight);
    if (ui::Button(ui, canvas, theme_, WatchId(), watch, "Watch", true)) result.action = LobbyAction::Watch;
    ui.LinkNav(StartId(), ui::NavDirection::Left, WatchId());
    ui.LinkNav(WatchId(), ui::NavDirection::Right, StartId());
    ui.LinkNav(WatchId(), ui::NavDirection::Left, page ? SettingsDoneId() : startFrom_);
    ui.LinkNav(WatchId(), ui::NavDirection::Up, page ? SettingsDoneId() : ItemId(Item::Leaderboard));
  }
  const Rect close = f.R(f.W - detail::kIconMargin - detail::kIconSize, detail::kIconMargin, detail::kIconSize, detail::kIconSize);
  if (HasScene()) canvas.FillRect(close, theme_.panel.WithAlpha(0.80f), theme_.Round(12 * s));
  // For the mouse and fingers: a controller has its Back button.
  const bool backClicked = detail::CloseButton(f, theme_, CloseId(), close, ui::InteractFlags::NoFocus);
  ui.SetInteractionEnabled(enabled);
  if (panel == Panel::MapPicker) DrawMapPicker(f);
  if (listing && pickingEvent_) DrawEventList(f);
  else if (listing && pickingGhost_) DrawGhostList(f);
  else if (listing) DrawGameList(f);
  if (order_) result = *std::exchange(order_, std::nullopt);
  if (panel == Panel::CharacterPicker) DrawCharacterPicker(f);

  // Back closes an open panel first, then leaves the lobby.
  if ((backClicked || (in.navCancel && !typing && !listing)) && panel == panel_) {
    if (panel_ != Panel::None) ClosePanel();
    else result.action = LobbyAction::Back;
  }
  if (typing) {
    ui.SetInteractionEnabled(reachable);
    if (keyboardNew_) {
      keyboardNew_ = false;
    } else if (chatKeyboard_.IsOpen()) {
      if (reachable && !chatKeyboard_.Update(ui, canvas, theme_, party_.canSay ? "Say to everybody here" : "Wait a moment before you say more", draft_, kChatMaxChars)) {
        ui.SetFocus(std::exchange(focusBefore_, ui::kNoWidget));
        if (chatKeyboard_.Sent()) Say();
      }
    } else if (reachable && !keyboard_.Update(ui, canvas, theme_, "Room name", room_.name, kRoomNameMaxChars)) {
      room_.name = SanitizeRoomName(room_.name);
      ui.SetFocus(RoomNameId());
    }
  }
  return result;
}

// What there is on the row of the game: in a vote no vote, any of them, and what everybody has. Map and characters stay when the
// game changes: they mix across games.
EventLobbyScreen::GameRow EventLobbyScreen::GameChoices() const {
  GameRow row;
  if (Votes(Part::Game)) {
    const std::vector<std::string> ids = VoteGames();
    row = {.label = "Vote: game", .names = {"No vote", "Random"}, .ids = {"", kAnyPick}, .can = !ids.empty()};
    for (const std::string& id : ids) {
      row.names.push_back(std::find_if(content_.games.begin(), content_.games.end(), [&](const LobbyGame& g) { return g.id == id; })->name);
      row.ids.push_back(id);
    }
    const auto at = std::find(row.ids.begin(), row.ids.end(), pick_.gameId);
    row.now = at != row.ids.end() ? static_cast<int>(at - row.ids.begin()) : 0;
    return row;
  }
  for (const LobbyGame& g : content_.games) row.names.push_back(g.name), row.ids.push_back(g.id);
  if (row.names.empty()) row.names.push_back("No games installed");
  row.now = ShownGame();
  row.can = CurrentGame() && Chooses(Part::Game);
  return row;
}

void EventLobbyScreen::DrawGameList(Frame& f) {
  const GameRow row = GameChoices();
  if (std::exchange(focusList_, false)) f.ui.SetFocus(GameEntryId(row.now));
  const detail::DropDownPick picked = detail::DropDownList(f, theme_, Rect(kMargin, f.RowTop(0), kListWidth, f.rowHeight), row.names, row.now, &GameEntryId);
  if (picked.entry >= 0) {
    const std::string& id = row.ids[static_cast<size_t>(picked.entry)];
    if (Votes(Part::Game)) {
      pick_.gameId = id;
    } else if (Proposes(Part::Game)) {
      if (picked.entry != row.now) {
        pick_.gameId = id;
        if (Won(Part::Map) && pick_.courseId.empty()) pick_.courseId = MapContentId(), pick_.event = OwnEvent();
      }
    } else if (picked.entry != game_) {
      game_ = picked.entry;
      gameChosen_ = true;
    }
  }
  if (!picked.close) return;
  pickingGame_ = false;
  f.ui.SetFocus(ItemId(Item::Game));
}

void EventLobbyScreen::DrawMenu(Frame& f, LobbyResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  if (closedPanel_ != Panel::None) {
    // Back on the row that opened the panel, or where the host was before a guest did.
    if (focusBefore_ != ui::kNoWidget) ui.SetFocus(std::exchange(focusBefore_, ui::kNoWidget));
    else ui.SetFocus(ItemId(closedPanel_ == Panel::MapPicker         ? Item::Map
                       : closedPanel_ == Panel::CharacterPicker ? Item::Character
                       : closedPanel_ == Panel::Room            ? Item::RoomSettings
                                                                : Item::EventSettings));
    closedPanel_ = Panel::None;
  }
  ui.SetDefaultFocus(ItemId(FirstItem()));

  const GameRow game = GameChoices();
  if (!game.can) {
    int only = 0;
    ui::OptionRow(ui, c, theme_, ItemId(Item::Game), f.Row(0), game.label, only, {game.names[static_cast<size_t>(game.now)]}, false);
  } else if (ui::DropDownRow(ui, c, theme_, ItemId(Item::Game), f.Row(0), game.label, game.names[static_cast<size_t>(game.now)], pickingGame_)) {
    pickingGame_ = focusList_ = true;
  }

  const MapChoice shown = ShownMap();
  const std::vector<LobbyMap>* const maps = TabMaps(shown.tab);
  const std::string map = maps && shown.index >= 0 && shown.index < static_cast<int>(maps->size()) ? (*maps)[static_cast<size_t>(shown.index)].name : std::string();
  std::string mapHint = map.empty() ? std::string(kEmDash) : map + kDot + TabName(shown.tab);
  if (Votes(Part::Map) && !HasMap(pick_)) mapHint = AnyGameOf(pick_) ? "Random " + TabName(*AnyGameOf(pick_)) : pick_.courseId == kAnyPick ? "Random" : "No vote";
  else if (Follows() && !(Votes(Part::Game) ? MapIsHere() : hasEvent_) && !(Proposes(Part::Map) && !pick_.Empty())) mapHint = !EventNotYet().empty() ? "One that can't be played yet" : "Not on this machine";
  if (int only = 0; !Chooses(Part::Map)) {
    ui::OptionRow(ui, c, theme_, ItemId(Item::Map), f.Row(1), "Map", only, {mapHint}, false);
  } else if (ui::ButtonRow(ui, c, theme_, ItemId(Item::Map), f.Row(1), Votes(Part::Map) ? "Vote: map" : "Map", mapHint)) {
    OpenPanel(Panel::MapPicker);
  }

  const std::string character = CharacterName(0);
  const std::string characterHint = character.empty() ? std::string(kEmDash) : character + kDot + CharacterSourceName(0);
  if (ui::ButtonRow(ui, c, theme_, ItemId(Item::Character), f.Row(2), "Character", characterHint)) OpenPanel(Panel::CharacterPicker);

  // What there is to wear is the game's; the app opens the outfit screen for it.
  if (ui::ButtonRow(ui, c, theme_, ItemId(Item::Outfits), f.Row(3), "Outfits")) result.action = LobbyAction::Outfits;

  const std::string summary = EventSummary();
  // Who doesn't host can look at them there.
  if (ui::ButtonRow(ui, c, theme_, ItemId(Item::EventSettings), f.Row(4), "Event settings", summary)) {
    OpenPanel(Panel::EventSettings);
  }
  int row = 5;
  if (kind_ == LobbyKind::Online) {
    const RoomSettings& room = Follows() ? party_.room : room_;
    const std::string about = std::format("Up to {}{}{}{}", room.most, kDot, NextSummary(room), !room.open ? std::string(kDot) + "Closed" : !Follows() && room.listed ? std::string(kDot) + "Public" : std::string());
    if (ui::ButtonRow(ui, c, theme_, ItemId(Item::RoomSettings), f.Row(row++), "Room settings", about)) OpenPanel(Panel::Room);
    ui.LinkNav(ItemId(Item::RoomSettings), ui::NavDirection::Right, StartId());
    if (ui.FocusedId() == ItemId(Item::RoomSettings)) startFrom_ = ItemId(Item::RoomSettings);
  }
  if (ui::ButtonRow(ui, c, theme_, ItemId(Item::Leaderboard), f.Row(row), "Leaderboard")) result.action = LobbyAction::Leaderboard;

  // Start sits far to the right: Right leads there from the rows that don't use it themselves, and
  // Down from the last. Left goes back to the row the player came from.
  for (const Item item : {Item::Map, Item::Character, Item::Outfits, Item::EventSettings, Item::Leaderboard}) {
    ui.LinkNav(ItemId(item), ui::NavDirection::Right, StartId());
    if (ui.FocusedId() == ItemId(item)) startFrom_ = ItemId(item);
  }
  if (startFrom_ == ui::kNoWidget) startFrom_ = ItemId(Item::Leaderboard);
  ui.LinkNav(ItemId(Item::Leaderboard), ui::NavDirection::Down, StartId());
  ui.LinkNav(StartId(), ui::NavDirection::Up, ItemId(Item::Leaderboard));
  ui.LinkNav(StartId(), ui::NavDirection::Left, startFrom_);
}

void EventLobbyScreen::DrawEventSettings(Frame& f) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const ui::WidgetId first = EventTypeId();
  if (focusPanel_) {
    ui.SetFocus(fromPage_ ? ModifiersId() : first);
    focusPanel_ = fromPage_ = false;
  }
  ui.SetDefaultFocus(first);

  const float px = 24 * f.s;
  c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)),
                     theme_.textDim, Follows() ? "EVENT SETTINGS" + std::string(kDot) + (!party_.keeper.empty() ? party_.keeper + " sets them." : party_.roomHosts ? "The room sets them." : "Only the host can change them.") : "EVENT SETTINGS");

  int row = 0;
  if (Follows()) {  // who doesn't host sees what the host chose
    DrawChosen(f, first, row++, "Event", EventTypeName(settings_.type));
  } else if (ui::DropDownRow(ui, c, theme_, first, f.Row(row++), "Event", EventTypeName(settings_.type), pickingEvent_)) {
    pickingEvent_ = focusList_ = true;
  }
  if (kind_ == LobbyKind::SingleEvent) {
    if (!WithoutOpponents(settings_.type)) {
      static constexpr std::array kCounts{0, 1, 2, 3, 4, 5, 6, 8, 12, 16, 24, 32, 48, 64, 96, kMostOpponents};
      static const std::vector<std::string> kNames = [] {
        std::vector<std::string> v;
        for (const int count : kCounts) v.push_back(std::to_string(count));
        return v;
      }();
      int at = static_cast<int>(std::upper_bound(kCounts.begin(), kCounts.end(), settings_.opponents) - kCounts.begin()) - 1;
      if (ui::OptionRow(ui, c, theme_, ui::HashId("lobby_opponents"), f.Row(row++), "AI opponents", at, kNames)) settings_.opponents = kCounts[static_cast<size_t>(at)];
    }
  } else {  // only between players
    const ui::WidgetId opponents = ui::HashId("lobby_opponents");
    if (settings_.type == EventType::Freeride) {
    } else if (Guest() && !party_.ridesComputers) DrawChosen(f, opponents, row++, "AI opponents", std::to_string(Opponents()));
    else ui::SliderRow(ui, c, theme_, opponents, f.Row(row++), "AI opponents", settings_.opponents, 0, kMaxOpponents, 1, "");
  }
  std::string about = ui.FocusedId() == first ? AboutEvent(settings_.type) : "";
  if (kind_ == LobbyKind::SingleEvent && ui.FocusedId() == ui::HashId("lobby_opponents")) about = "Computer riders. With more than 6, the run isn't kept: no ghost, replay or best run.";
  if (kind_ == LobbyKind::Online && ui.FocusedId() == ui::HashId("lobby_opponents")) about = std::format("Computer riders. They only take the places that players leave: {} of {} now.", Free(), party_.most);
  bool modifiers = false;
  for (const LobbyOption* o : Options()) {
    if (o->modifier) modifiers = true;
    else DrawOption(f, *o, row++, about);
  }
  if (kind_ == LobbyKind::SingleEvent && OnLeaderboards(settings_.type)) DrawGhost(f, row++, about);
  if (modifiers && !MayModify()) {
    DrawChosen(f, ModifiersId(), row++, "Modifiers", party_.sets ? "Only if you pick" : "Only if the host picks");
    if (ui.FocusedId() == ModifiersId()) about = party_.sets ? "For rooms where Next game and Next map are on You pick (Room settings)." : "For rooms where Next game and Next map are on Host picks (Room settings).";
  } else if (modifiers) {
    const std::string on = ModifierSummary();
    if (ui::ButtonRow(ui, c, theme_, ModifiersId(), f.Row(row++), "Modifiers", on.empty() ? "None" : on)) OpenPanel(Panel::Modifiers);
    if (ui.FocusedId() == ModifiersId()) about = "Change the game for everybody: endless boost, giants, floaty jumps and more.";
  }
  EndSettings(f, first, row, about);
}

// On the button of the room settings: who picks what is next.
std::string EventLobbyScreen::NextSummary(const RoomSettings& room) const {
  const auto said = [&](NextEvent next, const char* host, const char* you, const char* nobody, const char* winner, const char* vote, const char* random) -> std::string {
    return next == NextEvent::Winner ? winner : next == NextEvent::Vote ? vote : next == NextEvent::VoteRandom ? random : !party_.roomHosts ? host : Follows() ? nobody : you;
  };
  if (room.nextGame == room.nextMap) return said(room.nextMap, "Host picks", "You pick", "Picked for you", "Winner picks", "Vote", "Vote random");
  const auto by = [&](NextEvent next) { return said(next, "host", "you", "room", "winner", "vote", "vote"); };
  const std::string game = by(room.nextGame), map = by(room.nextMap);
  return game == map ? "Vote" : std::format("Game: {}, map: {}", game, map);
}

// The kinds of event under their row, over the ones below it.
void EventLobbyScreen::DrawEventList(Frame& f) {
  const std::span<const EventType> events = kListedEvents;
  std::vector<std::string> names;
  for (const EventType e : events) names.push_back(EventTypeName(e));
  const int now = static_cast<int>(std::find(events.begin(), events.end(), settings_.type) - events.begin());
  if (std::exchange(focusList_, false)) f.ui.SetFocus(EventEntryId(now < static_cast<int>(events.size()) ? now : 0));
  const detail::DropDownPick pick = detail::DropDownList(f, theme_, Rect(kMargin, f.RowTop(0), kListWidth, f.rowHeight), names, now, &EventEntryId);
  if (pick.entry >= 0) SetEventType(events[static_cast<size_t>(pick.entry)]);
  if (!pick.close) return;
  pickingEvent_ = false;
  f.ui.SetFocus(EventTypeId());
}

// How the host keeps the party. The others see what the host has.
void EventLobbyScreen::DrawRoom(Frame& f) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const ui::WidgetId most = ui::HashId("lobby_room_most"), open = ui::HashId("lobby_room_open"), finish = ui::HashId("lobby_room_finish"),
                     nextGame = ui::HashId("lobby_room_next_game"), nextMap = ui::HashId("lobby_room_next_map"), listed = ui::HashId("lobby_room_listed"), chat = ui::HashId("lobby_room_chat"), first = RoomNameId();
  if (focusPanel_) {
    ui.SetFocus(!fromPage_ ? first : fromMute_ && CanMute() ? MuteId() : fromReport_ && CanReport() ? ReportId() : !fromReport_ && party_.powers.Any() ? StaffId() : !fromReport_ && CanRemove() ? RemoveId() : first);
    focusPanel_ = fromPage_ = false;
  }
  ui.SetDefaultFocus(first);
  const float px = 24 * f.s;
  c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim, Follows() ? "ROOM SETTINGS" + std::string(kDot) + (!party_.keeper.empty() ? party_.keeper + " sets them." : party_.roomHosts ? "The room sets them, not a player." : "Only the host can change them.") : "ROOM SETTINGS");
  RoomSettings room = Follows() ? party_.room : room_;
  std::vector<std::string> times;
  int time = 0;
  for (const int seconds : kFinishTimes) {
    if (seconds <= room.toFinish) time = static_cast<int>(times.size());
    times.push_back(seconds < 60 ? std::format("{} seconds", seconds) : seconds == 60 ? "1 minute" : std::format("{} minutes", seconds / 60));
  }
  int row = 0;
  const std::array<const char*, 4> kPicks = {party_.sets ? "You pick" : "Host picks", "Winner picks", "Vote", "Vote random"};
  if (Follows()) {
    DrawChosen(f, RoomNameId(), row++, "Room name", room.name.empty() ? kEmDash : room.name);
    DrawChosen(f, most, row++, "Most players", std::to_string(room.most));
    DrawChosen(f, open, row++, "Let new players in", room.open ? "On" : "Off");
    DrawChosen(f, chat, row++, "Chat", room.chat ? "On" : "Off");
    for (const auto& [id, name, next] : {std::tuple(nextGame, "Next game", room.nextGame), std::tuple(nextMap, "Next map", room.nextMap)}) {
      DrawChosen(f, id, row++, name, party_.roomHosts && next == NextEvent::Host ? "Picked by who runs the room" : kPicks[std::min<size_t>(static_cast<size_t>(next), kPicks.size() - 1)]);
    }
    DrawChosen(f, finish, row++, "Time to finish", times[static_cast<size_t>(time)]);
  } else {
    if (party_.sets) {  // its name is what the server lists it by
      DrawChosen(f, RoomNameId(), row++, "Room name", room.name.empty() ? kEmDash : room.name);
    } else {
      const Rect line = f.Row(row++);
      const float box = std::round(line.w * 0.62f);
      ui::InfoRow(ui, c, theme_, line, "Room name", "");
      const bool was = editing_ != ui::kNoWidget;
      ui::TextField(ui, c, theme_, RoomNameId(), Rect(line.x + line.w - box, line.y, box, line.h), room.name, party_.room.name.empty() ? "None" : party_.room.name.c_str(), kRoomNameMaxChars, editing_);
      if (was && editing_ == ui::kNoWidget) room.name = SanitizeRoomName(room.name);
    }
    ui::SliderRow(ui, c, theme_, most, f.Row(row++), "Most players", room.most, kFewestRoomPlayers, std::max(MostPlayers(), party_.server ? party_.room.most : 0), 1, "");
    ui::ToggleRow(ui, c, theme_, open, f.Row(row++), "Let new players in", room.open);
    ui::ToggleRow(ui, c, theme_, listed, f.Row(row++), "Public", room.listed);
    ui::ToggleRow(ui, c, theme_, chat, f.Row(row++), "Chat", room.chat);
    for (const auto& [id, name, next] : {std::tuple(nextGame, "Next game", &room.nextGame), std::tuple(nextMap, "Next map", &room.nextMap)}) {
      int who = static_cast<int>(*next);
      if (ui::OptionRow(ui, c, theme_, id, f.Row(row++), name, who, {kPicks.begin(), kPicks.end()})) *next = static_cast<NextEvent>(who);
    }
    if (ui::OptionRow(ui, c, theme_, finish, f.Row(row++), "Time to finish", time, times)) room.toFinish = kFinishTimes[static_cast<size_t>(time)];
    if (CanRemove() && ui::ButtonRow(ui, c, theme_, RemoveId(), f.Row(row++), "Remove a player")) OpenPanel(Panel::Remove);
    room_ = room;
  }
  if (CanReport() && ui::ButtonRow(ui, c, theme_, ReportId(), f.Row(row++), "Report a player")) OpenPanel(Panel::Report);
  if (CanMute() && ui::ButtonRow(ui, c, theme_, MuteId(), f.Row(row++), "Mute a player")) OpenPanel(Panel::Mute);
  if (party_.powers.Any() && ui::ButtonRow(ui, c, theme_, StaffId(), f.Row(row++), "Look after this party")) staff_ = true, OpenPanel(Panel::Staff);
  const ui::WidgetId on = ui.FocusedId();
  const auto aboutNext = [&](NextEvent next, const char* what) -> std::string {
    const char* const host = party_.sets ? "You do" : "The host does";
    if (next == NextEvent::Winner) return std::format("Whoever won the last race picks the next {}. {} for the first one, and after a freeride.", what, host);
    if (next == NextEvent::Vote) return std::format("Everybody votes on the next {}. At the start the one with the most votes wins, or one is drawn from all the votes.", what);
    if (next == NextEvent::VoteRandom) return std::format("Everybody votes on the next {}. At the start one is drawn from all the votes, so more votes only make it likelier.", what);
    return party_.roomHosts && !party_.sets ? std::format("The {} stays the same, unless whoever runs the room picks another.", what) : std::format("{} the next {} in the lobby. Until then it stays the same.", party_.sets ? "You pick" : "The host picks", what);
  };
  EndSettings(f, first, row, on == MuteId() ? "What they write here is no longer shown to you. They aren't told." : on == ReportId() ? "Tell whoever runs the server what somebody here wrote or painted." : on == StaffId() ? "What the server lets you do here, for everybody." : on == RemoveId() ? "Put somebody out of the party for good." : on == RoomNameId() ? (party_.sets ? "What it was called when it was made." : "What the others see over the lobby.")
                             : on == chat ? (!party_.chatPasses ? "Chat is off on this server for now, whatever the room has." : room.chat ? "Everybody here can write to each other in the lobby." : "Nobody can write in this lobby, or see what was written.")
                             : on == nextGame ? aboutNext(room.nextGame, "game") : on == nextMap ? aboutNext(room.nextMap, "map")
                             : on == most ? !party_.server && room.most > 16 ? "Your internet connection sends to everybody, so this many need a fast upload." : "Whoever is in already stays. With more than 6 riders, runs don't go on the leaderboard." : on == listed && party_.server ? "On puts the party in Online Play's list. Off, only those can join who have its code." : on == listed ? "On puts the room in the list where others find it. Off, only those can join whom you tell how." : on == open ? "Off closes the room to anybody who isn't in it yet." : on == finish ? "How long the others have once the first one has finished." : "");
}

int EventLobbyScreen::Free() const {
  return kind_ == LobbyKind::Online ? std::max(party_.most - static_cast<int>(party_.players.size()), 0) : kMostOpponents;
}

int EventLobbyScreen::MostPlayers() const {
  return !party_.server ? kMostRoomPlayers : party_.large ? kMostAdminPlayers : kMostServerPlayers;
}

bool EventLobbyScreen::CanRemove() const {
  return kind_ == LobbyKind::Online && party_.host && std::any_of(party_.players.begin(), party_.players.end(), [](const PartyPlayer& p) { return p.slot > 0; });
}

// Whom the host can put out, or else those with the power, who know the others from the server alone.
std::vector<PartyView::Seat> EventLobbyScreen::Removable() const {
  if (!CanRemove()) return kind_ == LobbyKind::Online && party_.powers.remove ? party_.seats : std::vector<PartyView::Seat>{};
  std::vector<PartyView::Seat> out;
  for (const PartyPlayer& p : party_.players) {
    if (p.slot > 0) out.push_back({p.slot, p.name});
  }
  return out;
}

// For those whom the server gave powers, and for whose room it is.
void EventLobbyScreen::DrawStaff(Frame& f, LobbyResult& result) {
  if (kind_ != LobbyKind::Online || !party_.powers.Any()) return ClosePanel();
  const float px = 24 * f.s;
  f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim, "LOOK AFTER THIS PARTY");
  const ui::WidgetId before = f.ui.FocusedId();
  ui::WidgetId first = ui::kNoWidget;
  std::string about;
  int row = 0;
  const auto id = [&](int which, const char* says) {
    const ui::WidgetId i = StaffRowId(which);
    if (first == ui::kNoWidget) first = i;
    if (before == i) about = says;
    f.ui.LinkNav(i, ui::NavDirection::Right, StartId());
    return i;
  };
  if (party_.roomHosts && party_.powers.control) {
    if (!party_.sets) {
      const ui::WidgetId take = id(6, "You set the event and the room, until you leave or give it back.");
      if (ui::ButtonRow(f.ui, f.canvas, theme_, take, f.Row(row++), "Take control")) result.action = LobbyAction::Order, result.order = "take";
    } else if (!party_.mine) {
      const ui::WidgetId back = id(6, "It goes back to whose room it is, or runs by itself again.");
      if (ui::ButtonRow(f.ui, f.canvas, theme_, back, f.Row(row++), "Give it back")) result.action = LobbyAction::Order, result.order = "release";
    }
    const ui::WidgetId give = id(7, party_.seats.empty() ? "Nobody else here is signed in." : "Somebody else sets the event and the room, until they leave.");
    if (ui::ButtonRow(f.ui, f.canvas, theme_, give, f.Row(row++), "Give control to") && !party_.seats.empty()) OpenPanel(Panel::Give);
  }
  if (Orders() && !party_.sets) {  // who has control does that in the lobby itself
    const ui::WidgetId pick = id(0, "Which map is next, whatever they vote. During a race, it comes after it.");
    if (ui::ButtonRow(f.ui, f.canvas, theme_, pick, f.Row(row++), "Pick the next map")) OpenPanel(Panel::MapPicker);
    const ui::WidgetId kind = id(1, "How the map that you pick then is ridden.");
    ui::OptionRow(f.ui, f.canvas, theme_, kind, f.Row(row++), "Hold it", staffKind_, {"As the map is for", "Mirrored", "As a freeride"});
  }
  if (Orders()) {
    const ui::WidgetId go = id(2, party_.raceOn ? "Ends the event for everybody." : "Starts at once, for everybody who can play it.");
    if (ui::ButtonRow(f.ui, f.canvas, theme_, go, f.Row(row++), party_.raceOn ? "End the event" : "Start now")) result.action = LobbyAction::Order, result.order = party_.raceOn ? "end" : "start";
  }
  if (party_.powers.remove) {
    const ui::WidgetId out = id(3, party_.seats.empty() ? "Nobody else here is signed in." : "Put somebody out of the party for good.");
    if (ui::ButtonRow(f.ui, f.canvas, theme_, out, f.Row(row++), "Remove a player") && !party_.seats.empty()) OpenPanel(Panel::Remove);
  }
  if (party_.powers.hide) {
    const ui::WidgetId hide = id(4, party_.seats.empty() ? "Nobody else here is signed in." : "Everybody sees that player's default outfit and board instead of what they painted.");
    if (ui::ButtonRow(f.ui, f.canvas, theme_, hide, f.Row(row++), "Hide what somebody painted") && !party_.seats.empty()) OpenPanel(Panel::Hide);
  }
  if (party_.powers.close) {
    const ui::WidgetId close = id(5, "Ends it for everybody.");
    if (ui::ButtonRow(f.ui, f.canvas, theme_, close, f.Row(row++), "Close the party")) result.action = LobbyAction::CloseParty;
  }
  if (panel_ == Panel::Staff && std::exchange(focusPanel_, false)) f.ui.SetFocus(first);  // the page that a row opened takes it otherwise
  f.ui.SetDefaultFocus(first);
  EndSettings(f, first, row, about);
}

void EventLobbyScreen::DrawGive(Frame& f, LobbyResult& result) {
  if (!party_.powers.control || party_.seats.empty()) return ClosePanel();
  const float px = 24 * f.s;
  f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim, "GIVE CONTROL TO");
  int row = 0;
  for (const PartyView::Seat& p : party_.seats) {
    if (ui::ButtonRow(f.ui, f.canvas, theme_, RemovePlayerId(p.slot), f.Row(row++), p.name.c_str(), p.name == party_.keeper ? "Has it" : "")) {
      result.action = LobbyAction::Order, result.order = "give", result.slot = p.slot;
      ClosePanel();
    }
    f.ui.LinkNav(RemovePlayerId(p.slot), ui::NavDirection::Right, StartId());
  }
  const ui::WidgetId first = RemovePlayerId(party_.seats[0].slot);
  if (panel_ == Panel::Give && std::exchange(focusPanel_, false)) f.ui.SetFocus(first);
  f.ui.SetDefaultFocus(first);
  EndSettings(f, first, row, "They pick the event and set the room, until they leave.");
}

void EventLobbyScreen::DrawHide(Frame& f, LobbyResult& result) {
  if (!party_.powers.hide || party_.seats.empty()) return ClosePanel();
  const float px = 24 * f.s;
  f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim, "HIDE WHAT SOMEBODY PAINTED");
  int row = 0;
  for (const PartyView::Seat& p : party_.seats) {
    if (ui::ButtonRow(f.ui, f.canvas, theme_, RemovePlayerId(p.slot), f.Row(row++), p.name.c_str(), "")) result.action = LobbyAction::HidePicture, result.slot = p.slot;
    f.ui.LinkNav(RemovePlayerId(p.slot), ui::NavDirection::Right, StartId());
  }
  const ui::WidgetId first = RemovePlayerId(party_.seats[0].slot);
  if (std::exchange(focusPanel_, false)) f.ui.SetFocus(first);
  f.ui.SetDefaultFocus(first);
  EndSettings(f, first, row, "Only what is from no game: painted outfits and boards.");
}

// Everybody the host can put out, a page of the room settings. The app asks whether they are sure.
void EventLobbyScreen::DrawRemove(Frame& f, LobbyResult& result) {
  const std::vector<PartyView::Seat> who = Removable();
  if (who.empty()) return ClosePanel();  // the last of them left
  const float px = 24 * f.s;
  f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim, "REMOVE A PLAYER");
  ui::WidgetId first = ui::kNoWidget;
  int row = 0;
  for (const PartyView::Seat& p : who) {
    const ui::WidgetId id = RemovePlayerId(p.slot);
    if (first == ui::kNoWidget) first = id;
    if (ui::ButtonRow(f.ui, f.canvas, theme_, id, f.Row(row++), p.name.c_str(), "")) result.action = LobbyAction::RemovePlayer, result.slot = p.slot;
    f.ui.LinkNav(id, ui::NavDirection::Right, StartId());
  }
  if (std::exchange(focusPanel_, false)) f.ui.SetFocus(first);
  f.ui.SetDefaultFocus(first);
  EndSettings(f, first, row, "They leave the party and can't come back to it.");
}

bool EventLobbyScreen::CanReport() const {
  return kind_ == LobbyKind::Online && (!party_.painted.empty() || !party_.reportable.empty());
}

// Whose words this player doesn't want to see: whoever said something last comes first, as there may be more than fit.
void EventLobbyScreen::DrawMute(Frame& f) {
  if (!CanMute()) return ClosePanel();
  const float px = 24 * f.s;
  f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim, "MUTE A PLAYER");
  constexpr size_t kMost = 10;
  std::vector<std::string> names;
  const auto add = [&](const std::string& name) {
    const bool here = std::any_of(party_.players.begin(), party_.players.end(), [&](const PartyPlayer& p) { return !p.me && p.name == name; });
    if (here && names.size() < kMost && std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
  };
  for (auto l = party_.chat.rbegin(); l != party_.chat.rend(); ++l) add(l->name);
  for (const PartyPlayer& p : party_.players) add(p.name);
  // In the order of the party, so that no row moves while somebody writes, unless they don't all fit.
  if (party_.players.size() <= kMost + 1) {
    names.clear();
    for (const PartyPlayer& p : party_.players) add(p.name);
  }
  if (names.empty()) return ClosePanel();
  int row = 0;
  for (const std::string& name : names) {
    const bool muted = muted_.contains(name);
    if (ui::ButtonRow(f.ui, f.canvas, theme_, MutePlayerId(name), f.Row(row++), name.c_str(), muted ? "Muted" : "")) {
      if (muted) muted_.erase(name);
      else muted_.insert(name);
    }
    f.ui.LinkNav(MutePlayerId(name), ui::NavDirection::Right, StartId());
  }
  const ui::WidgetId first = MutePlayerId(names[0]);
  if (std::exchange(focusPanel_, false)) f.ui.SetFocus(first);
  f.ui.SetDefaultFocus(first);
  EndSettings(f, first, row, "You don't see what they write, until you close SSX Universe.");
}

void EventLobbyScreen::Say() {
  if (!party_.canSay || draft_.find_first_not_of(' ') == std::string::npos) return;
  said_.push_back(std::exchange(draft_, {}));
}

// What is said, top right, where neither the list of players nor the names over their heads begin yet: the latest, over the box to
// write in.
bool EventLobbyScreen::DrawChat(Frame& f) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  constexpr float kTop = 92.0f, kBox = 46.0f, kLine = 29.0f, kPad = 12.0f;
  const size_t most = HasScene() ? 6 : 3;
  const float width = std::min(kLobbyWidth, f.W * 0.38f - kMargin), x = f.W - kMargin - width;
  const float px = 24 * s, room = (width - 2 * kPad) * s;
  struct Line {
    std::string name, text;  // the name only on the first one of what somebody says
    bool me = false;
  };
  std::vector<Line> lines;
  for (const PartyView::Line& said : CanChat() ? party_.chat : std::vector<PartyView::Line>{}) {
    if (!said.me && muted_.contains(said.name)) continue;
    lines.push_back({detail::FitText(c, theme_.fontBold, px, said.name, room * 0.45f) + ":", {}, said.me});
    float left = room - c.MeasureText(theme_.fontBold, px, lines.back().name + " ");
    const auto next = [&] { lines.push_back({{}, {}, said.me}), left = room; };
    for (size_t at = 0; at < said.text.size();) {
      const size_t end = std::min(said.text.find(' ', at), said.text.size());
      const std::string word = said.text.substr(at, end - at);
      at = end + 1;
      std::string& text = lines.back().text;
      if (c.MeasureText(theme_.fontSemiBold, px, text + (text.empty() ? "" : " ") + word) <= left) {
        text += (text.empty() ? "" : " ") + word;
        continue;
      }
      if (!text.empty() || !lines.back().name.empty()) next();
      for (size_t i = 0; i < word.size();) {  // one that is too long for any line goes on in the next
        size_t to = i + 1;
        while (to < word.size() && (static_cast<unsigned char>(word[to]) & 0xC0) == 0x80) ++to;
        const std::string letter = word.substr(i, to - i);
        if (!lines.back().text.empty() && c.MeasureText(theme_.fontSemiBold, px, lines.back().text + letter) > left) next();
        lines.back().text += letter;
        i = to;
      }
    }
  }
  if (lines.size() > most) lines.erase(lines.begin(), lines.end() - static_cast<std::ptrdiff_t>(most));
  const float high = lines.empty() ? 0.0f : static_cast<float>(lines.size()) * kLine + 10.0f;
  chatEnd_ = kTop + high + kBox + 8.0f;
  if (HasScene()) c.FillRect(f.R(x, kTop, width, high + kBox), theme_.panel.WithAlpha(0.80f), theme_.Round(12 * s));
  else if (!lines.empty()) c.FillRect(f.R(x, kTop, width, high + kBox), theme_.Ink(0.05f), theme_.Round(12 * s));
  for (size_t i = 0; i < lines.size(); ++i) {
    const float y = f.CapBaseline(theme_.fontSemiBold, px, (kTop + 5.0f + (static_cast<float>(i) + 0.5f) * kLine) * s);
    float at = (x + kPad) * s;
    if (!lines[i].name.empty()) c.DrawTextBaseline(theme_.fontBold, px, Vec2(at, y), lines[i].me ? theme_.accent : theme_.textPrimary, lines[i].name), at += c.MeasureText(theme_.fontBold, px, lines[i].name + " ");
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(at, y), theme_.textPrimary, lines[i].text);
  }
  const bool was = chatEditing_ != ui::kNoWidget;
  const Rect box = f.R(x, kTop + high, width, kBox);
  f.ui.LinkNav(ChatId(), ui::NavDirection::Down, StartId());
  f.ui.LinkNav(ChatId(), ui::NavDirection::Left, panel_ == Panel::None ? ItemId(Item::Character) : SettingsDoneId());
  if (!CanChat()) {  // the host's choice, or the server's: said, so that nobody looks for it
    if (!HasScene()) c.FillRect(box, theme_.Ink(0.05f), theme_.Round(8 * s));
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2((x + kPad) * s, f.CapBaseline(theme_.fontSemiBold, px, box.y + box.h * 0.5f)), theme_.textDim, party_.chatPasses ? "Chat is off in this room" : "Chat is off on this server");
    return false;
  }
  if (party_.onlyReads) {
    const ui::Interaction ia = f.ui.Interact(ChatId(), box);
    const float hot = f.ui.Animate(ChatId() ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(box, theme_.RowFill(theme_.Ink(0.05f + 0.09f * hot), hot), theme_.Round(8 * s));
    if (ia.focused && f.ui.UsingNav()) c.StrokeRect(box, theme_.accent, 2 * s, theme_.Round(8 * s));
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2((x + kPad) * s, f.CapBaseline(theme_.fontSemiBold, px, box.y + box.h * 0.5f)), theme_.OnRow(theme_.textDim, hot), "Sign in to chat");
    return ia.clicked;
  }
  ui::TextField(f.ui, c, theme_, ChatId(), box, draft_, "Say something", kChatMaxChars, chatEditing_);
  if (was && chatEditing_ == ui::kNoWidget) {
    // Enter sends, and they can go on; without anything to send it ends that, like Esc and a press elsewhere.
    if (f.ui.RawInput().keyPressed == platform::Key::Enter && draft_.find_first_not_of(' ') != std::string::npos) Say(), chatEditing_ = ChatId();
    if (chatEditing_ != ui::kNoWidget || editing_ != ui::kNoWidget) f.ui.SetKeyCapture(true), f.ui.SetTextInput(true);
  }
  if (was && !party_.canSay) {
    const char* const wait = "Wait a moment";
    const float small = 20 * s, w = c.MeasureText(theme_.fontSemiBold, small, wait);
    c.DrawTextBaseline(theme_.fontSemiBold, small, Vec2(box.x + box.w - w - 4 * s, box.y + box.h + 22 * s), theme_.textDim, wait);
  }
  return false;
}

// What others wrote here and what was seen of what they painted: as many of the latest as there is room for.
void EventLobbyScreen::DrawReport(Frame& f, LobbyResult& result) {
  if (!CanReport()) return ClosePanel();
  const float px = 24 * f.s;
  f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim, "REPORT A PLAYER");
  if (focusPanel_) reportFrom_ = party_.reportable.empty() ? 0 : party_.reportable.back().number;
  ui::WidgetId first = ui::kNoWidget;
  int row = 0;
  constexpr int kMost = 10;
  const int pictures = std::min(static_cast<int>(party_.painted.size()), 3);
  for (auto l = party_.reportable.rbegin(); l != party_.reportable.rend() && row < kMost - pictures; ++l) {
    if (l->number > reportFrom_) continue;
    const ui::WidgetId id = ReportChatId(l->number);
    if (first == ui::kNoWidget) first = id;
    if (ui::ButtonRow(f.ui, f.canvas, theme_, id, f.Row(row++), l->name.c_str(), l->text)) result.action = LobbyAction::ReportChat, result.slot = l->number;
    f.ui.LinkNav(id, ui::NavDirection::Right, StartId());
  }
  for (const PartyView::Painted& p : party_.painted) {
    if (row == kMost) break;
    const ui::WidgetId id = ReportPictureId(p.number);
    if (first == ui::kNoWidget) first = id;
    if (ui::ButtonRow(f.ui, f.canvas, theme_, id, f.Row(row++), p.name.c_str(), "Painted: " + NameOfCharacter(p.characterId))) result.action = LobbyAction::ReportPicture, result.slot = p.number;
    f.ui.LinkNav(id, ui::NavDirection::Right, StartId());
  }
  if (first == ui::kNoWidget) return ClosePanel();  // those that were listed are too long ago by now
  if (std::exchange(focusPanel_, false)) f.ui.SetFocus(first);
  f.ui.SetDefaultFocus(first);
  EndSettings(f, first, row, "What did somebody write, or paint on their outfit or board, that has no place here?");
}

std::vector<const LobbyGhost*> EventLobbyScreen::Ghosts() const {
  std::vector<const LobbyGhost*> found;
  const LobbyGame* game = CurrentGame();
  if (!game || kind_ != LobbyKind::SingleEvent || !OnLeaderboards(settings_.type)) return found;
  const std::string course = MapContentId();
  for (const LobbyGhost& g : ghosts_) {
    if (g.courseId == course && g.gameId == game->id && BoardOf(g.type) == BoardOf(settings_.type)) found.push_back(&g);
  }
  return found;
}

std::string EventLobbyScreen::PickedGhost() const {
  const auto all = Ghosts();
  return std::any_of(all.begin(), all.end(), [&](const LobbyGhost* g) { return g->file == pickedGhost_; }) ? pickedGhost_ : std::string();
}

std::string EventLobbyScreen::GhostFile() const {
  const auto all = Ghosts();
  if (!raceGhost_ || all.empty()) return {};
  const std::string picked = PickedGhost();
  return !picked.empty() ? picked : all[0]->shared ? std::string() : all[0]->file;
}

void EventLobbyScreen::DrawGhost(Frame& f, int row, std::string& about) {
  const auto all = Ghosts();
  const std::string picked = PickedGhost();
  const auto at = std::find_if(all.begin(), all.end(), [&](const LobbyGhost* g) { return g->file == picked; });
  const int index = !raceGhost_ ? 0 : at == all.end() ? 1 : 2 + static_cast<int>(at - all.begin());
  ghostRow_ = row;
  if (ui::DropDownRow(f.ui, f.canvas, theme_, GhostId(), f.Row(row), "Ghost", index == 0 ? "Off" : index == 1 ? "My best" : (*at)->name, pickingGhost_)) {
    pickingGhost_ = focusList_ = true;
  }
  if (f.ui.FocusedId() != GhostId()) return;
  about = index == 0      ? "Race without a ghost of an earlier run."
          : index > 1     ? std::string("Race against this run") + (all[static_cast<size_t>(index) - 2]->shared ? "." : " of yours.") + " It stays the ghost, whatever you do in the event."
          : !all.empty() && !all[0]->shared ? "Race against your best run here: " + all[0]->name + "."
                          : "You have no ghost here yet. A run that makes your ten best is the ghost of the next race.";
}

// What there is to race against.
void EventLobbyScreen::DrawGhostList(Frame& f) {
  const std::vector<const LobbyGhost*> all = Ghosts();
  std::vector<std::string> names{"Off", "My best"};
  int now = raceGhost_ ? 1 : 0;
  const std::string picked = PickedGhost();
  for (const LobbyGhost* g : all) {
    if (raceGhost_ && g->file == picked) now = static_cast<int>(names.size());
    names.push_back(g->name);
  }
  if (std::exchange(focusList_, false)) f.ui.SetFocus(GhostEntryId(now)), ghostScroll_ = std::max(now - 5, 0);
  const detail::DropDownPick pick = detail::LongDropDownList(f, theme_, Rect(kMargin, f.RowTop(ghostRow_), kListWidth, f.rowHeight), kListTop, names, now, &GhostEntryId, ghostScroll_);
  if (pick.entry >= 0) {
    raceGhost_ = pick.entry > 0;
    pickedGhost_ = pick.entry > 1 ? all[static_cast<size_t>(pick.entry) - 2]->file : std::string();
  }
  if (!pick.close) return;
  pickingGhost_ = false;
  f.ui.SetFocus(GhostId());
}

// The game's modifiers, a page of the event settings.
void EventLobbyScreen::DrawModifiers(Frame& f) {
  const float px = 24 * f.s;
  f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(kMargin * f.s, f.CapBaseline(theme_.fontSemiBold, px, (kListTop - 24) * f.s)), theme_.textDim,
                            "MODIFIERS" + std::string(kDot) + "For everybody. These runs don't go on the leaderboard.");
  ui::WidgetId first = SettingsDoneId();
  std::string about;
  int row = 0;
  for (const LobbyOption* o : Options()) {
    if (!o->modifier) continue;
    if (row == 0) first = OptionId(o->key);
    if (row == 0 && focusPanel_) f.ui.SetFocus(first);
    DrawOption(f, *o, row++, about);
  }
  focusPanel_ = false;
  f.ui.SetDefaultFocus(first);
  EndSettings(f, first, row, about);
}

// What the host has chosen, for who can only look: it takes the focus, so that a controller gets to it, and does nothing else.
void EventLobbyScreen::DrawChosen(Frame& f, ui::WidgetId id, int row, std::string_view label, std::string_view value) {
  ui::ButtonRow(f.ui, f.canvas, theme_, id, f.Row(row), label, value);
}

// A row for something the game lets players choose. `about` gets what the choice does while the row has focus.
void EventLobbyScreen::DrawOption(Frame& f, const LobbyOption& o, int row, std::string& about) {
  const std::string& now = Chosen(o);
  std::vector<std::string> names;
  int index = 0;
  for (const LobbyOption::Choice& choice : o.choices) {
    if (choice.id == now) index = static_cast<int>(names.size());
    names.push_back(choice.name);
  }
  if (Follows()) {
    DrawChosen(f, OptionId(o.key), row, o.name, names.empty() ? kEmDash : names[static_cast<size_t>(index)]);
    if (f.ui.FocusedId() == OptionId(o.key) && !names.empty()) about = o.choices[static_cast<size_t>(index)].about;
    return;
  }
  const bool matters = !o.forOpponents || Opponents() > 0;
  const bool changed = ui::OptionRow(f.ui, f.canvas, theme_, OptionId(o.key), f.Row(row), o.name, index, names, matters);
  if (static_cast<size_t>(index) >= o.choices.size()) return;
  if (f.ui.FocusedId() == OptionId(o.key)) about = o.choices[static_cast<size_t>(index)].about;
  if (!changed) return;
  const std::string& id = o.choices[static_cast<size_t>(index)].id;
  const auto choose = [&](const std::string& gameId) {
    if (id == o.standard) choices_[gameId].erase(o.key);
    else choices_[gameId][o.key] = id;
  };
  if (!o.everyGame) return choose(CurrentGame()->id);
  for (const LobbyGame& game : content_.games) choose(game.id);
}

// The end of a page of settings: Done, what is said about the row with focus, and the ways to and from the rest.
void EventLobbyScreen::EndSettings(Frame& f, ui::WidgetId first, int row, const std::string& about) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  if (ui::ButtonRow(ui, c, theme_, SettingsDoneId(), f.Row(row++), "Done")) ClosePanel();
  if (!about.empty()) {
    float size = 26 * f.s;
    const Rect under = f.Row(row);
    if (kind_ == LobbyKind::Online && ListsPlayers()) {  // the list can begin right beside the rows: on as many lines as it takes
      float y = under.y + 34 * f.s;
      std::string line;
      const auto end = [&] { c.DrawTextBaseline(theme_.fontRegular, size, Vec2(under.x, y), theme_.textDim, line), y += 34 * f.s, line.clear(); };
      for (size_t at = 0; at < about.size();) {
        const size_t next = std::min(about.find(' ', at), about.size());
        const std::string word = about.substr(at, next - at);
        if (!line.empty() && c.MeasureText(theme_.fontRegular, size, line + " " + word) > under.w) end();
        line += (line.empty() ? "" : " ") + word;
        at = next + 1;
      }
      end();
    } else {
      const float room = under.w * 1.6f;  // up to the list of who is there
      if (const float w = c.MeasureText(theme_.fontRegular, size, about); w > room) size *= room / w;
      c.DrawTextBaseline(theme_.fontRegular, size, Vec2(under.x, under.y + 34 * f.s), theme_.textDim, about);
    }
  }

  ui.LinkNav(SettingsDoneId(), ui::NavDirection::Down, StartId());
  ui.LinkNav(StartId(), ui::NavDirection::Up, SettingsDoneId());
  ui.LinkNav(StartId(), ui::NavDirection::Left, SettingsDoneId());
  for (const ui::WidgetId id : {ModifiersId(), RemoveId(), ReportId(), StaffId(), SettingsDoneId()}) ui.LinkNav(id, ui::NavDirection::Right, StartId());
}

// The map dropdown: a tab per installed game plus Custom along the top, that tab's maps
// below. Moving onto a tab switches to it; Accept on a map picks it and closes.
void EventLobbyScreen::DrawMapPicker(Frame& f) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  SyncTabWithFocus(ui, &MapTabId);
  const std::vector<LobbyMap>& maps = *TabMaps(pickerTab_);
  // Of them, those that this kind of event can be held on. In a vote after no vote, any of them, and any of this game's.
  constexpr int kNoVote = -1, kAny = -2, kAnyHere = -3;
  const bool votes = !staff_ && Votes(Part::Map) && !maps.empty();
  std::vector<int> listed;
  if (votes) listed = {kNoVote, kAny, kAnyHere};
  for (int i = 0; i < static_cast<int>(maps.size()); ++i) {
    if (maps[static_cast<size_t>(i)].onlyFreeride && !(staff_ ? staffKind_ == 2 : settings_.type == EventType::Freeride)) continue;
    if (staff_ || ListedFor(maps, i, settings_.type)) listed.push_back(i);
  }
  const int count = static_cast<int>(listed.size());
  const int mine = !votes ? 0 : pick_.courseId.empty() ? kNoVote : pick_.courseId == kAnyPick ? kAny : AnyGameOf(pick_) == pickerTab_ ? kAnyHere : 0;  // of those three

  if (focusPanel_) {
    // On the selected map if it is in this tab, else the first map, else the tab itself.
    const MapChoice shown = ShownMap();
    const auto at = std::find(listed.begin(), listed.end(), mine < 0 ? mine : shown.index);
    if ((mine < 0 || shown.tab == pickerTab_) && at != listed.end()) ui.SetFocus(MapEntryId(static_cast<int>(at - listed.begin())));
    else ui.SetFocus(count > 0 ? MapEntryId(0) : MapTabId(pickerTab_));
    focusPanel_ = false;
  }
  ui.SetDefaultFocus(MapTabId(pickerTab_));

  // Panel, opening from the Map row down over the rest of the list.
  const float x = kMargin;
  const float y = f.RowTop(1);
  const float listTop = y + kPickerPad + kPickerTabHeight + kPickerPad;
  const float listH = kPickerVisible * (kPickerEntryHeight + kPickerEntryGap) - kPickerEntryGap;
  const float h = listTop - y + listH + kPickerPad;

  // The wheel scrolls a map per notch while the pointer is over the panel. Otherwise the
  // list follows focus when it moves.
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(x, y, kListWidth, h).Contains(in.mousePos)) {
    pickerScroll_ -= static_cast<int>(std::lround(in.wheel));
  }
  if (ui.FocusedId() != pickerFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() != MapEntryId(i)) continue;
      if (i < pickerScroll_) pickerScroll_ = i;
      if (i >= pickerScroll_ + kPickerVisible) pickerScroll_ = i - kPickerVisible + 1;
    }
  }
  pickerFocus_ = ui.FocusedId();
  pickerScroll_ = std::clamp(pickerScroll_, 0, std::max(0, count - kPickerVisible));
  // Room on the right for the scroll bar when the list scrolls.
  const bool scrolls = count > kPickerVisible;
  const float entryW = kListWidth - 2 * kPickerPad - (scrolls ? 22.0f : 0.0f);
  c.FillRect(f.R(x - 6, y - 2, kListWidth + 12, h + 14), Color(0, 0, 0, 0.35f), theme_.Round(18 * s));  // shadow
  c.FillRect(f.R(x, y, kListWidth, h), theme_.panel, theme_.Round(14 * s));
  c.StrokeRect(f.R(x, y, kListWidth, h), theme_.Ink(0.12f), 1.5f * s, theme_.Round(14 * s));

  DrawTabs(f, x + kPickerPad, y + kPickerPad, kListWidth - 2 * kPickerPad, &MapTabId, count > 0 ? MapEntryId(pickerScroll_) : ui::kNoWidget);

  // --- Maps ---
  if (count == 0) {
    const bool custom = pickerTab_ == CustomTab();
    const float px = 28 * s;
    const char* text = custom ? "No custom maps yet. They arrive with mod support." : "This game has no maps listed.";
    const float w = c.MeasureText(theme_.fontSemiBold, px, text);
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2((x + kListWidth * 0.5f) * s - w * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, (listTop + 60) * s)),
                       theme_.textDim, text);
    return;
  }
  // Only the visible maps and one either side register, so spatial navigation can step onto
  // the next one and the list scrolls to follow.
  c.PushClip(f.R(x, listTop, kListWidth, listH));
  const int first = std::max(0, pickerScroll_ - 1);
  const int last = std::min(count - 1, pickerScroll_ + kPickerVisible);
  for (int i = first; i <= last; ++i) {
    const float ey = listTop + static_cast<float>(i - pickerScroll_) * (kPickerEntryHeight + kPickerEntryGap);
    const Rect rect = f.R(x + kPickerPad, ey, entryW, kPickerEntryHeight);
    const ui::WidgetId id = MapEntryId(i);
    const int index = listed[static_cast<size_t>(i)];
    const LobbyMap map = index == kNoVote ? LobbyMap{.name = "No vote"} : index == kAny ? LobbyMap{.name = "Random", .detail = "Any map of any game", .contentId = kAnyPick}
                         : index == kAnyHere ? LobbyMap{.name = "Random " + TabName(pickerTab_), .detail = "Any of these", .contentId = AnyMapOf(content_.games[static_cast<size_t>(pickerTab_)].id)} : maps[static_cast<size_t>(index)];
    // Entries just outside the view are there for focus to step onto, not for the mouse.
    const bool inView = i >= pickerScroll_ && i < pickerScroll_ + kPickerVisible;
    const ui::Interaction ia = ui.Interact(id, rect, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    const bool chosen = index < 0 || mine < 0 ? index == mine : ShownMap() == MapChoice{pickerTab_, index} && (!votes || HasMap(pick_));
    const bool lacking = votes && (index >= 0 || index == kAnyHere) && !EverybodyHas(pickerTab_);  // somebody couldn't play it
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.03f + 0.08f * hot), hot), theme_.Round(10 * s));
    if (chosen) c.FillRect(Rect(rect.x, rect.y + 14 * s, 5 * s, rect.h - 28 * s), theme_.accent, 2.5f * s);
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    const float px = 30 * s;
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(rect.x + 24 * s, f.CapBaseline(theme_.fontSemiBold, px, rect.Center().y)),
                       theme_.OnRow(Color::Lerp(theme_.textDim, theme_.textPrimary, std::max(hot, chosen ? 1.0f : 0.5f)), hot), map.name);
    // The map's detail on the right, in the accent colour for the selected one.
    const int said = votes && !map.contentId.empty() ? VotesFor({{}, map.contentId, map.event}) : 0;
    const std::string detail = lacking ? "Not everybody has it" : said > 0 ? std::format("{} vote{}", said, said == 1 ? "" : "s") : map.detail;
    if (!detail.empty()) {
      const float hpx = 24 * s;
      const float tw = c.MeasureText(theme_.fontSemiBold, hpx, detail);
      c.DrawTextBaseline(theme_.fontSemiBold, hpx, Vec2(rect.x + rect.w - 20 * s - tw, f.CapBaseline(theme_.fontSemiBold, hpx, rect.Center().y)),
                         theme_.OnRow(chosen ? theme_.accent : theme_.textDim, hot), detail);
    }
    if (ia.clicked && staff_) {
      if (!map.contentId.empty()) {
        const bool points = map.event == EventType::Slopestyle;
        order_ = LobbyResult{.action = LobbyAction::Order, .order = "pick", .courseId = map.contentId,
                             .eventType = staffKind_ == 2 ? EventType::Freeride : staffKind_ == 1 ? (points ? EventType::MirrorSlopestyle : EventType::MirrorRace) : map.event};
      }
      ClosePanel();
    } else if (ia.clicked && votes) {
      if (!lacking && (index < 0 || !map.contentId.empty())) pick_.courseId = map.contentId, pick_.event = map.event, ClosePanel();
    } else if (ia.clicked && Proposes(Part::Map)) {
      if (!map.contentId.empty()) {
        pick_.courseId = map.contentId, pick_.event = map.event;
        if (Won(Part::Game)) pick_.gameId = content_.games[static_cast<size_t>(ShownGame())].id;
      }
      ClosePanel();
    } else if (ia.clicked) {
      map_ = {pickerTab_, index};
      mapChosen_ = true;
      if (MapSetsEvent(maps, index, settings_.type)) settings_.type = map.event;
      ClosePanel();
    }
    if (i == pickerScroll_) ui.LinkNav(id, ui::NavDirection::Up, i == 0 ? MapTabId(pickerTab_) : MapEntryId(i - 1));
  }
  c.PopClip();

  ui::ScrollBar(ui, c, theme_, ScrollBarId(), f.R(x + kListWidth - kPickerPad - 8, listTop, 8, listH), pickerScroll_,
                kPickerVisible, count);
}

void EventLobbyScreen::SyncTabWithFocus(ui::Context& ui, ui::WidgetId (*tabId)(int)) {
  // The shoulder buttons go to the next tab from anywhere in the picker.
  if (const int step = (ui.Input().navNextTab ? 1 : 0) - (ui.Input().navPrevTab ? 1 : 0); step != 0 && ui.InteractionEnabled()) {
    pickerTab_ = (std::clamp(pickerTab_, 0, CustomTab()) + step + TabCount()) % TabCount();
    pickerScroll_ = 0;
    ui.SetFocus(tabId(pickerTab_));
    ui.AddCue(ui::Cue::Move);
  }
  // Moving onto a tab switches to it. Done before laying out the entries, so this frame's
  // entries (and the links down into them) are the new tab's.
  for (int tab = 0; tab < TabCount(); ++tab) {
    if (ui.UsingNav() && ui.FocusedId() == tabId(tab) && pickerTab_ != tab) {
      pickerTab_ = tab;
      pickerScroll_ = 0;
    }
  }
  pickerTab_ = std::clamp(pickerTab_, 0, CustomTab());
}

void EventLobbyScreen::DrawTabs(Frame& f, float x, float y, float width, ui::WidgetId (*tabId)(int), ui::WidgetId down) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const int tabs = TabCount();
  const float tabW = (width - static_cast<float>(tabs - 1) * kPickerTabGap) / static_cast<float>(tabs);
  for (int t = 0; t < tabs; ++t) {
    const Rect rect = f.R(x + static_cast<float>(t) * (tabW + kPickerTabGap), y, tabW, kPickerTabHeight);
    const ui::WidgetId id = tabId(t);
    const ui::Interaction ia = ui.Interact(id, rect);
    if (ia.clicked && pickerTab_ != t) {
      pickerTab_ = t;
      pickerScroll_ = 0;
    }
    const bool selected = pickerTab_ == t;
    const float hot = ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.Ink(0.04f + (selected ? 0.08f : 0.0f) + 0.06f * hot), theme_.Round(10 * s));
    if (selected) c.FillRect(Rect(rect.x + 12 * s, rect.y + rect.h - 6 * s, rect.w - 24 * s, 4 * s), theme_.accent, theme_.Round(2 * s));
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    const std::string name = TabName(t);
    float px = 26 * s;
    const float w = c.MeasureText(theme_.fontSemiBold, px, name);
    if (w > rect.w - 16 * s && w > 0.0f) px *= (rect.w - 16 * s) / w;
    const float tw = c.MeasureText(theme_.fontSemiBold, px, name);
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(rect.Center().x - tw * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, rect.Center().y - 1 * s)),
                       selected || hot > 0.5f ? theme_.textPrimary : theme_.textDim, name);
    // Along the tabs, which can be further apart than the entries under them.
    if (t > 0) ui.LinkNav(id, ui::NavDirection::Left, tabId(t - 1));
    if (t + 1 < tabs) ui.LinkNav(id, ui::NavDirection::Right, tabId(t + 1));
    // Straight down into the entries (or stay put on an empty tab).
    ui.LinkNav(id, ui::NavDirection::Down, down != ui::kNoWidget ? down : id);
  }
}

// The character popup: tabs for each installed game plus Custom, and a grid of portraits
// with the name under each. Accept picks the character of whoever opened it and closes.
void EventLobbyScreen::DrawCharacterPicker(Frame& f) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  SyncTabWithFocus(ui, &CharacterTabId);
  const std::vector<LobbyCharacter>& names = *TabCharacters(pickerTab_);
  const int count = static_cast<int>(names.size());
  const int rows = (count + kCharColumns - 1) / kCharColumns;
  const CharacterChoice& chosenNow = seats_[static_cast<size_t>(pickerSeat_)].character;

  if (focusPanel_) {
    if (chosenNow.tab == pickerTab_ && chosenNow.index < count) ui.SetFocus(CharacterEntryId(chosenNow.index));
    else ui.SetFocus(count > 0 ? CharacterEntryId(0) : CharacterTabId(pickerTab_));
    focusPanel_ = false;
  }
  ui.SetDefaultFocus(CharacterTabId(pickerTab_));

  // Dim the lobby, then the panel in the middle of the picture.
  c.FillRect(f.R(0, 0, f.W, f.H), Color(0, 0, 0, 0.55f), 0);
  const float rowH = kCharPortraitHeight + kCharNameHeight;
  const float gridW = kCharColumns * kCharCardWidth + (kCharColumns - 1) * kCharGap;
  const float gridH = kCharRowsVisible * rowH + (kCharRowsVisible - 1) * kCharGap;
  const float w = gridW + 2 * kCharPad;
  const float h = kCharPad + kCharTitleHeight + kPickerTabHeight + kCharGap + gridH + kCharPad;
  const float x = (f.W - w) * 0.5f;
  const float y = (f.H - h) * 0.5f;

  // The wheel scrolls a row per notch while the pointer is over the panel. Otherwise the grid
  // follows focus when it moves.
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(x, y, w, h).Contains(in.mousePos)) {
    pickerScroll_ -= static_cast<int>(std::lround(in.wheel));
  }
  if (ui.FocusedId() != pickerFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() != CharacterEntryId(i)) continue;
      const int row = i / kCharColumns;
      if (row < pickerScroll_) pickerScroll_ = row;
      if (row >= pickerScroll_ + kCharRowsVisible) pickerScroll_ = row - kCharRowsVisible + 1;
    }
  }
  pickerFocus_ = ui.FocusedId();
  pickerScroll_ = std::clamp(pickerScroll_, 0, std::max(0, rows - kCharRowsVisible));
  c.FillRect(f.R(x - 6, y - 2, w + 12, h + 14), Color(0, 0, 0, 0.35f), theme_.Round(22 * s));  // shadow
  c.FillRect(f.R(x, y, w, h), theme_.panel, theme_.Round(16 * s));
  c.StrokeRect(f.R(x, y, w, h), theme_.Ink(0.12f), 1.5f * s, theme_.Round(16 * s));
  const float titlePx = 30 * s;
  c.DrawTextBaseline(theme_.fontBold, titlePx, Vec2((x + kCharPad) * s, f.CapBaseline(theme_.fontBold, titlePx, (y + kCharPad + 14) * s)),
                     theme_.textPrimary, pickerSeat_ > 0 ? std::format("PLAYER {}: CHOOSE A CHARACTER", pickerSeat_ + 1) : "CHOOSE A CHARACTER");

  const float tabsY = y + kCharPad + kCharTitleHeight;
  DrawTabs(f, x + kCharPad, tabsY, gridW, &CharacterTabId, count > 0 ? CharacterEntryId(pickerScroll_ * kCharColumns) : ui::kNoWidget);

  const float gridX = x + kCharPad;
  const float gridY = tabsY + kPickerTabHeight + kCharGap;
  if (count == 0) {
    const bool custom = pickerTab_ == CustomTab();
    const float px = 28 * s;
    const char* text = custom ? "No characters of yours yet. Make one in the Workshop, under Characters." : "This game has no characters listed.";
    const float tw = c.MeasureText(theme_.fontSemiBold, px, text);
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2((gridX + gridW * 0.5f) * s - tw * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, (gridY + 80) * s)),
                       theme_.textDim, text);
    return;
  }

  // Only the visible rows and one either side register, so spatial navigation can step onto
  // the next row and the grid scrolls to follow.
  c.PushClip(f.R(gridX - 8, gridY - 8, gridW + 16, gridH + 16));
  const int firstRow = std::max(0, pickerScroll_ - 1);
  const int lastRow = std::min(rows - 1, pickerScroll_ + kCharRowsVisible);
  for (int i = firstRow * kCharColumns; i < std::min(count, (lastRow + 1) * kCharColumns); ++i) {
    const int row = i / kCharColumns;
    const int col = i % kCharColumns;
    const float cx = gridX + static_cast<float>(col) * (kCharCardWidth + kCharGap);
    const float cy = gridY + static_cast<float>(row - pickerScroll_) * (rowH + kCharGap);
    const Rect card = f.R(cx, cy, kCharCardWidth, rowH);
    const ui::WidgetId id = CharacterEntryId(i);
    // Rows just outside the view are there for focus to step onto, not for the mouse.
    const bool inView = row >= pickerScroll_ && row < pickerScroll_ + kCharRowsVisible;
    const ui::Interaction ia = ui.Interact(id, card, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    const bool chosen = chosenNow == CharacterChoice{pickerTab_, i};
    const float hot = ui.Animate(id ^ 0x2B7E1516u, ia.focused ? 1.0f : 0.0f);
    const std::string& name = names[static_cast<size_t>(i)].name;

    c.FillRect(card, theme_.Ink(0.03f + 0.07f * hot), theme_.Round(12 * s));
    detail::DrawPicture(c, theme_, s, f.R(cx, cy, kCharCardWidth, kCharPortraitHeight), name, names[static_cast<size_t>(i)].image, 110 * s);
    if (chosen) c.FillRect(f.R(cx + 16, cy + kCharPortraitHeight - 8, kCharCardWidth - 32, 4), theme_.accent, theme_.Round(2 * s));
    if (ia.focused && ui.UsingNav()) c.StrokeRect(card, theme_.accent, 2.5f * s, theme_.Round(12 * s));

    // Name under the portrait, shrunk to fit.
    float px = 26 * s;
    const float nw = c.MeasureText(theme_.fontSemiBold, px, name);
    const float room = (kCharCardWidth - 16) * s;
    if (nw > room && nw > 0.0f) px *= room / nw;
    const float tw = c.MeasureText(theme_.fontSemiBold, px, name);
    c.DrawTextBaseline(theme_.fontSemiBold, px,
                       Vec2(card.Center().x - tw * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, (cy + kCharPortraitHeight + kCharNameHeight * 0.5f) * s)),
                       chosen ? theme_.accent : Color::Lerp(theme_.textDim, theme_.textPrimary, std::max(hot, 0.6f)), name);

    if (ia.clicked) {
      seats_[static_cast<size_t>(pickerSeat_)].character = {pickerTab_, i};
      if (const std::string id = CharacterContentId(0); pickerSeat_ == 0 && !id.empty()) lastCharacter_ = id;
      ClosePanel();
    }
    // From the top visible row, Up goes to the row above if there is one, else to the tabs.
    if (row == pickerScroll_) ui.LinkNav(id, ui::NavDirection::Up, row == 0 ? CharacterTabId(pickerTab_) : CharacterEntryId(i - kCharColumns));
  }
  c.PopClip();

  // In the panel's right margin, beside the grid.
  ui::ScrollBar(ui, c, theme_, ScrollBarId(), f.R(x + w - kCharPad * 0.5f - 4, gridY, 8, gridH), pickerScroll_, kCharRowsVisible, rows);
}

// The selected character and map under the list.
void EventLobbyScreen::DrawPreviews(Frame& f) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const float height = f.H - kBottomMargin - kPreviewTop;

  auto card = [&](float x, const char* label, const std::string& name, const std::string& sub, const std::string& image) {
    const float labelPx = 22 * s;
    c.DrawTextBaseline(theme_.fontSemiBold, labelPx, Vec2(x * s, f.CapBaseline(theme_.fontSemiBold, labelPx, kPreviewTop * s)),
                       theme_.textDim, label);
    constexpr float kBand = 66.0f;  // the name under the picture
    const Rect box = f.R(x, kPreviewTop + 22, kPreviewWidth, height - 22 - (name.empty() ? 0.0f : kBand));
    detail::DrawPicture(c, theme_, s, box, name, image, 150 * s);
    if (name.empty()) {
      const float px = 28 * s;
      const float w = c.MeasureText(theme_.fontSemiBold, px, kEmDash);
      c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(box.Center().x - w * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, box.Center().y)),
                         theme_.textDim, kEmDash);
      return;
    }
    // The name under the picture, shrunk to fit.
    const auto text = [&](render::FontId font, float px, float baseline, Color colour, const std::string& words) {
      if (const float w = c.MeasureText(font, px, words); w > box.w) px *= box.w / w;
      c.DrawTextBaseline(font, px, Vec2(box.x, box.y + box.h + baseline * s), colour, words);
    };
    text(theme_.fontBold, 34 * s, 36.0f, theme_.textPrimary, Upper(name));
    text(theme_.fontSemiBold, 22 * s, 62.0f, theme_.textDim, sub);
  };

  card(kMargin, "CHARACTER", CharacterName(0), CharacterSourceName(0), CharacterImage(0));
  const std::string detail = MapDetail();
  if (Votes(Part::Map)) {  // what this player voted for: what it will be is only known at the start
    const LobbyMap* const map = MapOf(pick_);
    const std::optional<int> of = AnyGameOf(pick_);
    const bool any = pick_.courseId == kAnyPick || of;
    const int votes = map || any ? VotesFor(pick_) : 0;
    const std::string label = votes > 0 ? std::format("YOUR VOTE{}{} VOTE{}", kDot, votes, votes == 1 ? "" : "S") : "YOUR VOTE";
    card(kMargin + kPreviewWidth + kPreviewGap, label.c_str(), map ? map->name : any ? "Random" : "", map ? TabName(FindMap(pick_)->tab) + (map->detail.empty() ? "" : kDot + map->detail) : of ? "Any map of " + TabName(*of) : any ? "Any map of any game" : "", map ? map->image : "");
    return;
  }
  card(kMargin + kPreviewWidth + kPreviewGap, "MAP", MapName(), detail.empty() ? MapSourceName() : MapSourceName() + kDot + detail, MapImage());
}

// Who is in the lobby, top right. Local seats only for now; online lobbies add remote players.
void EventLobbyScreen::DrawLobby(Frame& f, const OnlineSettings& online) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const float x = std::max(f.W - kMargin - kLobbyWidth, kMargin + kListWidth + 32.0f), width = f.W - kMargin - x;  // narrower on a 4:3 screen

  const float headPx = 24 * s;
  c.DrawTextBaseline(theme_.fontSemiBold, headPx, Vec2(x * s, f.CapBaseline(theme_.fontSemiBold, headPx, (kListTop - 24) * s)),
                     theme_.textDim, "LOBBY");
  const std::string count = std::format("{} / {}", PlayerCount(), kMaxLocalPlayers);
  const float cw = c.MeasureText(theme_.fontSemiBold, headPx, count);
  c.DrawTextBaseline(theme_.fontSemiBold, headPx,
                     Vec2((x + width) * s - cw, f.CapBaseline(theme_.fontSemiBold, headPx, (kListTop - 24) * s)), theme_.textDim, count);

  // With larger menus there is less room above Start: the seats close up, and what is in them gets smaller.
  constexpr float kSeats = kMaxLocalPlayers * (kSeatHeight + kSeatGap);
  const float k = std::min(1.0f, (f.H - kBottomMargin - kStartHeight - kListTop - 110.0f) / kSeats), seatH = kSeatHeight * k;
  bool asksToJoin = true;  // the first that is free
  for (int i = 0; i < kMaxLocalPlayers; ++i) {
    const LobbySeat& seat = seats_[static_cast<size_t>(i)];
    const float y = kListTop + static_cast<float>(i) * (kSeatHeight + kSeatGap) * k;
    const Rect rect = f.R(x, y, width, seatH);

    if (!seat.taken) {
      const bool next = std::exchange(asksToJoin, false);
      c.FillRect(rect, theme_.Ink(0.02f), theme_.Round(12 * s));
      c.StrokeRect(rect, theme_.Ink(0.10f), 1.5f * s, theme_.Round(12 * s));
      const float px = 30 * s;
      const char* text = next ? "Press START on another controller to join" : "Open";
      const float w = c.MeasureText(theme_.fontSemiBold, px, text);
      c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(rect.Center().x - w * 0.5f, f.CapBaseline(theme_.fontSemiBold, px, rect.Center().y)),
                         theme_.textDim, text);
      continue;
    }

    c.FillRect(rect, theme_.Ink(i == 0 ? 0.09f : 0.07f), theme_.Round(12 * s));
    c.FillRect(f.R(x, y + 18, 6, seatH - 36), theme_.accent.MulAlpha(i == 0 ? 1.0f : 0.6f), theme_.Round(3 * s));

    // Seat number in a circle.
    const Vec2 badge((x + 58) * s, rect.Center().y);
    c.FillCircle(badge, 28 * k * s, i == 0 ? theme_.accent : theme_.Ink(0.16f));
    const std::string number = std::to_string(i + 1);
    const float npx = 32 * k * s;
    const float nw = c.MeasureText(theme_.fontBold, npx, number);
    c.DrawTextBaseline(theme_.fontBold, npx, Vec2(badge.x - nw * 0.5f, f.CapBaseline(theme_.fontBold, npx, badge.y)),
                       i == 0 ? theme_.accentText : theme_.textPrimary, number);

    const std::string name = i == 0 && !online.username.empty() ? online.username : std::format("Player {}", i + 1);
    const float namePx = 40 * k * s;
    c.DrawTextBaseline(theme_.fontBold, namePx, Vec2((x + 106) * s, (y + 50 * k) * s), theme_.textPrimary, name);

    std::string character = CharacterName(i);
    if (character.empty()) character = kEmDash;
    const float subPx = 26 * k * s;
    const float subY = (y + 84 * k) * s;
    if (i == 0) {
      c.DrawTextBaseline(theme_.fontSemiBold, subPx, Vec2((x + 106) * s, subY), theme_.textDim, character + kDot + "Host");
    } else {
      const float tx = (x + 106) * s;
      const float tw = c.MeasureText(theme_.fontSemiBold, subPx, character);
      c.DrawTextBaseline(theme_.fontSemiBold, subPx, Vec2(tx, subY), theme_.textPrimary, character);
      c.DrawTextBaseline(theme_.fontSemiBold, subPx, Vec2(tx + tw, subY), theme_.textDim, kDot + CharacterSourceName(i));
    }

    // Blank until the host's first press shows which device they are on.
    const ui::InputSource source = i == 0 ? hostSource_ : seat.source;
    const char* device = source == ui::kNoInputSource ? "" : source == ui::kKeyboardSource ? "KEYBOARD" : "CONTROLLER";
    const float dpx = 22 * s;
    const float dw = c.MeasureText(theme_.fontSemiBold, dpx, device);
    c.DrawTextBaseline(theme_.fontSemiBold, dpx, Vec2(rect.x + rect.w - 24 * s - dw, f.CapBaseline(theme_.fontSemiBold, dpx, rect.Center().y)),
                       theme_.textDim, device);
  }

  const float noteY = kListTop + kSeats * k + 14;
  if (PlayerCount() > 1) {
    detail::DrawNote(f, theme_, x, noteY, "The other players, each on their own controller:");
    const detail::ButtonHint hints[] = {{render::PromptButton::West, "Character"}, {render::PromptButton::North, "Outfit"}, {render::PromptButton::East, "Leave"}};
    if (guestButtons_) detail::DrawHints(f, theme_, *guestButtons_, x, noteY + 40, width, theme_.textPrimary, hints);
  } else {
    detail::DrawNote(f, theme_, x, noteY, "Split screen: up to four players on this machine.");
  }
}

// Everybody in the online party, where the local seats are otherwise.
bool EventLobbyScreen::Lacks(const PartyPlayer& p) const {
  // Nobody can play what SSX Online itself can't: that isn't for want of the game.
  return !p.canPlay && EventNotYet().empty();
}

std::string EventLobbyScreen::NameOfCharacter(const std::string& contentId) const {
  for (int tab = 0; !contentId.empty() && tab < TabCount(); ++tab) {
    for (const LobbyCharacter& character : *TabCharacters(tab)) {
      if (character.contentId == contentId) return character.name;
    }
  }
  return contentId.starts_with(kCustomCharacterIds) ? kCustomCharacter : kEmDash;
}

// Where the line from a name to its head starts: under it, as straight above the head as can be.
static Vec2 LineStart(const Rect& tag, Vec2 head) {
  const float in = std::min(tag.h * 0.25f, tag.w * 0.5f);
  return {std::clamp(head.x, tag.x + in, tag.Right() - in), tag.Bottom()};
}

static bool Overlap(const Rect& a, const Rect& b) { return a.x < b.Right() && b.x < a.Right() && a.y < b.Bottom() && b.y < a.Bottom(); }

void GlideNameTags(std::span<Rect> shown, std::span<const Rect> places, float part) {
  for (size_t i = 0; i < shown.size(); ++i) {
    shown[i] = {shown[i].x + (places[i].x - shown[i].x) * part, shown[i].y + (places[i].y - shown[i].y) * part, places[i].w, places[i].h};
  }
  // Every round puts at least one more where it goes, and there they keep off each other.
  std::vector<bool> there(shown.size());
  for (bool again = true; again;) {
    again = false;
    for (size_t i = 0; i < shown.size(); ++i) {
      for (size_t k = 0; k < i; ++k) {
        if ((there[i] && there[k]) || !Overlap(shown[i], shown[k])) continue;
        shown[i] = places[i], shown[k] = places[k];
        there[i] = there[k] = again = true;
      }
    }
  }
}

std::vector<Rect> PlaceNameTags(std::span<const NameTag> tags, const Rect& area, float gap) {
  // Whether the line from under a name to its head goes through a rectangle.
  const auto crosses = [](Vec2 from, Vec2 to, const Rect& r) {
    constexpr int kSteps = 12;
    for (int i = 0; i <= kSteps; ++i) {
      if (r.Contains(from + (to - from) * (static_cast<float>(i) / kSteps))) return true;
    }
    return false;
  };
  std::vector<Rect> placed(tags.size());  // empty until they are
  // Once everybody has a place, each is looked at again: an early one may stand in the way of a later one's line.
  constexpr size_t kRounds = 3;
  for (size_t turn = 0; turn < tags.size() * kRounds; ++turn) {
    const size_t i = turn % tags.size();
    const NameTag& tag = tags[i];
    placed[i] = {};
    const float usualX = tag.head.x - tag.size.x * 0.5f, usualY = tag.head.y - tag.size.y - gap * 2.0f;
    Rect best;
    float least = 0.0f;
    // Going aside is worth less than half as much height, and hiding a line or being taken for another's costs most.
    constexpr float kAside[] = {0.0f, -0.35f, 0.35f, -0.7f, 0.7f, -1.05f, 1.05f, -1.5f, 1.5f};
    constexpr float kSideways = 0.7f, kKeep = 0.25f, kChange = 0.6f, kLinesCross = 1.0f, kLineHidden = 1.5f, kOutside = 100.0f;  // the last five in names' heights
    for (size_t k = 0; k < std::size(kAside); ++k) {
      const float x = std::clamp(usualX + kAside[k] * tag.size.x, area.x, std::max(area.Right() - tag.size.x, area.x));
      Rect box(x, usualY, tag.size.x, tag.size.y);
      for (size_t tries = 0; tries < tags.size() * 2; ++tries) {
        float up = box.y;
        for (const Rect& r : placed) {
          if (!r.Empty() && Overlap(box.Inflated(gap * 0.9f), r)) up = std::min(up, r.y - box.h - gap);
        }
        for (size_t other = 0; other < tags.size(); ++other) {
          if (other != i && !tags[other].body.Empty() && Overlap(box, tags[other].body)) up = std::min(up, tags[other].body.y - box.h - gap);
        }
        if (up >= box.y) break;
        box.y = up;
      }
      const Vec2 moved{box.x - usualX, box.y - usualY};
      float cost = -moved.y + kSideways * std::abs(moved.x) + kKeep * std::hypot(moved.x - tag.before.x, moved.y - tag.before.y);
      if (std::abs(moved.x - tag.before.x) > tag.size.x * 0.2f) cost += kChange * tag.size.y;  // to another side: only when it is worth it
      for (size_t other = 0; other < placed.size(); ++other) {
        if (placed[other].Empty()) continue;
        const Vec2 from = LineStart(box, tag.end), otherFrom = LineStart(placed[other], tags[other].end);
        if (crosses(from, tag.end, placed[other]) || crosses(otherFrom, tags[other].end, box)) cost += kLineHidden * tag.size.y;
        const auto side = [](Vec2 a, Vec2 b, Vec2 p) { return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x) > 0.0f; };
        if (side(from, tag.end, otherFrom) != side(from, tag.end, tags[other].end) && side(otherFrom, tags[other].end, from) != side(otherFrom, tags[other].end, tag.end)) cost += kLinesCross * tag.size.y;
      }
      if (box.y < area.y) box.y = area.y, cost += kOutside * tag.size.y;
      if (k > 0 && cost >= least) continue;
      least = cost, best = box;
    }
    placed[i] = best;
  }
  return placed;
}

// Everybody's name over their head, with whether they are ready under it. One that isn't right there has a line to it.
void EventLobbyScreen::DrawNames(Frame& f) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  std::vector<size_t> order;
  for (size_t i = 0; i < std::min(party_.players.size(), scene_.people.size()); ++i) {
    if (scene_.people[i].placed) order.push_back(i);
  }
  // The nearest first: they keep their places, and the others' go around them.
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return scene_.people[a].away < scene_.people[b].away; });
  tags_.resize(party_.players.size());
  struct Text {
    std::string state;
    float namePx = 0.0f, statePx = 0.0f, nameWidth = 0.0f, stateWidth = 0.0f;
    bool ready = false, fresh = false;
    detail::Connection connection;
  };
  std::vector<Text> texts;
  std::vector<NameTag> tags;
  const Vec2 screen{f.W * s, f.H * s};
  constexpr float kGap = 8.0f, kLine = 5.0f;
  const float dt = f.ui.DeltaTime(), glide = 1.0f - std::exp(-dt * 7.0f), calm = 1.0f - std::exp(-dt * 2.5f);
  for (const size_t i : order) {
    const PartyPlayer& p = party_.players[i];
    const LobbyScene::Person& at = scene_.people[i];
    Text& t = texts.emplace_back();
    t.ready = p.canPlay && !p.riding && (p.ready || p.host) && p.signal != PartyPlayer::Signal::Lost;
    t.state = p.signal == PartyPlayer::Signal::Lost ? "CONNECTION LOST" : p.riding ? "RIDING" : Lacks(p) ? "DOESN'T HAVE THIS EVENT" : p.host ? "HOST" : p.ready ? "READY" : "CHOOSING";
    if (!p.tag.empty()) t.state = Upper(p.tag) + kDot + t.state;
    if (!at.shown) t.state = Upper(NameOfCharacter(p.characterId)) + kDot + t.state;
    constexpr float kMostWidth = 250.0f, kPad = 14.0f;
    t.namePx = (p.me ? 32.0f : 27.0f) * s, t.statePx = 20 * s;
    if (const float w = c.MeasureText(theme_.fontBold, t.namePx, p.name); w > kMostWidth * s) t.namePx *= kMostWidth * s / w;
    if (const float w = c.MeasureText(theme_.fontSemiBold, t.statePx, t.state); w > kMostWidth * s) t.statePx *= kMostWidth * s / w;
    t.nameWidth = c.MeasureText(theme_.fontBold, t.namePx, p.name), t.stateWidth = c.MeasureText(theme_.fontSemiBold, t.statePx, t.state);
    // Somebody else, or somebody who has just come, has their name there at once.
    const Vec2 head{at.head.x * f.W, at.head.y * f.H};
    if (tags_[i].whose != p.name + p.characterId) tags_[i] = {.whose = p.name + p.characterId, .head = head}, t.fresh = true;
    const Vec2 moved = (head - tags_[i].head) * (scene_.turns ? 1.0f : calm);
    tags_[i].head = tags_[i].head + moved;
    if (scene_.turns) tags_[i].at = tags_[i].at + moved;
    t.connection = detail::ConnectionOf(c, theme_, p.signal, p.ping, t.namePx);
    tags.push_back({tags_[i].head * s,
                    {std::max(t.nameWidth + t.connection.width, t.stateWidth) + 2 * kPad * s, (p.me ? 72.0f : 64.0f) * s},
                    {at.body.x * screen.x, at.body.y * screen.y, at.body.w * screen.x, at.body.h * screen.y},
                    tags_[i].wanted * s});
  }
  const float rowsEnd = (kMargin + kListWidth + 8) * s;  // names never cover the rows
  // Lines lead to what is to be seen of somebody when who is nearer hides their head.
  for (size_t k = 0; k < tags.size(); ++k) {
    const auto hidden = [&](Vec2 at) { return std::any_of(tags.begin(), tags.begin() + static_cast<std::ptrdiff_t>(k), [&](const NameTag& t) { return t.body.Contains(at); }); };
    const LobbyScene::Person& person = scene_.people[order[k]];
    tags[k].end = {person.head.x * screen.x, person.head.y * screen.y};
    if (!hidden(tags[k].end)) continue;
    const Rect& body = tags[k].body;
    for (const float along : {0.5f, 0.35f, 0.65f, 0.2f, 0.8f, 0.08f, 0.92f}) {
      const Vec2 at{body.x + body.w * along, body.Center().y};
      if (hidden(at)) continue;
      tags[k].end = at;
      break;
    }
  }
  const std::vector<Rect> places = PlaceNameTags(tags, {rowsEnd, chatEnd_ * s, std::max(screen.x - rowsEnd, 0.0f), screen.y - chatEnd_ * s}, kGap * s);
  // They glide to another place when somebody moves or comes.
  std::vector<Rect> boxes = places;
  for (size_t k = 0; k < boxes.size(); ++k) {
    Tag& tag = tags_[order[k]];
    tag.wanted = Vec2{places[k].x - (tags[k].head.x - tags[k].size.x * 0.5f), places[k].y - (tags[k].head.y - tags[k].size.y - kGap * 2.0f * s)} * (1.0f / s);
    if (!texts[k].fresh) boxes[k].x = tag.at.x * s, boxes[k].y = tag.at.y * s;
  }
  GlideNameTags(boxes, places, glide);
  for (size_t k = 0; k < boxes.size(); ++k) tags_[order[k]].at = Vec2{boxes[k].x, boxes[k].y} * (1.0f / s);
  for (size_t k = 0; k < boxes.size(); ++k) {
    // One that is close needs none, unless it is as close to somebody else.
    constexpr float kClose = 26.0f, kFar = 75.0f;
    const Vec2 to = tags[k].end, from = LineStart(boxes[k], to);
    const float away = std::hypot(to.x - from.x, to.y - from.y);
    const bool another = std::any_of(tags.begin(), tags.end(), [&](const NameTag& t) {
      const Vec2 near = LineStart(boxes[k], t.end);
      return &t != &tags[k] && std::hypot(t.end.x - near.x, t.end.y - near.y) < away * 1.5f;
    });
    if (away < (another ? kClose : kFar) * s) continue;
    c.DrawLine(from, to, 2.5f * s, Color(1, 1, 1, 0.9f));
    c.FillCircle(to, 4.5f * s, Color(1, 1, 1, 0.9f));
  }
  for (size_t k = 0; k < boxes.size(); ++k) {
    const PartyPlayer& p = party_.players[order[k]];
    const Rect& box = boxes[k];
    const Text& t = texts[k];
    c.FillRect(box, theme_.panel.WithAlpha(p.me ? 0.88f : 0.72f), theme_.Round(10 * s));
    c.FillRect(Rect(box.x, box.y + box.h - kLine * s, box.w, kLine * s), t.ready ? theme_.accent : theme_.Ink(0.25f), theme_.Round(2 * s));
    const float middle = box.Center().x;
    const Vec2 name{middle - (t.nameWidth + t.connection.width) * 0.5f, f.CapBaseline(theme_.fontBold, t.namePx, box.y + box.h * 0.34f)};
    c.DrawTextBaseline(theme_.fontBold, t.namePx, name, theme_.textPrimary, p.name);
    detail::DrawConnection(c, theme_, t.connection, Vec2(name.x + t.nameWidth, name.y), t.namePx);
    c.DrawTextBaseline(theme_.fontSemiBold, t.statePx, Vec2(middle - t.stateWidth * 0.5f, f.CapBaseline(theme_.fontSemiBold, t.statePx, box.y + box.h * 0.70f)),
                       t.ready ? theme_.accent : theme_.textDim, t.state);
  }
}

void EventLobbyScreen::DrawParty(Frame& f) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  constexpr float kGapBetween = 8.0f;
  // Many of them are in two columns, where the screen is wide enough for that.
  constexpr size_t kOneColumn = 8;
  const size_t players = std::max<size_t>(party_.players.size(), 1);
  const float wide = f.W - 2 * kMargin - kListWidth - 40.0f;
  const bool two = players > kOneColumn && wide >= 900.0f;
  const float width = two ? wide : std::min(kLobbyWidth, wide), x = f.W - kMargin - width;
  const float seat = two ? (width - kGapBetween * 2) * 0.5f : width;
  const size_t rows = two ? (players + 1) / 2 : players;
  // Seats shrink to fit the room above Start.
  const float room = f.H - kBottomMargin - kStartHeight - 60.0f - kListTop;
  const float height = std::min(80.0f, room / static_cast<float>(rows) - kGapBetween);
  const bool oneLine = height < 52.0f;

  const std::string count = std::format("{} / {}", party_.players.size(), party_.most);
  if (HasScene()) {
    // Beside the X, over the picture.
    const float px = 30 * s;
    const std::string text = "PARTY  " + count;
    const float w = c.MeasureText(theme_.fontBold, px, text) + 40 * s;
    const Rect plate((f.W - detail::kIconMargin * 2 - detail::kIconSize) * s - w, detail::kIconMargin * s, w, detail::kIconSize * s);
    c.FillRect(plate, theme_.panel.WithAlpha(0.80f), theme_.Round(12 * s));
    c.DrawTextBaseline(theme_.fontBold, px, Vec2(plate.x + 20 * s, f.CapBaseline(theme_.fontBold, px, plate.Center().y)), theme_.textPrimary, text);
    DrawNames(f);
  } else {
    const float headPx = 24 * s, headY = f.CapBaseline(theme_.fontSemiBold, headPx, (kListTop - 24) * s);
    c.DrawTextBaseline(theme_.fontSemiBold, headPx, Vec2(x * s, headY), theme_.textDim, "PARTY");
    c.DrawTextBaseline(theme_.fontSemiBold, headPx, Vec2((x + width) * s - c.MeasureText(theme_.fontSemiBold, headPx, count), headY), theme_.textDim, count);
  }

  for (size_t i = 0; i < party_.players.size() && !HasScene(); ++i) {
    const PartyPlayer& p = party_.players[i];
    const float left = x + static_cast<float>(i / rows) * (seat + kGapBetween * 2), y = kListTop + static_cast<float>(i % rows) * (height + kGapBetween);
    const Rect rect = f.R(left, y, seat, height);
    c.FillRect(rect, theme_.Ink(p.me ? 0.10f : 0.06f), theme_.Round(12 * s));
    c.FillRect(f.R(left, y + height * 0.2f, 6, height * 0.6f), theme_.accent.MulAlpha(p.me ? 1.0f : 0.4f), theme_.Round(3 * s));
    const std::string state = p.signal == PartyPlayer::Signal::Lost ? "CONNECTION LOST" : p.riding ? "RIDING" : Lacks(p) ? (two || oneLine ? "CAN'T PLAY IT" : "DOESN'T HAVE THIS EVENT") : p.host ? "" : p.ready ? "READY" : "CHOOSING";
    const float px = std::min(24.0f, height * 0.6f) * s, stateWidth = c.MeasureText(theme_.fontSemiBold, px, state);
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(rect.x + rect.w - 24 * s - stateWidth, f.CapBaseline(theme_.fontSemiBold, px, rect.Center().y)),
                       p.ready && p.canPlay && !p.riding ? theme_.accent : theme_.textDim, state);
    std::string about = (p.me ? CharacterName(0) : NameOfCharacter(p.characterId)) + (p.host ? std::string(kDot) + "Host" : std::string());
    if (!p.tag.empty()) about = p.tag + kDot + about;
    if (const std::string vote = VotedFor({Votes(Part::Game) ? p.pick.gameId : std::string(), Votes(Part::Map) ? p.pick.courseId : std::string(), p.pick.event}); !vote.empty()) about += std::string(kDot) + "Votes for " + vote;
    const float from = (left + 28) * s, space = std::max(rect.x + rect.w - 48 * s - stateWidth - from, 1.0f);
    if (oneLine) {  // so many that there is no room for two
      const float namePx = std::min(height * 0.62f, 26.0f) * s;
      const detail::Connection connection = detail::ConnectionOf(c, theme_, p.signal, p.ping, namePx);
      const std::string name = detail::FitText(c, theme_.fontBold, namePx, p.name, std::max(space - connection.width, 1.0f));
      const float line = f.CapBaseline(theme_.fontBold, namePx, rect.Center().y);
      const float named = c.DrawTextBaseline(theme_.fontBold, namePx, Vec2(from, line), theme_.textPrimary, name), w = named + connection.width;
      detail::DrawConnection(c, theme_, connection, Vec2(from + named, line), namePx);
      if (space - w > 60 * s) c.DrawTextBaseline(theme_.fontSemiBold, namePx * 0.8f, Vec2(from + w, f.CapBaseline(theme_.fontSemiBold, namePx * 0.8f, rect.Center().y)), theme_.textDim, detail::FitText(c, theme_.fontSemiBold, namePx * 0.8f, kDot + about, space - w));
    } else {
      const float namePx = height * 0.42f * s, aboutPx = height * 0.28f * s;
      const float line = (y + height * 0.47f) * s;
      const detail::Connection connection = detail::ConnectionOf(c, theme_, p.signal, p.ping, namePx);
      const float named = c.DrawTextBaseline(theme_.fontBold, namePx, Vec2(from, line), theme_.textPrimary, detail::FitText(c, theme_.fontBold, namePx, p.name, std::max(space - connection.width, 1.0f)));
      detail::DrawConnection(c, theme_, connection, Vec2(from + named, line), namePx);
      c.DrawTextBaseline(theme_.fontSemiBold, aboutPx, Vec2(from, (y + height * 0.82f) * s), theme_.textDim, detail::FitText(c, theme_.fontSemiBold, aboutPx, about, space));
    }
  }

  // What is being waited for, beside Start.
  const size_t others = party_.players.size() > 1 ? party_.players.size() - 1 : 0;
  const bool all = std::all_of(party_.players.begin(), party_.players.end(), [](const PartyPlayer& p) { return p.host || p.signal == PartyPlayer::Signal::Lost || (p.ready && p.canPlay); });
  // What this player has a say in: to vote on, or as the winner.
  const auto both = [&](auto&& has) -> std::string { return has(Part::Game) ? has(Part::Map) ? "game and map" : "game" : "map"; };
  const std::string voted = both([&](Part p) { return Votes(p); }), wonFor = both([&](Part p) { return ByWinner(p); });
  const bool wins = Won(Part::Game) || Won(Part::Map);
  const auto said = [&](const PartyPick& p, auto&& of) { return (of(Part::Game) && !p.gameId.empty()) || (of(Part::Map) && !p.courseId.empty()); };
  const bool hasVoted = said(pick_, [&](Part p) { return Votes(p); });
  const auto hasPicked = [&](const PartyPick& p) { return said(p, [&](Part part) { return ByWinner(part); }); };
  const bool nobodyHas = Votes() && ((Votes(Part::Game) && VoteGames().empty()) || (Votes(Part::Map) && VoteMaps().empty()));
  const std::string game = CurrentGame() ? CurrentGame()->id : std::string();
  const auto picker = std::find_if(party_.players.begin(), party_.players.end(), [&](const PartyPlayer& p) { return p.name == party_.picker; });
  const std::string what = party_.raceOn          ? (Watchable() ? "A race is on. Watch it, or get ready for the next." : "A race is on. You are in the next one.")
                     : party_.roomHosts && !CanPlay() ? (nobodyHas ? "There is no game that everybody has." : "You need this game and map installed.")
                     : party_.roomHosts && party_.startsIn ? std::format("The next event starts in {}:{:02}{}", *party_.startsIn / 60, *party_.startsIn % 60, ready_ ? "." : ", or once all are ready.")
                     : party_.roomHosts && ready_ ? "It starts in a moment."
                     : party_.roomHosts           ? (Votes() && !hasVoted ? "Vote for the next " + voted + ", and press Ready." : "Press Ready when you are.")
                     : wins && !hasPicked(pick_)  ? "You won: pick the next " + wonFor + "."
                     : wins && !ready_ && ((Won(Part::Game) && pick_.gameId != party_.gameId) || (Won(Part::Map) && pick_.courseId != party_.courseId)) ? "The host may not have that one. Pick another if it stays like this."
                     : nobodyHas                  ? "There is no game that everybody has."
                     : Votes() && CanPlay() && !hasVoted && !ready_ ? "Vote for the next " + voted + "."
                     : party_.host && !party_.picker.empty() && picker != party_.players.end() && !hasPicked(picker->pick) ? party_.picker + " won and picks the next " + wonFor + "."
                     : Follows() && !CanPlay()    ? "You need the host's game and map installed."
                     : Follows()                  ? (ready_ ? "Waiting for the host to start." : "Press Ready when you are.")
                     : others == 0                ? "Waiting for others to join."
                     : all                        ? "Everybody is ready."
                                                  : "Not everybody is ready yet.";
  const float px = 28 * s, w = c.MeasureText(theme_.fontSemiBold, px, what);
  const float beside = Watchable() ? kStartWidth + kWatchGap : 0.0f;
  if (HasScene()) c.FillRect(Rect((f.W - kMargin - kStartWidth - beside - 28 - 24) * s - w, (f.H - kBottomMargin - kStartHeight) * s, w + 48 * s, kStartHeight * s), theme_.panel.WithAlpha(0.80f), theme_.Round(12 * s));
  c.DrawTextBaseline(theme_.fontSemiBold, px,
                     Vec2((f.W - kMargin - kStartWidth - beside - 28) * s - w, f.CapBaseline(theme_.fontSemiBold, px, (f.H - kBottomMargin - kStartHeight * 0.5f) * s)),
                     theme_.textDim, what);
}

}  // namespace ssx::launcher
