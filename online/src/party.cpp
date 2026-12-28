// What is sent between a party's machines. Every message starts with what it is (u8).
//   Event   host to all: the game (text), the course (text), the options (text), the kind (u8), computer riders (u8)
//   Mine    to all: the sender's character and outfit (texts), flags (u8)
//   Ask     to the host, may get lost: the sender's clock (u64, microseconds)
//   Answer  back: that clock, the host's (u64 each)
//   Begin   host to all: a round (u32), who is in it (u8 and ids), and the computer riders' characters (u8 and texts)
//   Loaded  to the host: the round (u32), how long the sender's game waits at the start (u32, ms)
//   Go      host to all: the round (u32), when its time is 0 on the host's clock (u64)
//   Rider   to all, may get lost: the round (u32), whose (u8), the race's time (i32, ms), metres left (f32), points (u32), then the
//           rider (rider_wire.h). Whose is the sender's own, or from the host one of its computer riders
//   Done    to all: the round (u32), whose (u8), the time (u32, ms), points (u32)
//   Blow    to whom it hit (the host for its computer riders): the round (u32), by and to whom (u8 each), then what it was
//   Out     to all: the round (u32): the sender left it; from the host it is over for everybody
//   Note    to anybody: whatever the application has to say (outfit_share.cpp)
#include "ssx/online/party.h"

#include "ssx/online/outfit.h"

#include "ssx/net/wire.h"

#include <algorithm>
#include <random>
#include <cmath>

namespace ssx::online {
namespace {

enum : u8 { kEvent = 1, kMine, kAsk, kAnswer, kBegin, kLoaded, kGo, kRider, kDone, kOut, kBlow, kNote };
constexpr size_t kLongestBlow = 64, kMostBlows = 32;  // bytes; kept at once
constexpr size_t kLongestId = 200;
constexpr size_t kMostNotes = 1024;  // kept for an application that doesn't take them
constexpr size_t kRiderHeader = 1 + 4 + 1 + 4 + 4 + 4;
constexpr double kAskEvery = 0.2, kAskLaterEvery = 1.0;
constexpr size_t kAnswersKept = 12;
// How fast the host's clock as known here is put right, a second a second, and by how much it is put right at once.
constexpr double kClockCatchesUp = 0.05, kClockJumps = 0.5;
constexpr double kLongestLoad = 60.0;  // then it starts without those who aren't there yet
constexpr double kLongestWait = 30.0;
constexpr double kBeforeGo = 0.5;      // for word of it to reach everybody before the wait at the start begins
constexpr double kRiderEvery = 0.05;

using Delivery = net::Session::Delivery;

u64 Micro(double seconds) { return static_cast<u64>(static_cast<i64>(seconds * 1e6)); }
double Seconds(u64 micro) { return static_cast<double>(static_cast<i64>(micro)) / 1e6; }

}  // namespace

Party::Party(net::Session session) : session_(std::move(session)) {}

std::unique_ptr<Party> Party::Host(std::unique_ptr<net::Transport> transport, std::string name, std::string compatibility) {
  return std::unique_ptr<Party>(new Party(net::Session::Host(std::move(transport), {std::move(name), std::move(compatibility), kMostPlayers})));
}

std::unique_ptr<Party> Party::Join(std::unique_ptr<net::Transport> transport, const platform::NetAddress& host, std::string name, std::string compatibility) {
  return std::unique_ptr<Party>(new Party(net::Session::Join(std::move(transport), host, {std::move(name), std::move(compatibility), kMostPlayers})));
}

PartyMember* Party::Get(net::PlayerId id) {
  const auto it = std::find_if(members_.begin(), members_.end(), [&](const PartyMember& m) { return m.id == id; });
  return it == members_.end() ? nullptr : &*it;
}

const PartyMember* Party::Find(net::PlayerId id) const { return const_cast<Party*>(this)->Get(id); }

void Party::Update(double now) {
  const double passed = std::clamp(now - now_, 0.0, 0.1);
  now_ = now;
  offset_ += std::clamp(wantedOffset_ - offset_, -passed * kClockCatchesUp, passed * kClockCatchesUp);
  session_.Update(now);
  for (net::SessionEvent event; session_.Poll(event);) Handle(event);
  if (session_.GetState() != net::Session::State::Open) return;

  // Those the session has, each with what is known of them.
  std::erase_if(members_, [&](const PartyMember& m) {
    if (m.computer) return false;  // as long as the round
    const bool left = std::none_of(session_.Players().begin(), session_.Players().end(), [&](const net::SessionPlayer& p) { return p.id == m.id; });
    if (left && m.races) gone_.push_back(m), gone_.back().here = false;
    return left;
  });
  for (const net::SessionPlayer& p : session_.Players()) {
    if (Get(p.id)) continue;
    PartyMember m{.id = p.id, .name = p.name};
    if (p.id == Me()) m.characterId = myCharacter_, m.outfit = m.shown = myOutfit_, m.ready = ready_, m.canPlay = canPlay_;
    members_.push_back(std::move(m));
  }
  std::sort(members_.begin(), members_.end(), [](const PartyMember& a, const PartyMember& b) { return a.id < b.id; });
  std::erase_if(riders_, [&](const auto& r) { return !Find(r.first); });
  if (stage_ == Stage::Connecting) stage_ = Stage::Lobby;

  if (!IsHost() && now_ >= nextAsk_) {
    std::vector<u8> ask;
    net::Writer w(ask);
    w.U8(kAsk);
    w.U64(Micro(now_));
    session_.Send(net::kHostId, ask, Delivery::Latest);
    nextAsk_ = now_ + (answers_.size() < kAnswersKept ? kAskEvery : kAskLaterEvery);
  }
  if (IsHost() && stage_ == Stage::Loading) {
    const bool all = std::all_of(members_.begin(), members_.end(), [](const PartyMember& m) { return !m.races || !m.here || m.loaded; });
    const PartyMember* me = Find(Me());
    if (me && me->loaded && (all || now_ >= loadBy_)) {
      const double at = now_ + kBeforeGo + waits_;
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
  const bool fromHost = from == net::kHostId;
  // Somebody's word can come before Update has listed them.
  if (!Get(from)) {
    for (const net::SessionPlayer& p : session_.Players()) {
      if (p.id == from) members_.push_back({.id = p.id, .name = p.name});
    }
  }
  PartyMember* who = Get(from);
  if (!who) return;
  switch (what) {
    case kEvent: {
      PartyEvent event;
      event.playId = r.Text();
      event.courseId = r.Text();
      event.choices = r.Text();
      event.kind = static_cast<EventKind>(r.U8());
      event.opponents = r.U8();
      event.mirrored = r.U8() != 0;
      if (!fromHost || !r.Ok() || event.kind >= EventKind::Count || event.opponents > kMostComputers || event.choices.size() > kLongestChoices || event.playId.size() > kLongestId || event.courseId.size() > kLongestId) return;
      if (event != event_) {
        for (PartyMember& m : members_) m.ready = m.ready && m.id == from;
        ready_ = false;
      }
      event_ = std::move(event);
      break;
    }
    case kMine: {
      std::string character = r.Text(), outfit = r.Text();
      const u8 flags = r.U8();
      if (!r.Ok() || character.size() > kLongestId || !ValidOutfit(outfit)) return;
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
      w.U64(Micro(now_));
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
      std::vector<std::string> computers;
      for (int count = r.U8(); count > 0 && computers.size() <= kMostComputers; --count) computers.push_back(r.Text());
      if (!fromHost || !r.Ok() || computers.size() > kMostComputers ||
          std::any_of(computers.begin(), computers.end(), [](const std::string& c) { return c.size() > kLongestId; })) return;
      BeginRound(round, seed, ids, computers);
      break;
    }
    case kLoaded: {
      const u32 round = r.U32();
      const double waits = static_cast<double>(r.U32()) / 1000.0;
      if (!IsHost() || !r.Ok() || round != round_ || stage_ != Stage::Loading) return;
      who->loaded = true;
      waits_ = std::max(waits_, std::min(waits, kLongestWait));
      break;
    }
    case kGo: {
      const u32 round = r.U32();
      const double at = Seconds(r.U64());
      if (!fromHost || !r.Ok() || round != round_ || stage_ != Stage::Loading || std::abs(at - HostNow()) > kLongestWait * 2.0) return;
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
      RiderState rider;
      if (whose != from && (!fromHost || !IsComputer(whose))) return;
      PartyMember* about = Get(whose);
      if (!r.Ok() || round != round_ || !about || !about->races || !about->here || from == Me() || !now || !ReadRider(data.subspan(kRiderHeader), rider)) return;
      if (std::isfinite(left) && !about->time) about->left = std::max(left, 0.0f);
      if (!about->time) about->points = points;
      riders_[whose].Add(clock, *now, std::move(rider));
      break;
    }
    case kDone: {
      const u32 round = r.U32();
      const net::PlayerId whose = r.U8();
      const double time = static_cast<double>(r.U32()) / 1000.0;
      const u32 points = r.U32();
      if (whose != from && (!fromHost || !IsComputer(whose))) return;
      PartyMember* about = Get(whose);
      if (!r.Ok() || round != round_ || !about || !about->races || about->time) return;
      about->time = time;
      about->points = points;
      about->left = 0.0f;
      break;
    }
    case kBlow: {
      const u32 round = r.U32();
      const net::PlayerId by = r.U8(), to = r.U8();
      const PartyMember* hitter = Find(by);
      if (!r.Ok() || round != round_ || !hitter || !hitter->races || !hitter->here || !Racing() || from == Me()) return;
      if (by != from && (!fromHost || !IsComputer(by))) return;
      if (to != Me() && (!IsHost() || !IsComputer(to))) return;
      const std::span<const u8> blow = data.subspan(1 + 4 + 2);
      if (blow.size() <= kLongestBlow && blows_.size() < kMostBlows) blows_.push_back({by, to, {blow.begin(), blow.end()}});
      break;
    }
    case kOut: {
      if (const u32 round = r.U32(); !r.Ok() || round != round_) return;
      who->here = false;
      riders_.erase(from);
      if (fromHost) stage_ = Stage::Lobby;
      break;
    }
    case kNote:
      if (notes_.size() < kMostNotes) notes_.push_back({from, {data.begin() + 1, data.end()}});
      break;
    default: break;  // from a newer version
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
  session_.Send(to, out, Delivery::Reliable);
}

void Party::SendMine(net::PlayerId to) {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kMine);
  w.Text(myCharacter_);
  w.Text(myOutfit_);
  w.U8(static_cast<u8>((ready_ ? 1 : 0) | (canPlay_ ? 2 : 0)));
  session_.Send(to, out, Delivery::Reliable);
}

void Party::SetEvent(const PartyEvent& event) {
  if (!IsHost() || event == event_) return;
  event_ = event;
  for (PartyMember& m : members_) m.ready = m.ready && m.id == Me();
  SendEvent(net::kEveryone);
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

void Party::Show(net::PlayerId id, const std::string& outfit) {
  if (PartyMember* m = Get(id); m && ValidOutfit(outfit)) m->shown = outfit;
}

void Party::SendNote(net::PlayerId to, std::span<const u8> what) {
  if (what.size() > kLongestNote || session_.GetState() != net::Session::State::Open) return;
  std::vector<u8> out{kNote};
  out.insert(out.end(), what.begin(), what.end());
  session_.Send(to, out, Delivery::Reliable);
}

bool Party::CanStart() const {
  return IsHost() && stage_ != Stage::Closed && canPlay_ && !event_.courseId.empty() &&
         std::all_of(members_.begin(), members_.end(), [&](const PartyMember& m) { return m.id == Me() || m.computer || (m.ready && m.canPlay); });
}

void Party::Start() {
  if (!CanStart()) return;
  std::vector<net::PlayerId> ids;
  for (const PartyMember& m : members_) {
    if (!m.computer) ids.push_back(m.id);
  }
  std::vector<std::string> computers = computers_;
  computers.resize(std::min<size_t>(computers.size(), std::min<size_t>(event_.opponents, kMostComputers)));
  std::erase_if(computers, [](const std::string& c) { return c.size() > kLongestId; });
  BeginRound(round_ + 1, std::random_device{}(), ids, computers);
  SendRound(net::kEveryone);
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
  w.U8(static_cast<u8>(computers.size()));
  for (const std::string* c : computers) w.Text(*c);
  session_.Send(to, out, Delivery::Reliable);
}

bool Party::IsComputer(net::PlayerId id) const {
  const PartyMember* m = Find(id);
  return m && m->computer;
}

void Party::BeginRound(u32 round, u32 seed, const std::vector<net::PlayerId>& who, const std::vector<std::string>& computers) {
  round_ = round;
  seed_ = seed;
  stage_ = Stage::Loading;
  startsAt_.reset();
  waits_ = 0.0;
  loadBy_ = now_ + kLongestLoad;
  nextRider_.clear();
  riders_.clear();
  gone_.clear();
  blows_.clear();
  for (PartyMember& m : members_) {
    m.races = m.here = std::find(who.begin(), who.end(), m.id) != who.end();
    m.loaded = false;
    m.left = 0.0f;
    m.points = 0;
    m.time.reset();
  }
  // Computer riders are there for this round alone, and loaded with the host.
  std::erase_if(members_, [](const PartyMember& m) { return m.computer; });
  for (size_t i = 0; i < computers.size() && i < kMostComputers; ++i) {
    members_.push_back({.id = static_cast<net::PlayerId>(kFirstComputer + i), .characterId = computers[i], .canPlay = true, .computer = true, .races = true, .here = true, .loaded = true});
  }
}

bool Party::RaceOn() const {
  const PartyMember* host = Find(net::kHostId);  // it lasts as long as the host is in it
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
  if (IsHost()) return;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kLoaded);
  w.U32(round_);
  w.U32(static_cast<u32>(std::clamp(waits, 0.0, kLongestWait) * 1000.0));
  session_.Send(net::kHostId, out, Delivery::Reliable);
}

void Party::Go(double at) {
  startsAt_ = at;
  stage_ = Stage::Racing;
}

std::optional<double> Party::Clock() const {
  if (!startsAt_) return std::nullopt;
  return HostNow() - *startsAt_;
}

void Party::SendRider(const RiderState& rider, double clock, float left, net::PlayerId who) {
  if (who == net::kNobody) who = Me();
  else if (!IsHost() || !IsComputer(who)) return;
  NextRider& next = nextRider_[who];
  // A jump or a landing hardly waits for its turn, and is told again soon, as the first word may get lost: the sooner the
  // others know, the less they have to guess.
  const bool turned = rider.inAir != next.inAir;
  if (!Racing() || clock < (turned ? next.at - kRiderEvery * 0.7 : next.at)) return;
  next = {clock + kRiderEvery * (turned ? 0.3 : 1.0) - 0.001, rider.inAir};
  if (PartyMember* m = Get(who); m && !m->time) m->left = left, m->points = rider.points;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kRider);
  w.U32(round_);
  w.U8(who);
  w.U32(static_cast<u32>(static_cast<i32>(std::lround(clock * 1000.0))));
  w.F32(left);
  w.U32(rider.points);
  const bool watched = std::any_of(members_.begin(), members_.end(), [this](const PartyMember& m) { return m.races && (m.time || Out(m)); });
  WriteRider(rider, out, watched);
  if (watched && out.size() > net::kMaxMessage) {  // how they look goes before what their display says
    out.resize(kRiderHeader);
    WriteRider(rider, out, false);
  }
  if (out.size() > net::kMaxMessage) {  // a figure with too many bones for a packet: only where they are
    out.resize(kRiderHeader);
    RiderState plain = rider;
    plain.bones.clear();
    plain.shapes.clear();
    WriteRider(plain, out, watched);
  }
  session_.Send(net::kEveryone, out, Delivery::Latest);
}

const RiderState* Party::RiderOf(net::PlayerId id, const Ground* ground, std::optional<double> at) {
  const auto it = riders_.find(id);
  const std::optional<double> clock = at ? at : Clock();
  return it == riders_.end() || !clock ? nullptr : it->second.At(*clock, ground);
}

void Party::SendBlow(net::PlayerId to, std::span<const u8> what, net::PlayerId by) {
  if (by == net::kNobody) by = Me();
  else if (!IsHost() || !IsComputer(by)) return;
  const PartyMember* whom = Find(to);
  if (!Racing() || !whom || !whom->races || !whom->here || what.size() > kLongestBlow || (whom->computer && IsHost())) return;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kBlow);
  w.U32(round_);
  w.U8(by);
  w.U8(to);
  w.Bytes(what);
  session_.Send(whom->computer ? net::kHostId : to, out, Delivery::Reliable);
}

void Party::Finish(double time, u32 points, net::PlayerId who) {
  if (who == net::kNobody) who = Me();
  else if (!IsHost() || !IsComputer(who)) return;
  PartyMember* me = Get(who);
  if (!Racing() || !me || me->time) return;
  const u32 ms = static_cast<u32>(std::lround(std::max(time, 0.0) * 1000.0));
  me->time = ms / 1000.0;
  me->left = 0.0f;
  me->points = points;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kDone);
  w.U32(round_);
  w.U8(who);
  w.U32(ms);
  w.U32(points);
  session_.Send(net::kEveryone, out, Delivery::Reliable);
}

void Party::LeaveRace() {
  if (stage_ != Stage::Loading && stage_ != Stage::Racing) return;
  if (PartyMember* me = Get(Me())) me->here = false;
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kOut);
  w.U32(round_);
  session_.Send(net::kEveryone, out, Delivery::Reliable);
  stage_ = Stage::Lobby;
}

bool Party::AllDone() const {
  return std::all_of(members_.begin(), members_.end(), [&](const PartyMember& m) { return !m.races || !m.here || m.time || Out(m); });
}

std::optional<double> Party::EndsAt() const {
  if (event_.kind == EventKind::Slopestyle && limit_) return std::nullopt;
  std::optional<double> first;
  for (const PartyMember& m : members_) {
    if (m.races && m.time && (!first || *m.time < *first)) first = m.time;
  }
  for (const PartyMember& m : gone_) {
    if (m.time && (!first || *m.time < *first)) first = m.time;
  }
  return first ? std::optional(*first + kToFinish) : std::nullopt;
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
  const bool points = event_.kind == EventKind::Slopestyle;
  std::stable_sort(out.begin(), out.end(), [this, points](const PartyMember* a, const PartyMember* b) {
    if (points) {  // who has left is out of it, and before them come those who ran out of time, whatever they scored
      if (a->here != b->here) return a->here;
      const bool late = Out(*a);
      return late != Out(*b) ? !late : a->points > b->points;
    }
    if (a->time.has_value() != b->time.has_value()) return a->time.has_value();
    if (a->time) return *a->time < *b->time;
    if (a->here != b->here) return a->here;
    return a->left < b->left;
  });
  return out;
}

}  // namespace ssx::online
