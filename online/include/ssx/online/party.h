#pragma once

#include "ssx/net/session.h"
#include "ssx/online/options.h"
#include "ssx/online/rider_wire.h"
#include "ssx/online/tape.h"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online {

// Of what a party sends (party.cpp, rider_wire.cpp): raise it when that changes, as only the same play together. What is new at the
// end of a message, or a message of its own, is left alone by those who don't know it, and only needs that where they have to.
inline constexpr int kPartyVersion = 51;
std::string PartyCompatibility();  // what a session is told of it

// What a party is going to play, as its host chose it: content ids, which only name what everybody has to have themselves.
struct PartyEvent {
  std::string playId;    // the game it is played as
  std::string courseId;
  std::string choices;   // of that game's options (WriteChoices)
  EventKind kind = EventKind::Race;
  u8 opponents = 0;      // computer riders
  bool mirrored = false;
  bool operator==(const PartyEvent&) const = default;
};

// Who chooses what is played next, for the game and the course each: the host, whoever won the last race, or all of them by vote: what most
// want, or one of all the votes, whichever chance picks.
enum class NextPick : u8 { Host, Winner, Vote, VoteRandom, Count };

enum class Listed : u8 { Unknown, No, Yes, Count };

// How the host keeps the party itself, whatever is played.
struct PartyRoom {
  u8 most = 6;          // players, 2 to Party::kMostPlayers; whoever is in already stays
  bool open = true;     // others can still come in
  u16 toFinish = 60;    // seconds for the others once somebody has finished, 10 to 600
  NextPick nextPlay = NextPick::Host, nextCourse = NextPick::Host;
  bool chat = true;     // players can write to each other in the lobby; off, nobody's words are sent, passed on or shown
  std::string name;     // as net::CleanPlayerName has it; empty for none
  bool server = false;  // the host is a room of the server: it only holds the party, and is neither a rider nor among its members
  // Of such a room: who made it, or was given control of it, while they are there (Party::Keeps), and whether others find it in the server's list,
  // which it only knows once that player said so.
  net::PlayerId keeper = net::kNobody;
  Listed listed = Listed::Unknown;
  bool VotesPlay() const { return nextPlay == NextPick::Vote || nextPlay == NextPick::VoteRandom; }
  bool VotesCourse() const { return nextCourse == NextPick::Vote || nextCourse == NextPick::VoteRandom; }
  bool Votes() const { return VotesPlay() || VotesCourse(); }
  bool operator==(const PartyRoom&) const = default;
};

// What the player who has control of a room would have there: either may be left out. PartyEvent::opponents, and of PartyRoom the name and
// what says whose it is, are the room's own business.
struct RoomWish {
  std::optional<PartyEvent> event;
  std::optional<PartyRoom> room;  // with Listed::Unknown that stays as it is
};

// In place of either in a vote: any that everybody has, whichever chance picks.
inline constexpr const char* kAnyPick = "*";
// Or, for a course, any of one game's: "ssx3/*".
inline bool AnyCourse(std::string_view courseId) { return courseId == kAnyPick || courseId.ends_with("/*"); }

// What one of the players would play next.
struct PartyPick {
  std::string playId, courseId;  // as PartyEvent has them; empty: nothing yet, or no vote on it
  EventKind kind = EventKind::Race;  // for a course that is there for more than one
  bool Empty() const { return courseId.empty(); }
  bool operator==(const PartyPick&) const = default;
};

// What came of a vote on the next game and course, which are counted apart; nothing of one that isn't voted on. What has the most votes won; without one such, and
// always with NextPick::VoteRandom, every vote is a lot, and one is drawn.
struct PartyVote {
  struct Choice {
    std::string id;  // PartyEvent::playId or courseId, or what AnyCourse knows
    EventKind kind = EventKind::Race;  // of a course
    u8 votes = 0;
    bool operator==(const Choice&) const = default;
  };
  struct Count {
    std::vector<Choice> choices;  // those with votes
    u8 won = 0;                   // which of them
    const Choice* Won() const { return won < choices.size() ? &choices[won] : nullptr; }
    bool operator==(const Count&) const = default;
  };
  Count plays, courses;
  bool Empty() const { return plays.choices.empty() && courses.choices.empty(); }
  bool operator==(const PartyVote&) const = default;
};

// How good somebody's connection to the host is.
enum class Signal : u8 { Good, Poor, Bad, Lost };

struct PartyMember {
  net::PlayerId id = net::kNobody;
  std::string name;
  std::string characterId, outfit;  // Wardrobe::Outfit
  std::string shown;  // the outfit that this machine shows them in: `outfit`, unless Show said otherwise since
  bool ready = false;
  bool canPlay = false;  // has everything the event needs
  PartyPick pick;         // for the next event, where they have a say in it (PartyRoom::nextPlay, nextCourse)
  bool computer = false;  // a computer rider, whom one machine moves (Party::MovesComputers): no name of its own, never in the lobby
  std::vector<std::string> plays;  // the games they have, as PartyEvent::playId; empty: not known yet
  // In the race that is on, or was last.
  bool races = false;
  bool here = false;     // still in it
  bool loaded = false;
  float left = 0.0f;     // m to the finish, once anything came of them
  u32 points = 0;        // so far, or at the finish
  std::optional<double> time;  // seconds, once they finished
  bool stood = false;    // left once the time was up, where what everybody has by then counts (TimeUpCounts)
  bool Counts() const { return here || time || stood; }  // leaving takes no result away from who has one
  // Their connection to the host, as the host said last: there and back in seconds (below 0: not known yet), how much gets
  // lost (0 to 1), and what that makes. The host's own is the one to the server, where there is one.
  float ping = -1.0f, loss = 0.0f;
  Signal signal = Signal::Good;
  // Who they are to the official server (net::RelaySlot), as only the host sees it from where their packets come, and they can't
  // choose it; below 0: not known, or the party isn't there.
  int slot = -1;
};

// People who play an event together, over a net::Session: who is there and what they chose, then a race that begins for
// all at the same moment, with each machine moving its own rider and showing the others'. It knows no game, loads nothing
// and draws nothing. Call Update every frame.
//
// The host decides what is played, when it starts and when it is over. Everybody else's word is only taken about
// themselves. Whoever loses the connection for a while (net::Session::kSilenceTimeout) keeps their place in the race. When the
// host is gone, those who want to (SetGoesOn) go on with another of them as the host, in the same race by the same clock.
// The computer riders go on as well when the machine that moves them is gone: the host says whose takes them over.
class Party {
public:
  enum class Stage { Connecting, Lobby, Loading, Racing, Closed };
  // The owner's choice, and as many riders as the games' own code has been given room for. The host sends everybody to
  // everybody: up to 1.5 Mbit/s with 6, and 6 with 16, of whom each hears of those further off less often (Goes).
  static constexpr int kMostPlayers = 32;  // in rooms whose server lets them have so many
  static constexpr size_t kMostRiders = 32;  // in a race, with the computer riders; those only take what PartyRoom::most leaves free
  static constexpr double kToFinish = 60.0;  // seconds for the others once somebody has finished, unless the host says otherwise (PartyRoom)

  // `compatibility`: two play together only when theirs are the same.
  static std::unique_ptr<Party> Host(std::unique_ptr<net::Transport> transport, std::string name, std::string compatibility);
  static std::unique_ptr<Party> Join(std::unique_ptr<net::Transport> transport, const platform::NetAddress& host, std::string name, std::string compatibility);

  // Nobody is there: it is in the race of a replay from the start and says of everybody what Play brings back. Update isn't called.
  static std::unique_ptr<Party> Replay(const Tape& tape, PartyEvent event, u32 seed, std::string myName);
  void Play(const Tape::Heard& heard);
  void SetClock(double clock) { playsAt_ = clock; }  // that of the race, which nothing else moves
  // What comes of the others in a race, for a replay (Tape::heard). It is noted for as long as this player is in the race, unless
  // nobody wants it in this round.
  void DropHeard() { keeps_ = false, heard_.clear(); }
  std::vector<Tape::Heard> TakeHeard() { return std::exchange(heard_, {}); }

  void Update(double now);  // seconds, on any clock of this machine that begins at 0 or later
  Stage GetStage() const { return stage_; }
  const std::string& WhyClosed() const { return why_; }
  bool IsHost() const { return plays_ ? playsHost_ : session_.IsHost(); }
  net::PlayerId HostId() const { return session_.HostId(); }
  // Whether this machine goes on without the host (net::SessionConfig::goesOn). At any time.
  void SetGoesOn(bool on);
  // The host's, in a party on a server: how long it is to that and back, in seconds, for everybody to see.
  void SetServerPing(std::optional<double> ping) { serverPing_ = ping; }
  // The host's, for whatever carries the packets: who is gone (net::Session::Drop), and where somebody is.
  void Drop(const platform::NetAddress& address) { session_.Drop(address); }
  std::optional<platform::NetAddress> AddressOf(net::PlayerId id) const { return session_.AddressOf(id); }
  net::PlayerId Me() const { return plays_ ? playsMe_ : session_.LocalId(); }
  const std::vector<PartyMember>& Members() const { return members_; }  // this one included, by their ids
  const PartyMember* Find(net::PlayerId id) const;

  // --- The lobby ---
  const PartyEvent& Event() const { return event_; }
  void SetEvent(const PartyEvent& event);  // the host's; nobody is ready for another one than they said
  const PartyRoom& Room() const { return room_; }
  void SetRoom(PartyRoom room);  // the host's
  // Whether the room that holds this party takes both from this player, as a host sets them. The room says so, and checks it.
  bool Keeps() const { return !plays_ && !IsHost() && room_.server && room_.keeper != net::kNobody && room_.keeper == Me(); }
  void Wish(RoomWish wish);
  bool Wishes() const { return wished_ || wish_.event || wish_.room; }  // until the room has done, or refused, what was asked last
  // The room's: what its keeper would have, until WishDone.
  const RoomWish* Wished() const { return IsHost() && wished_ ? &wish_ : nullptr; }
  void WishDone();
  // This machine's player. Sent when any of it changes.
  void SetMine(const std::string& characterId, const std::string& outfit, bool ready, bool canPlay);
  void SetPlays(std::vector<std::string> plays);  // the games this machine has, for votes
  void Show(net::PlayerId id, const std::string& outfit);
  // Something small between two applications, which the party doesn't look into. It arrives, once, in the order sent.
  static constexpr size_t kLongestNote = net::kMaxMessage - 1;
  struct Note {
    net::PlayerId from = net::kNobody;
    std::vector<u8> what;
  };
  void SendNote(net::PlayerId to, std::span<const u8> what);
  // What players say to each other in the lobby, as FilterChat has it, the latest last. It goes to who is here now.
  struct Line {
    net::PlayerId from = net::kNobody;
    std::string name, text;
    u32 number = 0;  // on this machine, from 1
  };
  bool Say(std::string_view text);  // false if nothing went out: there is nothing in it, or it is too soon (CanSay)
  bool CanSay() const;
  // Whose lines aren't shown here, by PartyMember::slot: guests on the official server only read.
  void SetOnlyRead(std::set<int> slots) { onlyRead_ = std::move(slots); }
  // The host's, apart from PartyRoom::chat, which everybody is told of: off, it passes on nothing that anybody says, whatever their game is, and what was said meanwhile is gone.
  // Nobody is told.
  void SetChatPasses(bool on) { chatPasses_ = on; }
  bool ChatPasses() const { return chatPasses_; }
  const std::vector<Line>& Chat() const { return chat_; }
  // What happened that players should hear of: somebody's connection got lost or came back, or there is another host.
  struct News {
    enum class Kind { Lost, Back, NewHost } kind;
    net::PlayerId who = net::kNobody;
    std::string name;
  };
  std::vector<News> TakeNews() { return std::exchange(news_, {}); }
  std::vector<Note> TakeNotes() { return std::exchange(notes_, {}); }
  // Counts the events there were: with each, what was picked for the next one is over.
  u32 Turn() const { return turn_; }
  // What this player would play next. Of an earlier turn it is ignored.
  void SetPick(u32 turn, const PartyPick& pick);
  // Who chooses what goes by `next`, of PartyRoom, now: the host, or the winner while they are there. Nobody when it is voted on.
  net::PlayerId Picker(NextPick next) const;
  // The host's: what the winner would have it play, if they have a say in it and said so. Of a game and a course only what
  // is theirs, with the other one empty. `has`: whether it can be played here.
  template <class Has>
  std::optional<PartyPick> Next(Has&& has) const {
    const net::PlayerId winner = Picker(NextPick::Winner);
    const PartyMember* m = winner != Me() ? Find(winner) : nullptr;
    PartyPick pick = m ? m->pick : PartyPick{};
    if (room_.nextPlay != NextPick::Winner) pick.playId.clear();
    if (room_.nextCourse != NextPick::Winner) pick.courseId.clear(), pick.kind = EventKind::Race;
    return (!pick.playId.empty() || !pick.courseId.empty()) && has(pick) ? std::optional(pick) : std::nullopt;
  }
  // Whether all who are here have this game, or a course's.
  bool EverybodyHas(std::string_view playId) const;
  // The host's: the votes as they are now, of those for what everybody has. `has`: whether this machine has a course; only
  // that of the pick counts. `chance`: a number that decides where the votes don't.
  PartyVote CountVotes(const std::function<bool(const PartyPick&)>& has, u32 chance) const;
  // Who a race is started with: everybody, who all have to be ready and able; those who are,
  // with those who are still in the last race, for another go; or all who are able.
  enum class Who { Everybody, Ready, Able };
  bool CanStart(Who who = Who::Everybody) const;
  // The host's: characters for computer riders, of which each race takes the event's number (PartyEvent::opponents).
  void SetComputers(std::vector<std::string> characters) { computers_ = std::move(characters); }
  // The host's: when the next race begins by itself, in seconds from now, for everybody to see. Nothing: it doesn't.
  void SetStartsIn(std::optional<double> seconds);
  std::optional<double> StartsIn() const { return begins_ ? std::optional(std::max(*begins_ - HostNow(), 0.0)) : std::nullopt; }
  // How long the event may last (Style::TimeLimit), which every machine that has the game works out for itself. A room of the
  // server doesn't, and is told.
  void SetTimeLimit(std::optional<double> seconds);
  void Start(Who who = Who::Everybody);  // the host's: a race, also right after another
  // The same of what a vote came to. Whoever was ready for it is ready for that.
  // `computersBy`: whose machine moves the computer riders, if not the host's. Without them in the race there are none.
  void Start(Who who, const PartyEvent& event, PartyVote vote, net::PlayerId computersBy = net::kNobody);
  const PartyVote& Vote() const { return vote_; }  // that this round came from; empty without one
  // In a room, which can't ride: as whom computers would ride on this player's machine, by the game played. The room only takes it
  // from who made it (room::Keeper::SetOwner), and nobody else has to say so.
  using Offers = std::map<std::string, std::vector<std::string>>;
  void OfferComputers(Offers offers);
  std::vector<std::string> Offered(net::PlayerId by, const std::string& playId) const;  // the host's
  // Whether this machine moves the computer riders of this race: the host's, or in a room that of who made it. When that
  // one leaves the race, the host has another take them over, whose OnlineView puts them on from where they were.
  bool MovesComputers() const { return computersBy_ != net::kNobody && computersBy_ == Me(); }
  static constexpr double kRoomShows = 20.0;  // seconds that a room leaves everybody at the results, once all are through
  static constexpr net::PlayerId kFirstComputer = net::kLastPlayerId + 1;  // their ids, one after the other
  static constexpr size_t kMostComputers = 8;  // as far as kMostRiders has room for them

  // --- The race ---
  u32 Round() const { return round_; }  // another one for each race
  u32 Seed() const { return seed_; }    // EventRules::seed of this race, the same for everybody
  bool RaceOn() const;                  // one is, with or without this machine's player
  bool Racing() const;                  // this machine's player is in the race that loads or is on
  void Loaded(double waits);            // ready to go, with a wait of this many seconds at the start
  // Seconds since the start by the host's clock, below zero before it. Nothing until everybody has loaded.
  std::optional<double> Clock() const;
  // After a step, with the race's time at it. Sent only as often as it is worth it.
  // `who`: one of the computer riders that this machine moves, instead of its player.
  void SendRider(const RiderState& rider, double clock, float left, net::PlayerId who = net::kNobody);
  // Somebody else's, to be drawn now. Null when nothing is known of them.
  // `ground`: what they ride on, for what is guessed. `at`: as of when, by Clock and never earlier than asked for before;
  // now without it.
  const RiderState* RiderOf(net::PlayerId id, const Ground* ground = nullptr, std::optional<double> at = std::nullopt, bool whole = false);
  // Whom this machine's player looks at instead of their own rider (kNobody), for the host to tell them more of that one.
  void Watch(net::PlayerId whom);
  // Looking on at a race without being in it: for who joined while it runs, or left it for the lobby. From then on there is a
  // Clock, and RiderOf says where everybody is. LeaveRace ends it, for this player alone.
  bool CanLookOn() const;
  void LookOn();
  bool LooksOn() const { return looksOn_; }
  // What one of this machine's riders did to somebody else's (online::Blow), and what was done to this one's.
  struct TakenBlow {
    net::PlayerId from = net::kNobody, to = net::kNobody;  // `to` is this player, or a computer rider that this machine moves
    std::vector<u8> what;
  };
  void SendBlow(net::PlayerId to, std::span<const u8> what, net::PlayerId by = net::kNobody);  // `by`: a computer rider that this machine moves
  std::vector<TakenBlow> TakeBlows() { return std::exchange(blows_, {}); }
  void Finish(double time, u32 points, net::PlayerId who = net::kNobody);
  // Out of the race, back in the lobby. When it is the host, also one that doesn't ride, the race is over for all.
  void LeaveRace();
  bool AllDone() const;  // everybody in it has finished, left or run out of time
  // When the race is over for those still in it, by Clock: PartyRoom::toFinish after the first finish. Nothing before that, nor in an
  // event for points with a limit, which counts down to its end anyway.
  std::optional<double> EndsAt() const;
  const std::optional<double>& TimeLimit() const { return limit_; }  // SetTimeLimit's; a room's is the longest that a player has told it
  bool Out(const PartyMember& m) const;  // didn't finish in time, or within the time limit
  // Who is in front: those who finished by their times, then the others by how far they have to go. Who left before they had a result comes last.
  std::vector<const PartyMember*> Standings() const;

private:
  Party(net::Session session);
  void Handle(const net::SessionEvent& event);
  void HandleMessage(net::PlayerId from, std::span<const u8> data);
  void SendEvent(net::PlayerId to);
  void SendMine(net::PlayerId to);
  void SendWish();
  void SendRound(net::PlayerId to);
  void SendLoaded();
  void SendDone(const PartyMember& of);
  void HostChanged();
  void TellConnections();
  void NoteConnection(PartyMember& m, float ping, float loss, bool lost);
  void Leaves(PartyMember& m);  // the race, by their own doing or their machine's
  void ListPlayers();  // those the session has who aren't among the members yet
  void BeginRound(u32 round, u32 seed, const std::vector<net::PlayerId>& who, net::PlayerId by, const std::vector<std::string>& computers);
  void ComputersOut();
  void PassComputersOn();  // the host's
  void SendMover();
  bool IsComputer(net::PlayerId id) const;
  bool Goes(net::PlayerId to, std::span<const u8> data);
  void AddLine(net::PlayerId from, const std::string& name, std::string text);
  void SetTurn(u32 turn);
  bool Hidden(net::PlayerId id) const { return room_.server && id == HostId(); }
  void Go(double at);
  PartyMember* Get(net::PlayerId id);
  double HostNow() const { return now_ + offset_; }

  net::Session session_;
  Stage stage_ = Stage::Connecting;
  std::string why_;
  std::vector<PartyMember> members_;
  std::vector<PartyMember> gone_;  // who raced this round and then left the party, for the standings
  PartyEvent event_;
  PartyRoom room_;
  std::string myCharacter_, myOutfit_;
  std::vector<std::string> computers_;
  net::PlayerId computersBy_ = net::kNobody;
  Offers myOffers_;
  bool offersTold_ = true;
  std::map<net::PlayerId, Offers> offered_;
  // The wish that is next, or in a room the one that came; the number of the one under way; and that of the room's last one.
  RoomWish wish_;
  std::optional<u32> wished_;
  u32 wishes_ = 0, heeded_ = 0;
  std::optional<double> limit_, begins_;     // begins_: by the host's clock
  std::map<net::PlayerId, double> limits_;   // as each rider said, for a room
  bool ready_ = false, canPlay_ = false;
  PartyPick myPick_;
  std::vector<std::string> myPlays_;
  PartyVote vote_;
  std::vector<u8> toldSlots_;  // the last kSlots that went out
  std::vector<Line> chat_;
  bool chatPasses_ = true;
  u32 lines_ = 0;  // so far
  std::set<int> onlyRead_;
  std::map<net::PlayerId, std::vector<double>> said_;  // when each did lately
  u32 turn_ = 0;
  u32 judged_ = 0;                       // the last round that is over
  net::PlayerId winner_ = net::kNobody;  // of that one, as the host has it
  // Where everybody in the race was last, and whom they look at; for the host, whose riders each hears of every time and how
  // often the others came up.
  struct Hears {
    double until = -1e9;
    std::vector<net::PlayerId> near;
    std::map<net::PlayerId, u32> others;
  };
  std::map<net::PlayerId, Vec3> places_;
  std::map<net::PlayerId, net::PlayerId> watches_;
  std::set<net::PlayerId> lookers_;  // who looks on without riding
  bool looksOn_ = false;             // as this player does
  std::map<net::PlayerId, Hears> hears_;
  u32 seed_ = 1;
  u32 round_ = 0;
  double now_ = 0.0;
  // How far the host's clock is ahead of this one, from the quickest answer of the last few.
  struct Answer {
    double took, offset;
  };
  std::vector<Answer> answers_;
  double offset_ = 0.0, wantedOffset_ = 0.0, nextAsk_ = -1e9;
  double waits_ = 0.0, loadBy_ = 0.0;
  std::optional<double> startsAt_;  // on the host's clock
  std::map<net::PlayerId, RiderTeller> tellers_;
  std::map<net::PlayerId, RemoteRider> riders_;
  std::vector<TakenBlow> blows_;
  std::vector<Note> notes_;
  std::vector<News> news_;
  bool goesOn_ = false;
  std::optional<double> serverPing_;
  bool wasHost_ = false;       // as of the last word of who is
  bool withoutHost_ = false;   // the race goes on though the host isn't in it: it only became the host since, or never rides
  bool over_ = false;          // and that host has said that it is over
  double nextTell_ = 0.0, nextLog_ = 0.0;
  void Hear(Tape::Heard heard) {
    if (keeps_ && Racing()) heard_.push_back(std::move(heard));
  }
  bool keeps_ = false;
  std::vector<Tape::Heard> heard_;
  bool plays_ = false, playsHost_ = false;  // a replay's
  net::PlayerId playsMe_ = net::kNobody;
  double playsAt_ = 0.0;
};

}  // namespace ssx::online
