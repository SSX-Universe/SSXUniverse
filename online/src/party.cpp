// What is sent between a party's machines. Every message starts with what it is (u8).
//   Event   host to all: the game (text), the course (text), the options (text), the kind (u8), computer riders (u8),
//           mirrored (u8); the room: most players, open (u8), seconds to finish (u16), who picks the next course and the next game (u8 each), whether there is a chat (u8), its name (text);
//           who won last (u8), the turn (u32: how many events there were), whether the host is a room (u8), and when the next
//           race begins by itself on the host's clock (u64, 0: it doesn't)
//   Mine    to all: the sender's character and outfit (texts), flags (u8), the turn (u32) and what they would play next in it:
//           the game and the course (texts), the kind (u8)
//   Ask     to the host, may get lost: the sender's clock (u64, microseconds)
//   Answer  back: that clock, the host's (u64 each)
//   Begin   host to all: a round (u32), who is in it (u8 and ids), whose machine moves the computer riders (u8), and their
//           characters (u8 and texts)
//   Computers  to a host that is a room: for each game its text, and as whom computers would ride in it (u8 and texts)
//   Loaded  to the host: the round (u32), how long the sender's game waits at the start (u32, ms)
//   Go      host to all: the round (u32), when its time is 0 on the host's clock (u64)
//   Rider   to all, may get lost: the round (u32), whose (u8), the race's time (i32, ms), metres left (f32), points (u32), then the
//           rider (rider_wire.h). Whose is the sender's own, or one of the computer riders from who moves them
//   Done    to all: the round (u32), whose (u8), the time (u32, ms), points (u32)
//   Blow    to whom it hit (for a computer rider who moves it): the round (u32), by and to whom (u8 each), then what it was
//   Out     to all: the round (u32): the sender left it; from the host it is over for everybody
//   Links   to all: the round (u32), whose rider's (u8), then which of their bones keep their place on which (BoneLinks)
//   Connections  host to all, may get lost: for each player their id (u8), there and back in ms (u16, 0xFFFF: not known), how much
//           gets lost (u8, 255: all) and whether the connection is lost for now (u8). The host's own is the one to the server, if any
//   Watch   to the host: the round (u32), whom the sender looks at (u8, kNobody: their own rider)
//   Limit   to a host that is a room: the round (u32), how long the race may last (u32, ms), again when that changes
//   Chat    to all: what a player says in the lobby (text), which everybody filters and counts for themselves
//   Slots   host to all, in a party on the official server: for each player their id and their slot there (u8 each)
//   Mover   host to all: the round (u32), whose machine moves the computer riders from now on (u8, kNobody: they are out of it)
//   Note    to anybody: whatever the application has to say (outfit_share.cpp)
#include "ssx/online/party.h"

#include "ssx/online/chat.h"
#include "ssx/online/content_id.h"
#include "ssx/online/outfit.h"

#include "ssx/core/log.h"
#include "ssx/net/relay.h"
#include "ssx/net/wire.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <random>
#include <utility>

namespace ssx::online {
namespace {

enum : u8 { kEvent = 1, kMine, kAsk, kAnswer, kBegin, kLoaded, kGo, kRider, kDone, kOut, kBlow, kNote, kLinks, kConnections, kWatch, kLimit, kComputers, kWish, kChat, kSlots, kMover };
constexpr size_t kLongestBlow = 64, kMostBlows = 32;  // bytes; kept at once
constexpr size_t kLongestId = 200;
constexpr size_t kMostPlays = 32, kMostOffers = 8;
constexpr size_t kMostNotes = 1024;  // kept for an application that doesn't take them
constexpr size_t kRiderHeader = 1 + 4 + 1 + 4 + 4 + 4;
// What a player can say in a while. The others allow for some more, as it may come all at once.
constexpr size_t kMostSaid = 5, kMostHeard = 8, kMostLines = 40;
constexpr double kSaidWhile = 10.0;
constexpr double kAskEvery = 0.2, kAskLaterEvery = 1.0;
constexpr size_t kAnswersKept = 12;
// How fast the host's clock as known here is put right, a second a second, and by how much it is put right at once.
constexpr double kClockCatchesUp = 0.05, kClockJumps = 0.5;
constexpr double kLongestLoad = 60.0;  // then it starts without those who aren't there yet
constexpr double kLongestWait = 30.0;
constexpr double kLongestLimit = 3600.0;
constexpr double kStillLoads = 10.0;   // a machine that loads can be quiet for this long
constexpr double kBeforeGo = 0.5;      // for word of it to reach everybody before the wait at the start begins

using Delivery = net::Session::Delivery;

PartyRoom Allowed(PartyRoom room) {
  room.most = std::clamp<u8>(room.most, 2, Party::kMostPlayers);
  room.toFinish = std::clamp<u16>(room.toFinish, 10, 600);
  if (room.nextPlay >= NextPick::Count) room.nextPlay = NextPick::Host;
  if (room.nextCourse >= NextPick::Count) room.nextCourse = NextPick::Host;
  if (room.listed >= Listed::Count) room.listed = Listed::Unknown;
  if (!room.name.empty()) room.name = net::CleanPlayerName(room.name);
  return room;
}

u64 Micro(double seconds) { return static_cast<u64>(static_cast<i64>(seconds * 1e6)); }
double Seconds(u64 micro) { return static_cast<double>(static_cast<i64>(micro)) / 1e6; }

}  // namespace

std::string PartyCompatibility() { return std::format("ssx-universe party {}", kPartyVersion); }

Party::Party(net::Session session) : session_(std::move(session)), wasHost_(session_.IsHost()) {
  session_.SetFilter([this](net::PlayerId to, std::span<const u8> data) { return Goes(to, data); });  // a party stays where it is
  session_.SetGate([this](net::PlayerId, std::span<const u8> data) { return (chatPasses_ && room_.chat) || data.empty() || data[0] != kChat; });
}

std::unique_ptr<Party> Party::Host(std::unique_ptr<net::Transport> transport, std::string name, std::string compatibility) {
  return std::unique_ptr<Party>(new Party(net::Session::Host(std::move(transport), {std::move(name), std::move(compatibility), kMostPlayers + 1})));
}

std::unique_ptr<Party> Party::Join(std::unique_ptr<net::Transport> transport, const platform::NetAddress& host, std::string name, std::string compatibility) {
  return std::unique_ptr<Party>(new Party(net::Session::Join(std::move(transport), host, {std::move(name), std::move(compatibility), kMostPlayers})));
}

std::unique_ptr<Party> Party::Replay(const Tape& tape, PartyEvent event, u32 seed, std::string myName) {
  struct Nowhere : net::Transport {
    void Send(const platform::NetAddress&, std::span<const u8>) override {}
    bool Receive(platform::NetAddress&, std::vector<u8>&) override { return false; }
  };
  std::unique_ptr<Party> party = Host(std::make_unique<Nowhere>(), "Replay", {});
  party->plays_ = true, party->playsHost_ = tape.host, party->playsMe_ = tape.me;
  party->event_ = std::move(event);
  party->room_.toFinish = tape.toFinish;
  party->seed_ = seed;
  party->round_ = 1;
  party->stage_ = Stage::Racing;
  party->members_.push_back({.id = tape.me, .name = std::move(myName), .races = true, .here = true, .loaded = true});
  for (const Tape::Rider& r : tape.riders) {
    if (r.computer && r.hosted) party->computersBy_ = tape.me;
    party->members_.push_back({.id = r.id, .name = r.name, .characterId = r.characterId, .outfit = r.outfit, .shown = r.outfit, .computer = r.computer, .races = true, .here = true, .loaded = true});
  }
  return party;
}

void Party::Play(const Tape::Heard& heard) {
  using Kind = Tape::Heard::Kind;
  if (heard.kind == Kind::Took) computersBy_ = playsMe_;
  PartyMember* about = Get(heard.who);
  if (!about) return;
  switch (heard.kind) {
    case Kind::Word:
      if (!riders_[heard.who].Add(heard.clock, heard.now, heard.data)) return;
      if (!about->time) {
        if (std::isfinite(heard.left)) about->left = std::max(heard.left, 0.0f);
        about->points = heard.points;
      }
      break;
    case Kind::Links: (void)riders_[heard.who].AddLinks(heard.data); break;
    case Kind::Done:
      if (about->time) return;
      about->time = heard.clock, about->points = heard.points, about->left = 0.0f;
      break;
    case Kind::Blow:
      if (blows_.size() < kMostBlows) blows_.push_back({heard.who, heard.to, heard.data});
      break;
    case Kind::Out:
    case Kind::Left:
      Leaves(*about);
      riders_.erase(heard.who);
      if (heard.kind == Kind::Out) break;
      gone_.push_back(*about);
      std::erase_if(members_, [&](const PartyMember& m) { return m.id == heard.who; });
      break;
    default: break;  // whom the player watched is the ride's business
  }
}

PartyMember* Party::Get(net::PlayerId id) {
  const auto it = std::find_if(members_.begin(), members_.end(), [&](const PartyMember& m) { return m.id == id; });
  return it == members_.end() ? nullptr : &*it;
}

void Party::Leaves(PartyMember& m) {
  if (Out(m) && TimeUpCounts(event_.kind)) m.stood = true;
  m.here = false;
}

const PartyMember* Party::Find(net::PlayerId id) const { return const_cast<Party*>(this)->Get(id); }

void Party::ListPlayers() {
  for (const net::SessionPlayer& p : session_.Players()) {
    if (Get(p.id) || Hidden(p.id)) continue;
    PartyMember m{.id = p.id, .name = p.name};
    if (p.id == Me()) m.characterId = myCharacter_, m.outfit = m.shown = myOutfit_, m.ready = ready_, m.canPlay = canPlay_, m.pick = myPick_, m.plays = myPlays_;
    members_.push_back(std::move(m));
  }
}

void Party::Update(double now) {
  const double passed = std::clamp(now - now_, 0.0, 0.1);
  now_ = now;
  offset_ += std::clamp(wantedOffset_ - offset_, -passed * kClockCatchesUp, passed * kClockCatchesUp);
  session_.Update(now);
  for (net::SessionEvent event; session_.Poll(event);) Handle(event);
  if (session_.GetState() != net::Session::State::Open) return;

  // Those the session has, each with what is known of them.
  std::erase_if(members_, [this](const PartyMember& m) { return Hidden(m.id); });
  std::erase_if(members_, [&](const PartyMember& m) {
    if (m.computer) return false;  // as long as the round
    const bool left = std::none_of(session_.Players().begin(), session_.Players().end(), [&](const net::SessionPlayer& p) { return p.id == m.id; });
    if (left && m.races) gone_.push_back(m), Leaves(gone_.back()), Hear({.kind = Tape::Heard::Kind::Left, .who = m.id});
    return left;
  });
  PassComputersOn();
  ListPlayers();
  std::sort(members_.begin(), members_.end(), [](const PartyMember& a, const PartyMember& b) { return a.id < b.id; });
  std::erase_if(riders_, [&](const auto& r) { return !Find(r.first); });
  if (stage_ == Stage::Connecting) stage_ = Stage::Lobby;
  SendWish();

  if (judged_ != round_ && !RaceOn()) {  // over: who won it
    judged_ = round_;
    if (IsHost()) {
      const auto order = Standings();
      const auto first = std::find_if(order.begin(), order.end(), [this](const PartyMember* m) { return !m->computer && Find(m->id); });  // who is gone can't choose
      winner_ = first != order.end() && (*first)->time && !Out(**first) ? (*first)->id : net::kNobody;
      SendEvent(net::kEveryone);
    }
  }

  if (!IsHost() && now_ >= nextAsk_) {
    std::vector<u8> ask;
    net::Writer w(ask);
    w.U8(kAsk);
    w.U64(Micro(now_));
    session_.Send(HostId(), ask, Delivery::Latest);
    nextAsk_ = now_ + (answers_.size() < kAnswersKept ? kAskEvery : kAskLaterEvery);
  }
  TellConnections();
  if (IsHost() && stage_ == Stage::Loading) {
    const bool all = std::all_of(members_.begin(), members_.end(), [this](const PartyMember& m) { return !m.races || !m.here || m.loaded || session_.QuietFor(m.id) > kStillLoads; });
    const PartyMember* me = Find(Me());
    if ((!me || me->loaded || !me->races) && (all || now_ >= loadBy_)) {
      const double at = HostNow() + kBeforeGo + waits_;
      std::vector<u8> go;
      net::Writer w(go);
      w.U8(kGo);
      w.U32(round_);
      w.U64(Micro(at));
      session_.Send(net::kEveryone, go, Delivery::Reliable);
      Go(at);
    }
  }
}

void Party::Handle(const net::SessionEvent& event) {
  using Kind = net::SessionEvent::Kind;
  switch (event.kind) {
    case Kind::Connected: SendMine(net::kEveryone); break;
    case Kind::PlayerJoined:
      if (IsHost()) {
        SendEvent(event.player);
        if (RaceOn()) SendRound(event.player);  // without them: for the next one
      }
      SendMine(event.player);
      break;
    case Kind::PlayerLeft: break;  // Update finds out
    case Kind::HostChanged: HostChanged(); break;
    case Kind::Message: HandleMessage(event.player, event.data); break;
    case Kind::Closed:
      stage_ = Stage::Closed;
      why_ = event.reason;
      break;
  }
}

void Party::HandleMessage(net::PlayerId from, std::span<const u8> data) {
  net::Reader r(data);
  const u8 what = r.U8();
  const bool fromHost = from == HostId();
  // Somebody's word can come before Update has listed them.
  if (!Get(from) && !Hidden(from)) {
    for (const net::SessionPlayer& p : session_.Players()) {
      if (p.id == from) members_.push_back({.id = p.id, .name = p.name});
    }
  }
  PartyMember* who = Get(from);
  if (!who && !fromHost) return;  // a room only says what a host does
  switch (what) {
    case kEvent: {
      PartyEvent event;
      event.playId = r.Text();
      event.courseId = r.Text();
      event.choices = r.Text();
      event.kind = static_cast<EventKind>(r.U8());
      event.opponents = r.U8();
      event.mirrored = r.U8() != 0;
      PartyRoom room{.most = r.U8(), .open = r.U8() != 0, .toFinish = r.U16()};
      room.nextCourse = static_cast<NextPick>(r.U8()), room.nextPlay = static_cast<NextPick>(r.U8()), room.chat = r.U8() != 0;
      const bool passes = r.U8() != 0;
      room.name = r.Text();
      const net::PlayerId winner = r.U8();
      const u32 turn = r.U32();
      room.server = r.U8() != 0;
      const u64 begins = r.U64();
      u32 heeded = 0;
      if (!r.AtEnd()) room.keeper = r.U8(), room.listed = static_cast<Listed>(r.U8()), heeded = r.U32();  // rooms of 0.0.3 don't say
      if (!fromHost || !r.Ok() || event.kind >= EventKind::Count || event.opponents > kMostComputers || event.choices.size() > kLongestChoices || event.playId.size() > kLongestId || event.courseId.size() > kLongestId) return;
      if (event != event_) {
        for (PartyMember& m : members_) m.ready = m.ready && m.id == from;
        ready_ = false;
      }
      event_ = std::move(event);
      room_ = Allowed(std::move(room));
      chatPasses_ = passes;
      winner_ = winner;
      begins_ = begins ? std::optional(Seconds(begins)) : std::nullopt;
      if (wished_ == heeded) wished_.reset();
      SetTurn(turn);
      break;
    }
    case kMine: {
      if (!who) return;
      std::string character = r.Text(), outfit = r.Text();
      const u8 flags = r.U8();
      const u32 turn = r.U32();
      PartyPick pick{.playId = r.Text(), .courseId = r.Text(), .kind = static_cast<EventKind>(r.U8())};
      std::vector<std::string> plays;
      for (int count = r.U8(); count > 0 && plays.size() <= kMostPlays; --count) plays.push_back(r.Text());
      if (plays.size() > kMostPlays || std::any_of(plays.begin(), plays.end(), [](const std::string& p) { return p.size() > kLongestId; })) return;
      if (!r.Ok() || character.size() > kLongestId || !ValidOutfit(outfit) || pick.playId.size() > kLongestId || pick.courseId.size() > kLongestId || pick.kind >= EventKind::Count) return;
      who->pick = turn == turn_ ? std::move(pick) : PartyPick{};
      who->plays = std::move(plays);
      who->characterId = std::move(character);
      if (outfit != who->outfit) who->shown = outfit;
      who->outfit = std::move(outfit);
      who->ready = (flags & 1) != 0;
      who->canPlay = (flags & 2) != 0;
      break;
    }
    case kAsk: {
      const u64 theirs = r.U64();
      if (!IsHost() || !r.Ok()) return;
      std::vector<u8> answer;
      net::Writer w(answer);
      w.U8(kAnswer);
      w.U64(theirs);
      w.U64(Micro(HostNow()));
      session_.Send(from, answer, Delivery::Reliable);
      break;
    }
    case kAnswer: {
      const double asked = Seconds(r.U64()), host = Seconds(r.U64()), took = now_ - asked;
      if (!fromHost || !r.Ok() || took < 0.0 || took > 5.0) return;
      answers_.push_back({took, host + took * 0.5 - now_});
      if (answers_.size() > kAnswersKept) answers_.erase(answers_.begin());
      // The answer that took least is the surest. The clock goes over to it gradually (Update): a race is stepped by it.
      wantedOffset_ = std::min_element(answers_.begin(), answers_.end(), [](const Answer& a, const Answer& b) { return a.took < b.took; })->offset;
      if (answers_.size() == 1 || std::abs(wantedOffset_ - offset_) > kClockJumps) offset_ = wantedOffset_;
      break;
    }
    case kBegin: {
      const u32 round = r.U32(), seed = r.U32();
      std::vector<net::PlayerId> ids;
      for (int count = r.U8(); count > 0; --count) ids.push_back(r.U8());
      const net::PlayerId by = r.U8();
      std::vector<std::string> computers;
      for (int count = r.U8(); count > 0 && computers.size() <= kMostComputers; --count) computers.push_back(r.Text());
      PartyVote vote;
      for (PartyVote::Count* c : {&vote.plays, &vote.courses}) {
        for (int count = r.U8(); count > 0 && c->choices.size() <= kMostPlayers; --count) {
          PartyVote::Choice choice{.id = r.Text()};
          choice.kind = static_cast<EventKind>(r.U8());
          choice.votes = r.U8();
          c->choices.push_back(std::move(choice));
        }
        c->won = r.U8();
        if (!r.Ok() || c->choices.size() > kMostPlayers || (!c->choices.empty() && !c->Won()) ||
            std::any_of(c->choices.begin(), c->choices.end(), [](const PartyVote::Choice& o) { return o.id.empty() || o.id.size() > kLongestId || o.kind >= EventKind::Count; })) return;
      }
      if (!fromHost || !r.Ok() || computers.size() > kMostComputers ||
          std::any_of(computers.begin(), computers.end(), [](const std::string& c) { return c.size() > kLongestId; })) return;
      vote_ = std::move(vote);
      BeginRound(round, seed, ids, by, computers);
      break;
    }
    case kLoaded: {
      const u32 round = r.U32();
      const double waits = static_cast<double>(r.U32()) / 1000.0;
      if (!IsHost() || !who || !r.Ok() || round != round_) return;
      if (stage_ == Stage::Racing && startsAt_) {  // the host before said when it goes, but they never heard
        std::vector<u8> go;
        net::Writer w(go);
        w.U8(kGo);
        w.U32(round_);
        w.U64(Micro(*startsAt_));
        session_.Send(from, go, Delivery::Reliable);
        // And who is through already, which was said before they came.
        for (const PartyMember& m : members_) {
          if (!m.races || !m.time) continue;
          std::vector<u8> out;
          net::Writer d(out);
          d.U8(kDone);
          d.U32(round_);
          d.U8(m.id);
          d.U32(static_cast<u32>(std::lround(*m.time * 1000.0)));
          d.U32(m.points);
          session_.Send(from, out, Delivery::Reliable);
        }
      }
      if (stage_ != Stage::Loading) return;
      who->loaded = true;
      waits_ = std::max(waits_, std::min(waits, kLongestWait));
      break;
    }
    case kGo: {
      const u32 round = r.U32();
      const double at = Seconds(r.U64());
      if (!fromHost || !r.Ok() || round != round_ || startsAt_ || (stage_ != Stage::Loading && !looksOn_)) return;
      // Who looks on may hear of a start that was long ago.
      if (at - HostNow() > kLongestWait * 2.0 + net::Session::kSilenceTimeout || (!looksOn_ && HostNow() - at > kLongestWait * 2.0 + net::Session::kSilenceTimeout)) return;
      Go(at);
      break;
    }
    case kRider: {
      const u32 round = r.U32();
      const net::PlayerId whose = r.U8();
      const double clock = static_cast<double>(static_cast<i32>(r.U32())) / 1000.0;
      const float left = r.F32();
      const u32 points = r.U32();
      const std::optional<double> now = Clock();
      if (whose != from && (from != computersBy_ || !IsComputer(whose))) return;
      PartyMember* about = Get(whose);
      if (!r.Ok() || round != round_ || !about || !about->races || !about->here || from == Me() || !now || !riders_[whose].Add(clock, *now, data.subspan(kRiderHeader))) return;
      Hear({.kind = Tape::Heard::Kind::Word, .who = whose, .clock = clock, .now = *now, .left = left, .points = points, .data = {data.begin() + kRiderHeader, data.end()}});
      if (const auto place = riders_[whose].LastPlace(); place && IsHost()) places_[whose] = *place;
      if (std::isfinite(left) && !about->time) about->left = std::max(left, 0.0f);
      if (!about->time) about->points = points;
      break;
    }
    case kConnections: {
      if (!fromHost) return;
      while (r.Ok() && !r.AtEnd()) {
        const net::PlayerId id = r.U8();
        const u16 ms = r.U16();
        const float loss = static_cast<float>(r.U8()) / 255.0f;
        const bool lost = r.U8() != 0;
        if (PartyMember* m = Get(id); r.Ok() && m && !m->computer) NoteConnection(*m, ms == 0xFFFF ? -1.0f : static_cast<float>(ms) / 1000.0f, loss, id == from ? m->signal == Signal::Lost : lost && id != Me());
      }
      break;
    }
    case kSlots:
      if (!fromHost) return;
      while (r.Ok() && !r.AtEnd()) {
        const net::PlayerId id = r.U8();
        const u8 slot = r.U8();
        if (PartyMember* m = Get(id); r.Ok() && m && !m->computer) m->slot = slot;
      }
      break;
    case kLinks: {
      const u32 round = r.U32();
      const net::PlayerId whose = r.U8();
      const PartyMember* about = Find(whose);
      if (!r.Ok() || round != round_ || (whose != from && (from != computersBy_ || !IsComputer(whose))) || !about || !about->races || from == Me()) return;
      if (riders_[whose].AddLinks(data.subspan(1 + 4 + 1))) Hear({.kind = Tape::Heard::Kind::Links, .who = whose, .data = {data.begin() + 6, data.end()}});
      break;
    }
    case kDone: {
      const u32 round = r.U32();
      const net::PlayerId whose = r.U8();
      const double time = static_cast<double>(r.U32()) / 1000.0;
      const u32 points = r.U32();
      if (whose != from && (from != computersBy_ || !IsComputer(whose)) && !(fromHost && looksOn_)) return;
      PartyMember* about = Get(whose);
      if (!r.Ok() || round != round_ || !about || !about->races || about->time) return;
      about->time = time;
      about->points = points;
      about->left = 0.0f;
      Hear({.kind = Tape::Heard::Kind::Done, .who = whose, .clock = time, .points = points});
      break;
    }
    case kBlow: {
      const u32 round = r.U32();
      const net::PlayerId by = r.U8(), to = r.U8();
      const PartyMember* hitter = Find(by);
      if (!r.Ok() || round != round_ || !hitter || !hitter->races || !hitter->here || !Racing() || from == Me()) return;
      if (by != from && (from != computersBy_ || !IsComputer(by))) return;
      if (to != Me() && (!MovesComputers() || !IsComputer(to))) return;
      const std::span<const u8> blow = data.subspan(1 + 4 + 2);
      if (blow.size() > kLongestBlow || blows_.size() >= kMostBlows) return;
      blows_.push_back({by, to, {blow.begin(), blow.end()}});
      Hear({.kind = Tape::Heard::Kind::Blow, .who = by, .to = to, .data = {blow.begin(), blow.end()}});
      break;
    }
    case kOut: {
      if (const u32 round = r.U32(); !r.Ok() || round != round_) return;
      if (who) {
        Leaves(*who);
        riders_.erase(from);
        if (who->races) Hear({.kind = Tape::Heard::Kind::Out, .who = from});
      }
      if (fromHost) stage_ = Stage::Lobby, over_ = true;
      break;
    }
    case kMover: {
      const u32 round = r.U32();
      const net::PlayerId whose = r.U8();
      if (!fromHost || !r.Ok() || round != round_) return;
      if (whose == net::kNobody) ComputersOut();
      else if (!IsComputer(whose)) computersBy_ = whose;
      break;
    }
    case kComputers: {
      Offers offers;
      while (r.Ok() && !r.AtEnd()) {
        std::string play = r.Text();
        std::vector<std::string> characters;
        for (int count = r.U8(); count > 0 && r.Ok(); --count) characters.push_back(r.Text());
        if (play.size() > kLongestId || characters.size() > kMostComputers || offers.size() >= kMostOffers ||
            std::any_of(characters.begin(), characters.end(), [](const std::string& c) { return c.empty() || c.size() > kLongestId; })) return;
        offers[std::move(play)] = std::move(characters);
      }
      if (r.Ok() && IsHost() && room_.server && who) offered_[from] = std::move(offers);
      break;
    }
    case kWish: {
      const u32 number = r.U32();
      const u8 which = r.U8();
      RoomWish wish;
      if (which & 1) {
        PartyEvent& e = wish.event.emplace();
        e.playId = r.Text(), e.courseId = r.Text(), e.choices = r.Text();
        e.kind = static_cast<EventKind>(r.U8()), e.mirrored = r.U8() != 0;
        if (e.kind >= EventKind::Count || e.playId.size() > kLongestId || e.courseId.size() > kLongestId || e.choices.size() > kLongestChoices) return;
      }
      if (which & 2) {
        PartyRoom& room = wish.room.emplace();
        room.most = r.U8(), room.open = r.U8() != 0, room.toFinish = r.U16(), room.nextCourse = static_cast<NextPick>(r.U8()), room.nextPlay = static_cast<NextPick>(r.U8()), room.chat = r.U8() != 0, room.listed = static_cast<Listed>(r.U8());
        room = Allowed(std::move(room));
      }
      if (!r.Ok() || !IsHost() || !room_.server || !who || from != room_.keeper) return;
      wish_ = std::move(wish), wished_ = number;
      break;
    }
    case kLimit: {
      const u32 round = r.U32(), ms = r.U32();
      if (!r.Ok() || round != round_ || !IsHost() || !room_.server || !who || !who->races) return;
      // The longest that anybody still in it said: nobody can cut the others' race short.
      limits_[from] = std::min(ms / 1000.0, kLongestLimit);
      limit_.reset();
      for (const auto& [id, limit] : limits_) {
        if (const PartyMember* m = Find(id); m && m->here && (!limit_ || limit > *limit_)) limit_ = limit;
      }
      break;
    }
    case kWatch: {
      const u32 round = r.U32();
      const net::PlayerId whom = r.U8();
      if (!r.Ok() || round != round_ || !who) return;
      if (!who->races || !who->here) {  // they look on, and missed what is only said once
        if (whom == net::kNobody) lookers_.erase(from);
        else if (lookers_.insert(from).second) {
          for (auto& [id, teller] : tellers_) teller.Again();
          for (const PartyMember& m : members_) {
            if (m.time && (m.id == Me() || (m.computer && MovesComputers()))) SendDone(m);
          }
        }
      }
      if (!IsHost()) return;
      watches_[from] = whom;
      hears_.erase(from);
      break;
    }
    case kChat: {
      const std::string text = r.Text();
      if (!who || !r.Ok() || text.size() > kChatMaxBytes || Hidden(Me()) || !room_.chat || !chatPasses_) return;  // a room only passes it on
      if (onlyRead_.contains(who->slot)) return;
      std::vector<double>& lately = said_[from];
      std::erase_if(lately, [&](double at) { return now_ - at > kSaidWhile; });
      if (lately.size() >= kMostHeard) return;
      lately.push_back(now_);
      AddLine(from, who->name, FilterChat(text));
      break;
    }
    case kNote:
      if (notes_.size() < kMostNotes) notes_.push_back({from, {data.begin() + 1, data.end()}});
      break;
    default: break;  // from a newer version
  }
}

void Party::SetGoesOn(bool on) {
  if (std::exchange(goesOn_, on) != on) session_.SetGoesOn(on);
}

// Another machine is the host, or this one, for whom it comes again with each of those who follow. The race goes on by the same
// clock. What was on its way to the host before is gone: everybody says again what there is to say of themselves.
void Party::HostChanged() {
  const bool first = !IsHost() || !wasHost_;
  wasHost_ = IsHost();
  room_.server = false;  // a player
  chatPasses_ = true;
  begins_.reset();
  if (first) {
    for (PartyMember& m : members_) m.ping = -1.0f, m.loss = 0.0f;  // those were to the one before
    answers_.clear();
    wantedOffset_ = offset_;
    nextAsk_ = now_;
    loadBy_ = now_ + kLongestLoad;
    const PartyMember* host = Find(HostId());
    withoutHost_ = !host || !host->races || !host->here;
    news_.push_back({News::Kind::NewHost, HostId(), host ? host->name : std::string()});
  }
  SendMine(net::kEveryone);
  if (IsHost()) {
    session_.SetRoom(room_.most, room_.open);
    SendEvent(net::kEveryone);
    PassComputersOn();
    if (RaceOn() && std::any_of(members_.begin(), members_.end(), [](const PartyMember& m) { return m.computer; })) SendMover();  // who followed only now didn't hear of it
  }
  for (auto& [id, teller] : tellers_) teller.Again();
  const PartyMember* me = Find(Me());
  if (!me || !me->races) return;
  if (!IsHost() && me->here && me->loaded && stage_ == Stage::Loading) SendLoaded();
  if (me->time) SendDone(*me);
  if (!me->here) {
    std::vector<u8> out;
    net::Writer w(out);
    w.U8(kOut);
    w.U32(round_);
    if (!IsHost()) session_.Send(net::kEveryone, out, Delivery::Reliable);
  }
}

void Party::NoteConnection(PartyMember& m, float ping, float loss, bool lost) {
  constexpr float kPoorPing = 0.2f, kBadPing = 0.35f, kPoorLoss = 0.05f, kBadLoss = 0.15f;
  m.ping = ping, m.loss = loss;
  const Signal now = lost ? Signal::Lost : ping > kBadPing || loss > kBadLoss ? Signal::Bad : ping > kPoorPing || loss > kPoorLoss ? Signal::Poor : Signal::Good;
  const Signal before = std::exchange(m.signal, now);
  if (now == before) return;
  constexpr const char* kNames[] = {"good", "poor", "bad", "lost"};
  log::Info("SSX Online: {}'s connection is {}: {:.0f} ms there and back, {:.0f} % lost", m.name, kNames[static_cast<size_t>(now)], ping * 1000.0f, loss * 100.0f);
  if (now == Signal::Lost) news_.push_back({News::Kind::Lost, m.id, m.name});
  if (before == Signal::Lost && m.id != Me()) news_.push_back({News::Kind::Back, m.id, m.name});
}

// How everybody's connection is: the host knows and tells the others, who see for themselves how theirs to it is.
void Party::TellConnections() {
  constexpr double kTellEvery = 1.0, kLogEvery = 30.0;
  if (now_ < nextTell_) return;
  nextTell_ = now_ + kTellEvery;
  const auto lost = [this](net::PlayerId id) { return session_.QuietFor(id) > (stage_ == Stage::Loading ? kStillLoads : net::Session::kQuietAfter); };
  if (IsHost()) {
    std::vector<u8> out;
    net::Writer w(out);
    w.U8(kConnections);
    for (PartyMember& m : members_) {
      const bool mine = m.id == Me();
      if (m.computer || (mine && !serverPing_)) continue;
      const std::optional<double> ping = mine ? serverPing_ : session_.RoundTrip(m.id);
      NoteConnection(m, ping ? static_cast<float>(*ping) : -1.0f, mine ? 0.0f : session_.Loss(m.id), !mine && lost(m.id));
      w.U8(m.id);
      w.U16(ping ? static_cast<u16>(std::clamp(*ping * 1000.0, 0.0, 65534.0)) : u16{0xFFFF});
      w.U8(static_cast<u8>(m.loss * 255.0f + 0.5f));
      w.U8(m.signal == Signal::Lost ? 1 : 0);
    }
    if (out.size() > 1) session_.Send(net::kEveryone, out, Delivery::Latest);
    // Never anything of an address elsewhere, which is the host's to know alone.
    std::vector<u8> slots{kSlots};
    for (PartyMember& m : members_) {
      const std::optional<platform::NetAddress> at = m.computer || m.id == Me() ? std::nullopt : session_.AddressOf(m.id);
      const std::optional<u8> slot = at ? net::RelaySlot(*at) : std::nullopt;
      if (slot) m.slot = *slot, slots.push_back(m.id), slots.push_back(*slot);
    }
    if (slots.size() > 1 && slots != toldSlots_) session_.Send(net::kEveryone, slots, Delivery::Reliable), toldSlots_ = std::move(slots);
  } else if (PartyMember* host = Get(HostId())) {
    NoteConnection(*host, host->ping, host->loss, lost(HostId()));
  } else if (PartyMember* me = Get(Me()); me && lost(HostId())) {
    me->signal = Signal::Lost;  // to the room, which says when it is back
  }
  if (now_ < nextLog_ || stage_ != Stage::Racing) return;
  nextLog_ = now_ + kLogEvery;
  for (const PartyMember& m : members_) {
    if (!m.computer && m.id != HostId() && m.ping >= 0.0f) log::Info("SSX Online: {}: {:.0f} ms there and back, {:.0f} % lost", m.name, m.ping * 1000.0f, m.loss * 100.0f);
  }
}

void Party::SendEvent(net::PlayerId to) {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kEvent);
  w.Text(event_.playId);
  w.Text(event_.courseId);
  w.Text(event_.choices);
  w.U8(static_cast<u8>(event_.kind));
  w.U8(event_.opponents);
  w.U8(event_.mirrored ? 1 : 0);
  w.U8(room_.most);
  w.U8(room_.open ? 1 : 0);
  w.U16(room_.toFinish);
  w.U8(static_cast<u8>(room_.nextCourse));
  w.U8(static_cast<u8>(room_.nextPlay));
  w.U8(room_.chat ? 1 : 0);
  w.U8(chatPasses_ ? 1 : 0);
  w.Text(room_.name);
  w.U8(winner_);
  w.U32(turn_);
  w.U8(room_.server ? 1 : 0);
  w.U64(begins_ ? std::max<u64>(Micro(*begins_), 1) : 0);
  w.U8(room_.keeper);
  w.U8(static_cast<u8>(room_.listed));
  w.U32(heeded_);
  session_.Send(to, out, Delivery::Reliable);
}

void Party::Wish(RoomWish wish) {
  if (!Keeps()) return;
  if (wish.event) wish_.event = std::move(wish.event);
  if (wish.room) wish_.room = std::move(wish.room);
  SendWish();
}

// One at a time: what changes meanwhile goes with the next.
void Party::SendWish() {
  if (IsHost()) return;
  if (!Keeps()) wish_ = {}, wished_.reset();
  if (wished_ || (!wish_.event && !wish_.room) || session_.GetState() != net::Session::State::Open) return;
  // Not from 1 on: the room may remember one of this player's from before they came back.
  if (wishes_ == 0) wishes_ = std::random_device{}() | 1u;
  wished_ = ++wishes_;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kWish);
  w.U32(*wished_);
  w.U8(static_cast<u8>((wish_.event ? 1 : 0) | (wish_.room ? 2 : 0)));
  if (wish_.event) {
    w.Text(wish_.event->playId);
    w.Text(wish_.event->courseId);
    w.Text(wish_.event->choices);
    w.U8(static_cast<u8>(wish_.event->kind));
    w.U8(wish_.event->mirrored ? 1 : 0);
  }
  if (wish_.room) {
    w.U8(wish_.room->most);
    w.U8(wish_.room->open ? 1 : 0);
    w.U16(wish_.room->toFinish);
    w.U8(static_cast<u8>(wish_.room->nextCourse));
    w.U8(static_cast<u8>(wish_.room->nextPlay));
    w.U8(wish_.room->chat ? 1 : 0);
    w.U8(static_cast<u8>(wish_.room->listed));
  }
  wish_ = {};
  session_.Send(HostId(), out, Delivery::Reliable);
}

void Party::WishDone() {
  if (!IsHost() || !wished_) return;
  heeded_ = *wished_;
  wish_ = {}, wished_.reset();
  SendEvent(net::kEveryone);
}

void Party::SetStartsIn(std::optional<double> seconds) {
  constexpr double kSame = 0.2;  // seconds
  if (!IsHost() || (!seconds && !begins_) || (seconds && begins_ && std::abs(HostNow() + *seconds - *begins_) < kSame)) return;
  begins_ = seconds ? std::optional(HostNow() + *seconds) : std::nullopt;
  SendEvent(net::kEveryone);
}

// Who moved the computer riders isn't in the race any more: somebody else who is does it from now on. The host itself if it rides,
// as the race lasts no longer than that; else who still rides, before those who are through and may be off at any moment, and of
// those whoever has the best line.
void Party::PassComputersOn() {
  if (!IsHost() || computersBy_ == net::kNobody || (stage_ != Stage::Loading && stage_ != Stage::Racing)) return;
  const auto rides = [](const PartyMember* m) { return m && m->races && m->here; };
  if (rides(Find(computersBy_)) || std::none_of(members_.begin(), members_.end(), [](const PartyMember& m) { return m.computer && m.here && !m.time; })) return;
  const PartyMember* to = nullptr;
  const auto cost = [this](const PartyMember& m) { return m.id == Me() ? -1.0f : (m.time ? 1000.0f : 0.0f) + (m.ping < 0.0f ? 1.0f : m.ping) + m.loss; };
  for (const PartyMember& m : members_) {
    if (!m.computer && rides(&m) && (m.id == Me() || m.signal != Signal::Lost) && (!to || cost(m) < cost(*to))) to = &m;
  }
  const net::PlayerId whose = to ? to->id : net::kNobody;
  log::Info("SSX Online: the computer riders' player is gone; {}", to ? to->name + " takes them over" : "nobody is left to take them over");
  if (to) computersBy_ = whose;
  else ComputersOut();
  SendMover();
}

void Party::SendMover() {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kMover);
  w.U32(round_);
  w.U8(computersBy_);
  session_.Send(net::kEveryone, out, Delivery::Reliable);
}

// Nobody moves them any more. Those who got to the finish stay as they are.
void Party::ComputersOut() {
  computersBy_ = net::kNobody;
  for (PartyMember& m : members_) {
    if (m.computer && !m.time && m.here) Leaves(m), riders_.erase(m.id), Hear({.kind = Tape::Heard::Kind::Out, .who = m.id});
  }
}

void Party::OfferComputers(Offers offers) {
  if (offers != myOffers_) myOffers_ = std::move(offers), offersTold_ = false;
  if (offersTold_ || IsHost() || plays_ || !room_.server || session_.GetState() != net::Session::State::Open) return;
  offersTold_ = true;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kComputers);
  for (const auto& [play, characters] : myOffers_) {
    w.Text(play);
    w.U8(static_cast<u8>(std::min(characters.size(), kMostComputers)));
    for (size_t i = 0; i < std::min(characters.size(), kMostComputers); ++i) w.Text(characters[i]);
  }
  if (out.size() <= net::kMaxMessage) session_.Send(HostId(), out, Delivery::Reliable);
  else log::Warn("SSX Online: too many computer riders to tell the room of");
}

std::vector<std::string> Party::Offered(net::PlayerId by, const std::string& playId) const {
  const auto from = offered_.find(by);
  if (from == offered_.end() || !Find(by)) return {};
  const auto of = from->second.find(playId);
  return of == from->second.end() ? std::vector<std::string>{} : of->second;
}

void Party::SetTimeLimit(std::optional<double> seconds) {
  if (seconds == limit_) return;
  limit_ = seconds;
  if (!room_.server || IsHost() || plays_ || !Racing() || !limit_) return;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kLimit);
  w.U32(round_);
  w.U32(static_cast<u32>(std::clamp(*limit_, 0.0, kLongestLimit) * 1000.0));
  session_.Send(HostId(), out, Delivery::Reliable);
}

void Party::SendMine(net::PlayerId to) {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kMine);
  w.Text(myCharacter_);
  w.Text(myOutfit_);
  w.U8(static_cast<u8>((ready_ ? 1 : 0) | (canPlay_ ? 2 : 0)));
  w.U32(turn_);
  w.Text(myPick_.playId);
  w.Text(myPick_.courseId);
  w.U8(static_cast<u8>(myPick_.kind));
  w.U8(static_cast<u8>(myPlays_.size()));
  for (const std::string& p : myPlays_) w.Text(p);
  session_.Send(to, out, Delivery::Reliable);
}

void Party::SetEvent(const PartyEvent& event) {
  if (!IsHost() || event == event_) return;
  event_ = event;
  for (PartyMember& m : members_) m.ready = m.ready && m.id == Me();
  SendEvent(net::kEveryone);
}

void Party::SetRoom(PartyRoom room) {
  room = Allowed(std::move(room));
  if (!IsHost() || room == room_) return;
  if (room.keeper != room_.keeper) wish_ = {}, wished_.reset();
  room_ = room;
  session_.SetRoom(room_.most + (room_.server ? 1 : 0), room_.open);
  SendEvent(net::kEveryone);
}

void Party::SetChatPasses(bool on) {
  if (IsHost() && std::exchange(chatPasses_, on) != on) SendEvent(net::kEveryone);
}

void Party::SetMine(const std::string& characterId, const std::string& outfit, bool ready, bool canPlay) {
  if (characterId == myCharacter_ && outfit == myOutfit_ && ready == ready_ && canPlay == canPlay_) return;
  myCharacter_ = characterId;
  myOutfit_ = ValidOutfit(outfit) ? outfit : std::string();
  ready_ = ready;
  canPlay_ = canPlay;
  if (PartyMember* me = Get(Me())) me->characterId = characterId, me->outfit = me->shown = myOutfit_, me->ready = ready, me->canPlay = canPlay;
  if (session_.GetState() == net::Session::State::Open) SendMine(net::kEveryone);
}

void Party::SetPlays(std::vector<std::string> plays) {
  std::erase_if(plays, [](const std::string& p) { return p.size() > kLongestId; });
  plays.resize(std::min(plays.size(), kMostPlays));
  if (plays == myPlays_) return;
  myPlays_ = std::move(plays);
  if (PartyMember* me = Get(Me())) me->plays = myPlays_;
  if (session_.GetState() == net::Session::State::Open) SendMine(net::kEveryone);
}

void Party::SetTurn(u32 turn) {
  if (std::exchange(turn_, turn) == turn) return;
  myPick_ = {};
  for (PartyMember& m : members_) m.pick = {};
}

void Party::SetPick(u32 turn, const PartyPick& pick) {
  if (turn != turn_ || pick == myPick_) return;
  myPick_ = pick;
  if (PartyMember* me = Get(Me())) me->pick = pick;
  if (session_.GetState() == net::Session::State::Open) SendMine(net::kEveryone);
}

net::PlayerId Party::Picker(NextPick next) const {
  if (next == NextPick::Vote || next == NextPick::VoteRandom) return net::kNobody;
  return next == NextPick::Winner && Find(winner_) ? winner_ : HostId();
}

bool Party::EverybodyHas(std::string_view playId) const {
  return std::all_of(members_.begin(), members_.end(), [&](const PartyMember& m) { return m.computer || m.signal == Signal::Lost || m.plays.empty() || std::find(m.plays.begin(), m.plays.end(), playId) != m.plays.end(); });
}

PartyVote Party::CountVotes(const std::function<bool(const PartyPick&)>& has, u32 chance) const {
  std::mt19937 rng(chance);
  const auto count = [&](std::string PartyPick::*of) {
    PartyVote::Count c;
    const bool course = of == &PartyPick::courseId;
    int most = 0, all = 0;
    for (const PartyMember& m : members_) {
      const std::string& id = m.pick.*of;
      if (m.computer || id.empty()) continue;
      const bool any = id == kAnyPick || (course && AnyCourse(id));
      if (id != kAnyPick && (!EverybodyHas(course ? std::string_view(ContentGame(id)) : std::string_view(id)) || (course && !any && !has(m.pick)))) continue;
      const EventKind kind = course && !any ? m.pick.kind : EventKind::Race;
      auto at = std::find_if(c.choices.begin(), c.choices.end(), [&](const PartyVote::Choice& o) { return o.id == id && o.kind == kind; });
      if (at == c.choices.end()) at = c.choices.insert(at, {id, kind, 0});
      most = std::max<int>(most, ++at->votes);
      ++all;
    }
    const auto leads = [&](const PartyVote::Choice& o) { return o.votes == most; };
    const u32 draw = rng();
    if ((course ? room_.nextCourse : room_.nextPlay) == NextPick::Vote && std::count_if(c.choices.begin(), c.choices.end(), leads) == 1) {
      c.won = static_cast<u8>(std::find_if(c.choices.begin(), c.choices.end(), leads) - c.choices.begin());
    } else if (all > 0) {
      for (int lot = static_cast<int>(draw % static_cast<u32>(all)); lot >= c.choices[c.won].votes; ++c.won) lot -= c.choices[c.won].votes;
    }
    // Everybody is told of it in one message, which a big party's votes might not fit into.
    for (constexpr size_t kMostTold = 24; c.choices.size() > kMostTold;) {
      const size_t last = c.choices.size() - 1, out = c.won == last ? last - 1 : last;
      c.choices.erase(c.choices.begin() + static_cast<std::ptrdiff_t>(out));
      if (c.won > out) --c.won;
    }
    return c;
  };
  PartyVote vote;
  if (room_.VotesPlay()) vote.plays = count(&PartyPick::playId);
  if (room_.VotesCourse()) vote.courses = count(&PartyPick::courseId);
  return vote;
}

// Whether word of a rider goes out to this player now. Everybody hears every time of the few who are closest to them, or to whom
// they look at, and of the others now and then: they are far away, and how they go on is guessed well (RemoteRider). Else what
// the host sends would grow with the square of the players.
bool Party::Goes(net::PlayerId to, std::span<const u8> data) {
  constexpr size_t kClosest = 5;
  const u32 farEvery = places_.size() > 16 ? 8 : 4;
  constexpr double kLook = 0.25;  // seconds until it is looked again who is close
  if (data.size() < kRiderHeader || data[0] != kRider || places_.size() <= kClosest + 1) return true;
  const net::PlayerId whose = data[1 + 4];
  Hears& hears = hears_[to];
  if (now_ >= hears.until) {
    hears.until = now_ + kLook;
    hears.near.clear();
    const auto watched = watches_.find(to);
    const net::PlayerId from = watched != watches_.end() && places_.contains(watched->second) ? watched->second : to;
    const auto at = places_.find(from);
    std::vector<std::pair<float, net::PlayerId>> others;
    for (const auto& [id, place] : places_) {
      const PartyMember* m = Find(id);
      if (id != to && m && m->races && m->here) others.push_back({at != places_.end() ? Length(place - at->second) : 0.0f, id});
    }
    std::sort(others.begin(), others.end());
    for (size_t i = 0; i < std::min(others.size(), kClosest); ++i) hears.near.push_back(others[i].second);
  }
  return std::find(hears.near.begin(), hears.near.end(), whose) != hears.near.end() || hears.others[whose]++ % farEvery == 0;
}

void Party::Watch(net::PlayerId whom) {
  if (!Racing() && !looksOn_) return;
  if (IsHost() && !looksOn_) return;  // it hears everything anyway
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kWatch);
  w.U32(round_);
  w.U8(whom);
  session_.Send(looksOn_ ? net::kEveryone : HostId(), out, Delivery::Reliable);
}

bool Party::CanLookOn() const {
  return !plays_ && (stage_ == Stage::Lobby || stage_ == Stage::Loading || stage_ == Stage::Racing) && RaceOn() && !Racing();
}

void Party::LookOn() {
  if (looksOn_ || !CanLookOn()) return;
  looksOn_ = true;
  Watch(Me());  // nobody in particular yet
  if (!startsAt_ && !IsHost()) SendLoaded();  // to be told when it began
}

void Party::Show(net::PlayerId id, const std::string& outfit) {
  if (PartyMember* m = Get(id); m && ValidOutfit(outfit)) m->shown = outfit;
}

void Party::SendNote(net::PlayerId to, std::span<const u8> what) {
  if (what.size() > kLongestNote || session_.GetState() != net::Session::State::Open) return;
  std::vector<u8> out{kNote};
  out.insert(out.end(), what.begin(), what.end());
  session_.Send(to, out, Delivery::Reliable);
}

void Party::AddLine(net::PlayerId from, const std::string& name, std::string text) {
  if (text.empty()) return;
  if (chat_.size() >= kMostLines) chat_.erase(chat_.begin());
  chat_.push_back({from, name, std::move(text), ++lines_});
}

bool Party::CanSay() const {
  const auto mine = said_.find(Me());
  return room_.chat && chatPasses_ && session_.GetState() == net::Session::State::Open &&
         (mine == said_.end() || std::count_if(mine->second.begin(), mine->second.end(), [&](double at) { return now_ - at <= kSaidWhile; }) < static_cast<std::ptrdiff_t>(kMostSaid));
}

bool Party::Say(std::string_view said) {
  std::string text = FilterChat(said);
  const PartyMember* me = Find(Me());
  if (text.empty() || !me || !CanSay()) return false;
  std::vector<double>& lately = said_[Me()];
  std::erase_if(lately, [&](double at) { return now_ - at > kSaidWhile; });
  lately.push_back(now_);
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kChat);
  w.Text(text);
  session_.Send(net::kEveryone, out, Delivery::Reliable);
  AddLine(Me(), me->name, std::move(text));
  return true;
}

bool Party::CanStart(Who who) const {
  return IsHost() && stage_ != Stage::Closed && canPlay_ && !event_.courseId.empty() &&
         (who != Who::Everybody || std::all_of(members_.begin(), members_.end(), [&](const PartyMember& m) { return m.id == Me() || m.computer || m.signal == Signal::Lost || (m.ready && m.canPlay); })) &&
         !(withoutHost_ && RaceOn());
}

void Party::Start(Who who) { Start(who, event_, {}); }

void Party::Start(Who who, const PartyEvent& event, PartyVote vote, net::PlayerId computersBy) {
  if (!CanStart(who) || event.courseId.empty()) return;
  const bool again = who == Who::Ready && RaceOn();  // else they all went back to the lobby
  std::vector<net::PlayerId> ids;
  for (const PartyMember& m : members_) {
    // Without those who couldn't get ready for it, or can't play it: they are in the next one.
    if (!m.computer && (m.id == Me() || (m.signal != Signal::Lost && m.canPlay && (m.ready || who == Who::Able || (again && m.races && m.here))))) ids.push_back(m.id);
  }
  const net::PlayerId by = computersBy == net::kNobody ? HostId() : computersBy;
  std::vector<std::string> computers = by == HostId() || std::find(ids.begin(), ids.end(), by) != ids.end() ? computers_ : std::vector<std::string>{};
  computers.resize(std::min<size_t>(computers.size(), std::min<size_t>({event.opponents, kMostComputers, room_.most - std::min<size_t>(ids.size(), room_.most)})));
  std::erase_if(computers, [](const std::string& c) { return c.size() > kLongestId; });
  vote_ = std::move(vote);
  begins_.reset();
  if (event != event_) {  // before the round, which is of it
    event_ = event;
    for (PartyMember& m : members_) m.ready = m.ready && m.id == Me();  // as every machine does by itself, without a word, when it hears of it
    SendEvent(net::kEveryone);
  }
  BeginRound(round_ + 1, std::random_device{}(), ids, by, computers);
  SendRound(net::kEveryone);
  SetTurn(turn_ + 1);
  SendEvent(net::kEveryone);
}

void Party::SendRound(net::PlayerId to) {
  std::vector<net::PlayerId> ids;
  std::vector<const std::string*> computers;
  for (const PartyMember& m : members_) {
    if (m.computer) computers.push_back(&m.characterId);
    else if (m.races && m.here) ids.push_back(m.id);
  }
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kBegin);
  w.U32(round_);
  w.U32(seed_);
  w.U8(static_cast<u8>(ids.size()));
  w.Bytes(ids);
  w.U8(computersBy_);
  w.U8(static_cast<u8>(computers.size()));
  for (const std::string* c : computers) w.Text(*c);
  for (const PartyVote::Count* c : {&vote_.plays, &vote_.courses}) {
    w.U8(static_cast<u8>(c->choices.size()));
    for (const PartyVote::Choice& o : c->choices) w.Text(o.id), w.U8(static_cast<u8>(o.kind)), w.U8(o.votes);
    w.U8(c->won);
  }
  session_.Send(to, out, Delivery::Reliable);
}

bool Party::IsComputer(net::PlayerId id) const {
  const PartyMember* m = Find(id);
  return m && m->computer;
}

void Party::BeginRound(u32 round, u32 seed, const std::vector<net::PlayerId>& who, net::PlayerId by, const std::vector<std::string>& computers) {
  round_ = round;
  computersBy_ = by;
  seed_ = seed;
  stage_ = Stage::Loading;
  startsAt_.reset();
  waits_ = 0.0;
  loadBy_ = now_ + kLongestLoad;
  withoutHost_ = std::find(who.begin(), who.end(), HostId()) == who.end();
  over_ = false;
  limit_.reset();
  limits_.clear();
  tellers_.clear();
  riders_.clear();
  gone_.clear();
  blows_.clear();
  heard_.clear();
  keeps_ = true;
  places_.clear();
  watches_.clear();
  lookers_.clear();
  looksOn_ = false;
  hears_.clear();
  ListPlayers();  // who joins hears of the race before Update has listed those in it
  for (PartyMember& m : members_) {
    m.races = m.here = std::find(who.begin(), who.end(), m.id) != who.end();
    m.loaded = false;
    m.left = 0.0f;
    m.points = 0;
    m.time.reset();
    m.stood = false;
  }
  // Computer riders are there for this round alone, and loaded with who moves them.
  std::erase_if(members_, [](const PartyMember& m) { return m.computer; });
  for (size_t i = 0; i < computers.size() && i < kMostComputers; ++i) {
    members_.push_back({.id = static_cast<net::PlayerId>(kFirstComputer + i), .characterId = computers[i], .canPlay = true, .computer = true, .races = true, .here = true, .loaded = true});
  }
}

bool Party::RaceOn() const {
  if (over_) return false;
  if (withoutHost_) return std::any_of(members_.begin(), members_.end(), [](const PartyMember& m) { return !m.computer && m.races && m.here; });
  const PartyMember* host = Find(HostId());  // it lasts as long as the host is in it
  return host && host->races && host->here;
}

bool Party::Racing() const {
  const PartyMember* me = Find(Me());
  return (stage_ == Stage::Loading || stage_ == Stage::Racing) && me && me->races && me->here;
}

void Party::Loaded(double waits) {
  PartyMember* me = Get(Me());
  if (!me || me->loaded || stage_ != Stage::Loading) return;
  me->loaded = true;
  waits_ = std::max(waits_, waits);
  if (!IsHost()) SendLoaded();
}

void Party::SendLoaded() {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kLoaded);
  w.U32(round_);
  w.U32(static_cast<u32>(std::clamp(waits_, 0.0, kLongestWait) * 1000.0));
  session_.Send(HostId(), out, Delivery::Reliable);
}

void Party::Go(double at) {
  startsAt_ = at;
  stage_ = Stage::Racing;
}

std::optional<double> Party::Clock() const {
  if (plays_) return playsAt_;
  if (!startsAt_) return std::nullopt;
  return HostNow() - *startsAt_;
}

void Party::SendRider(const RiderState& rider, double clock, float left, net::PlayerId who) {
  if (who == net::kNobody) who = Me();
  else if (!MovesComputers() || !IsComputer(who)) return;
  RiderTeller& teller = tellers_[who];
  if (!Racing() || !teller.Due(rider, clock)) return;
  if (IsHost()) places_[who] = rider.board.offset;
  if (const BoneLinks* links = teller.NewLinks()) {
    std::vector<u8> told;
    net::Writer t(told);
    t.U8(kLinks);
    t.U32(round_);
    t.U8(who);
    WriteLinks(*links, told);
    session_.Send(net::kEveryone, told, Delivery::Reliable);
  }
  if (PartyMember* m = Get(who); m && !m->time) m->left = left, m->points = rider.points;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kRider);
  w.U32(round_);
  w.U8(who);
  w.U32(static_cast<u32>(static_cast<i32>(std::lround(clock * 1000.0))));
  w.F32(left);
  w.U32(rider.points);
  const bool watched = !lookers_.empty() || std::any_of(members_.begin(), members_.end(), [this](const PartyMember& m) { return m.races && (m.time || Out(m)); });
  teller.Write(rider, out, watched);
  if (watched && out.size() > net::kMaxMessage) {  // how they look goes before what their display says
    out.resize(kRiderHeader);
    teller.Write(rider, out, false);
  }
  if (out.size() > net::kMaxMessage) {  // a figure with too many bones for a packet: only where they are
    out.resize(kRiderHeader);
    RiderState plain = rider;
    plain.bones.clear();
    plain.shapes.clear();
    teller.Write(plain, out, watched);
  }
  session_.Send(net::kEveryone, out, Delivery::Latest);
}

const RiderState* Party::RiderOf(net::PlayerId id, const Ground* ground, std::optional<double> at, bool whole) {
  const auto it = riders_.find(id);
  const std::optional<double> clock = at ? at : Clock();
  return it == riders_.end() || !clock ? nullptr : it->second.At(*clock, ground, whole);
}

void Party::SendBlow(net::PlayerId to, std::span<const u8> what, net::PlayerId by) {
  if (by == net::kNobody) by = Me();
  else if (!MovesComputers() || !IsComputer(by)) return;
  const PartyMember* whom = Find(to);
  if (!Racing() || !whom || !whom->races || !whom->here || what.size() > kLongestBlow || (whom->computer && MovesComputers())) return;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kBlow);
  w.U32(round_);
  w.U8(by);
  w.U8(to);
  w.Bytes(what);
  session_.Send(whom->computer ? computersBy_ : to, out, Delivery::Reliable);
}

void Party::Finish(double time, u32 points, net::PlayerId who) {
  if (who == net::kNobody) who = Me();
  else if (!MovesComputers() || !IsComputer(who)) return;
  PartyMember* me = Get(who);
  if (!Racing() || !me || me->time) return;
  const u32 ms = static_cast<u32>(std::lround(std::max(time, 0.0) * 1000.0));
  me->time = ms / 1000.0;
  me->left = 0.0f;
  me->points = points;
  SendDone(*me);
}

void Party::SendDone(const PartyMember& of) {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kDone);
  w.U32(round_);
  w.U8(of.id);
  w.U32(static_cast<u32>(std::lround(*of.time * 1000.0)));
  w.U32(of.points);
  session_.Send(net::kEveryone, out, Delivery::Reliable);
}

void Party::LeaveRace() {
  if (looksOn_) {
    Watch(net::kNobody);
    looksOn_ = false;
    return;
  }
  if (stage_ != Stage::Loading && stage_ != Stage::Racing) return;
  if (PartyMember* me = Get(Me())) Leaves(*me);
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kOut);
  w.U32(round_);
  session_.Send(net::kEveryone, out, Delivery::Reliable);
  stage_ = Stage::Lobby;
  over_ = over_ || IsHost();
}

bool Party::AllDone() const {
  return std::all_of(members_.begin(), members_.end(), [&](const PartyMember& m) { return !m.races || !m.here || m.time || m.signal == Signal::Lost || Out(m); });
}

std::optional<double> Party::EndsAt() const {
  if (GoesByPoints(event_.kind) && limit_) return std::nullopt;
  std::optional<double> first;
  for (const PartyMember& m : members_) {
    if (m.races && m.time && (!first || *m.time < *first)) first = m.time;
  }
  for (const PartyMember& m : gone_) {
    if (m.time && (!first || *m.time < *first)) first = m.time;
  }
  return first ? std::optional(*first + room_.toFinish) : std::nullopt;
}

bool Party::Out(const PartyMember& m) const {
  const std::optional<double> ends = EndsAt(), now = Clock();
  return m.races && m.here && !m.time && now && ((ends && *now >= *ends) || (limit_ && *now >= *limit_));
}

std::vector<const PartyMember*> Party::Standings() const {
  std::vector<const PartyMember*> out;
  for (const PartyMember& m : members_) {
    if (m.races) out.push_back(&m);
  }
  for (const PartyMember& m : gone_) out.push_back(&m);
  const bool points = GoesByPoints(event_.kind);
  std::stable_sort(out.begin(), out.end(), [this, points](const PartyMember* a, const PartyMember* b) {
    if (points) {  // who left without a result is out of it, and before them come those who ran out of time, whatever they scored
      if (a->Counts() != b->Counts()) return a->Counts();
      const bool late = Out(*a) && !TimeUpCounts(event_.kind);
      if (late != (Out(*b) && !TimeUpCounts(event_.kind))) return !late;
      const i64 worth = WorthOf(event_.kind, a->points), other = WorthOf(event_.kind, b->points);
      if (worth != other || event_.kind == EventKind::Slopestyle) return worth > other;  // in a knockdown many have the same: then as a race
    }
    if (a->time.has_value() != b->time.has_value()) return a->time.has_value();
    if (a->time) return *a->time < *b->time;
    if (a->Counts() != b->Counts()) return a->Counts();
    return a->left < b->left;
  });
  return out;
}

}  // namespace ssx::online
