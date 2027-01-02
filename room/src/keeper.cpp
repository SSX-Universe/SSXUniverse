#include "running.h"

#include "ssx/online/content_id.h"

#include <algorithm>
#include <format>
#include <utility>

namespace ssx::room {
namespace {

using online::EventKind;
using online::Party;

constexpr double kAllReady = 5.0;     // seconds until it starts once everybody is ready
constexpr double kSomebody = 180.0;   // and once somebody is there, ready or not
constexpr double kChoose = 15.0;      // at least, to vote and look around after a race
constexpr double kSettled = 1.0;      // that somebody has to be without "ready" for it to be their word: a game says it again right after a new event
constexpr double kWishes = 0.1;       // between two changes of the settings, each of which everybody is told of
constexpr double kComesIn = 10.0;     // for who was given control to be seen in the party
// Of a race without a time limit: that long after anybody last got nearer to the finish. Down All Peaks takes some 25 minutes.
constexpr double kLongestRace = 900.0, kLongestFreeride = 600.0;

struct Named {
  const char* name;
  EventType type;
};
constexpr Named kEvents[] = {{"race", {EventKind::Race, false}}, {"slopestyle", {EventKind::Slopestyle, false}}, {"mirror-race", {EventKind::Race, true}},
                             {"mirror-slopestyle", {EventKind::Slopestyle, true}}, {"freeride", {EventKind::Freeride, false}}, {"knockdown", {EventKind::Knockdown, false}},
                             {"time-challenge", {EventKind::TimeChallenge, false}}};

}  // namespace

std::optional<EventType> EventNamed(std::string_view name) {
  for (const Named& e : kEvents) {
    if (name == e.name) return e.type;
  }
  return std::nullopt;
}

const char* NameOf(EventKind kind, bool mirrored) {
  for (const Named& e : kEvents) {
    if (kind == e.type.kind && (kind == EventKind::Freeride || mirrored == e.type.mirrored)) return e.name;
  }
  return "race";
}

Keeper::Keeper(Party& party, const Setup& setup, u32 chance) : party_(party), maps_(AllMaps()), chance_(chance), most_(std::max(setup.most, kMostOnServer)), keeps_(setup.event), begun_(setup.event) {
  party_.SetRoom({.most = static_cast<u8>(std::clamp(setup.most, 2, Party::kMostPlayers)), .open = true, .nextPlay = setup.nextPlay, .nextCourse = setup.nextCourse, .name = setup.name, .server = true});
  asBegun_ = party_.Room();
  party_.SetMine({}, {}, false, true);
  Hold({.playId = setup.game, .choices = StandardChoices(setup.game)});
  // Something of that game, so that who comes in finds an event.
  std::vector<Map> own;
  std::copy_if(maps_.begin(), maps_.end(), std::back_inserter(own), [&](const Map& m) { return m.kind != EventKind::Freeride && online::ContentGame(m.id) == setup.game; });
  if (!own.empty()) Set(own[chance_() % own.size()].id, keeps_);
}

bool Keeper::Busy() const { return party_.GetStage() == Party::Stage::Loading || party_.GetStage() == Party::Stage::Racing; }

void Keeper::Hold(online::PartyEvent event) {
  party_.SetEvent(event);
}

void Keeper::Set(std::string_view courseId, EventType type) {
  online::PartyEvent event = party_.Event();
  event.courseId = courseId, event.kind = type.kind, event.mirrored = type.mirrored;
  Hold(event);
}

std::optional<Map> Keeper::AnyMap(std::string_view notThis, std::string_view game) {
  std::vector<Map> can;
  for (const Map& m : maps_) {
    if (m.kind != EventKind::Freeride && m.id != notThis && (game.empty() || online::ContentGame(m.id) == game) && party_.EverybodyHas(online::ContentGame(m.id))) can.push_back(m);
  }
  if (can.empty() && !game.empty()) return AnyMap(notThis);
  return can.empty() ? std::nullopt : std::optional(can[chance_() % can.size()]);
}

bool Keeper::Fits(std::string_view courseId, EventKind kind) const {
  const auto map = std::find_if(maps_.begin(), maps_.end(), [&](const Map& m) { return m.id == courseId; });
  return map != maps_.end() && (map->kind != EventKind::Freeride || kind == EventKind::Freeride);
}

std::string Keeper::ChoicesOf(const std::string& playId) const {
  const auto theirs = choices_.find(playId);
  if (theirs == choices_.end()) return StandardChoices(playId);
  if (party_.Room().nextPlay == online::NextPick::Host && party_.Room().nextCourse == online::NextPick::Host) return theirs->second;
  online::EventChoices plain = online::ReadChoices(theirs->second);
  std::erase_if(plain, [](const auto& c) { return IsModifier(c.first); });
  return online::WriteChoices(plain);
}

// What isn't there is left as it is.
void Keeper::Heed(const online::RoomWish& wish) {
  if (wish.room) {
    online::PartyRoom room = party_.Room();
    room.most = static_cast<u8>(std::clamp<int>(wish.room->most, 2, std::max<int>(control_ ? controlMost_ : most_, room.most)));
    room.open = wish.room->open, room.toFinish = wish.room->toFinish, room.nextPlay = wish.room->nextPlay, room.nextCourse = wish.room->nextCourse, room.chat = wish.room->chat;
    if (wish.room->listed != online::Listed::Unknown) room.listed = wish.room->listed;
    if (room.Votes() && !party_.Room().Votes()) picked_ = false;
    party_.SetRoom(std::move(room));
    if (online::PartyEvent event = party_.Event(); event.choices = ChoicesOf(event.playId), event != party_.Event()) Hold(event);
  }
  if (wish.event) {
    online::PartyEvent event = party_.Event();
    if (std::find(AllGames().begin(), AllGames().end(), wish.event->playId) != AllGames().end()) {
      event.playId = wish.event->playId;
      choices_[event.playId] = online::WriteChoices(online::ReadChoices(wish.event->choices));
      event.choices = ChoicesOf(event.playId);
      // What every game has stays as it is when another one comes up.
      for (const std::string& game : AllGames()) {
        online::EventChoices theirs = online::ReadChoices(choices_.contains(game) ? choices_[game] : StandardChoices(game));
        const online::EventChoices wished = online::ReadChoices(wish.event->choices);
        for (const char* key : {online::kCollisions, online::kCollectables}) {
          if (const auto is = wished.find(key); is != wished.end()) theirs[key] = is->second;
          else theirs.erase(key);
        }
        choices_[game] = online::WriteChoices(theirs);
      }
    }
    if (Fits(wish.event->courseId, wish.event->kind)) {
      event.courseId = wish.event->courseId, event.kind = wish.event->kind;
      event.mirrored = wish.event->mirrored && event.kind != EventKind::Freeride;
      keeps_ = {event.kind, event.mirrored};
    }
    const online::PartyEvent& now = party_.Event();
    if (!party_.Room().Votes() && (event.playId != now.playId || event.courseId != now.courseId || event.kind != now.kind || event.mirrored != now.mirrored)) picked_ = true;
    Hold(event);
  }
}

Keeper::Listing Keeper::HowListed() const { return {party_.Room().most, party_.Room().open, party_.Room().listed}; }

bool Keeper::Pick(std::string_view courseId, std::string_view event) {
  const std::optional<EventType> type = EventNamed(event);
  if (!type || !Fits(courseId, type->kind)) return false;
  if (Busy()) {  // what is on goes by its own
    later_ = party_.Event();
    later_->courseId = courseId, later_->kind = type->kind, later_->mirrored = type->mirrored;
  } else {
    Set(courseId, *type), picked_ = true;
  }
  return true;
}

bool Keeper::KeepTo(std::string_view event) {
  const std::optional<EventType> type = EventNamed(event);
  if (!type) return false;
  keeps_ = *type;
  if (!Busy()) ShowKept();
  return true;
}

void Keeper::ShowKept() {
  const online::PartyEvent& now = party_.Event();
  if (picked_ || (now.kind == keeps_.kind && now.mirrored == keeps_.mirrored)) return;
  if (const std::string at = now.courseId; Fits(at, keeps_.kind)) Set(at, keeps_);
  else if (const std::optional<Map> any = AnyMap(at)) Set(any->id, keeps_);
}

void Keeper::Start() {
  if (!Busy()) Begin(Party::Who::Able);
}

void Keeper::End() {
  if (Busy()) party_.LeaveRace(), freeSince_ = now_;
}

net::PlayerId Keeper::Owner() const {
  const online::PartyMember* const m = party_.Find(Keeps());
  return m && m->signal != online::Signal::Lost ? m->id : net::kNobody;
}

net::PlayerId Keeper::Keeps() const {
  for (const online::PartyMember& m : party_.Members()) {
    if (const std::optional<platform::NetAddress>& whose = control_ ? control_ : owner_; whose && !m.computer && party_.AddressOf(m.id) == whose) return m.id;
  }
  return net::kNobody;
}

void Keeper::SetOwner(const platform::NetAddress& address, int most) {
  owner_ = address, most_ = std::max(most_, most);
}

void Keeper::TakeControl(const std::optional<platform::NetAddress>& address, int most) {
  if (control_ && !address) return LoseControl();
  control_ = address, controlMost_ = most, controlSeen_ = false, controlFrom_ = now_;
}

void Keeper::Gone(const platform::NetAddress& address) {
  if (control_ == address) LoseControl();
}

// Back to whose room it is, who finds it as it was left, or else to what it was before anybody had it.
void Keeper::LoseControl() {
  control_.reset();
  asItWas_ = !owner_;
}

void Keeper::BeAsItWas() {
  asItWas_ = false;
  online::PartyRoom room = asBegun_;
  room.keeper = party_.Room().keeper;
  room.listed = online::Listed::Yes;  // as all are that are nobody's
  party_.SetRoom(std::move(room));
  choices_.clear(), keeps_ = begun_, picked_ = false;
  online::PartyEvent event = party_.Event();
  event.choices = ChoicesOf(event.playId);
  Hold(event);
}

void Keeper::AskComputers(online::PartyEvent& event, net::PlayerId by) {
  std::vector<std::string> riders = by == net::kNobody || !online::HasComputers(event.kind) ? std::vector<std::string>{} : party_.Offered(by, event.playId);
  const auto& members = party_.Members();
  const auto players = static_cast<size_t>(std::count_if(members.begin(), members.end(), [](const online::PartyMember& m) { return !m.computer; }));
  if (const size_t free = party_.Room().most - std::min<size_t>(players, party_.Room().most); riders.size() > free) riders.resize(free);
  event.opponents = static_cast<u8>(riders.size());
  party_.SetComputers(std::move(riders));
}

void Keeper::Begin(Party::Who who) {
  const auto& members = party_.Members();
  if (std::none_of(members.begin(), members.end(), [&](const online::PartyMember& m) { return m.canPlay && m.signal != online::Signal::Lost && (m.ready || who == Party::Who::Able); })) return;
  online::PartyEvent event = party_.Event();
  online::PartyVote vote;
  if (party_.Room().Votes() && !picked_) {
    const auto has = [&](const online::PartyPick& p) {
      return Fits(p.courseId, keeps_.kind);
    };
    vote = party_.CountVotes(has, chance_());
    std::vector<std::string> games;
    std::copy_if(AllGames().begin(), AllGames().end(), std::back_inserter(games), [&](const std::string& g) { return party_.EverybodyHas(g); });
    const auto offered = [&](std::string_view id) { return std::find(games.begin(), games.end(), id) != games.end(); };
    const auto* play = vote.plays.Won();
    if (party_.Room().VotesPlay()) {  // else it stays
      if (play && offered(play->id)) event.playId = play->id;
      else if (!games.empty() && (play || !offered(event.playId))) event.playId = games[chance_() % games.size()];
    }
    if (event.playId != party_.Event().playId) event.choices = ChoicesOf(event.playId);
    const auto* course = vote.courses.Won();
    const bool ofOne = course && course->id != online::kAnyPick;  // a map, or any of one game's
    if (party_.Room().VotesCourse()) {  // the same
      if (ofOne && !online::AnyCourse(course->id)) event.courseId = course->id;
      else if (const std::optional<Map> any = AnyMap(event.courseId, ofOne ? online::ContentGame(course->id) : std::string_view())) event.courseId = any->id;
    }
  }
  if (!picked_ && Fits(event.courseId, keeps_.kind)) event.kind = keeps_.kind, event.mirrored = keeps_.mirrored;
  picked_ = false, won_ = {};
  startsAt_.reset(), readyAt_.reset();
  const net::PlayerId owner = Owner();
  AskComputers(event, owner);
  party_.Start(who, event, std::move(vote), owner);
  before_.clear();
  for (const online::PartyMember& m : party_.Members()) {
    if (m.races && !m.computer) before_.push_back({m.id});
  }
}

void Keeper::SeeWhoIsReady() {
  const bool another = seen_ != party_.Event();
  if (another) seen_ = party_.Event();
  std::erase_if(before_, [&](Before& b) {
    const online::PartyMember* m = party_.Find(b.id);
    if (!m) return true;
    if (m->ready) {
      b.ready = true, b.without.reset();
      return false;
    }
    if (std::exchange(b.ready, false) && !another) return true;  // they took it back
    if (!b.without) b.without = now_;
    return now_ - *b.without >= kSettled;
  });
}

// An event with a time limit is over for everybody once that is (Party::AllDone).
bool Keeper::TakesTooLong(double clock) {
  constexpr float kNearer = 50.0f;  // m
  if (party_.Event().kind == EventKind::Freeride) return clock >= kLongestFreeride;
  if (party_.TimeLimit()) return false;
  for (const online::PartyMember& m : party_.Members()) {
    if (!m.races || !m.here || !(m.left > 0.0f)) continue;  // 0 until there is word of them, and once they are through
    const auto [at, first] = nearest_.try_emplace(m.id, m.left);
    if (first || m.left <= at->second - kNearer) at->second = m.left, goesOnSince_ = std::max(clock, 0.0);
  }
  return clock - goesOnSince_ >= kLongestRace;
}

void Keeper::Update(double now) {
  now_ = now;
  if (control_) {
    const bool here = Keeps() != net::kNobody;
    if (!here && (controlSeen_ || now - controlFrom_ >= kComesIn)) LoseControl();
    controlSeen_ = controlSeen_ || here;
  }
  if (online::PartyRoom room = party_.Room(); room.keeper != Keeps()) {
    room.keeper = Keeps();
    if (room.keeper == net::kNobody) room.open = true;  // nobody else could open it again, not even for them to come back
    party_.SetRoom(std::move(room));
  }
  SeeWhoIsReady();
  if (Busy()) {
    const std::optional<double> clock = party_.Clock();
    if (!party_.AllDone()) doneSince_.reset();
    else if (!doneSince_) doneSince_ = now;
    if (!party_.RaceOn() || (doneSince_ && now - *doneSince_ >= Party::kRoomShows) || (clock && TakesTooLong(*clock))) End();
    return;
  }
  doneSince_.reset(), nearest_.clear(), goesOnSince_ = 0.0;
  if (asItWas_) BeAsItWas();
  if (later_) Hold(*std::exchange(later_, std::nullopt)), picked_ = true;
  // During a race it waits: that goes by its own.
  if (const online::RoomWish* wish = party_.Wished(); wish && now >= nextWish_) nextWish_ = now + kWishes, Heed(*wish), party_.WishDone();
  const auto canBe = [&](const online::PartyPick& p) {
    return (p.playId.empty() || (std::find(AllGames().begin(), AllGames().end(), p.playId) != AllGames().end() && party_.EverybodyHas(p.playId))) &&
           (p.courseId.empty() || (Fits(p.courseId, keeps_.kind) && party_.EverybodyHas(online::ContentGame(p.courseId))));
  };
  if (const std::optional<online::PartyPick> pick = party_.Next(canBe); pick && *pick != won_) {
    won_ = *pick;
    if (!party_.Room().Votes()) picked_ = true;  // else there is still a vote on the other one
    online::PartyEvent event = party_.Event();
    if (!pick->playId.empty()) event.playId = pick->playId, event.choices = ChoicesOf(pick->playId);
    if (!pick->courseId.empty()) event.courseId = pick->courseId, event.kind = keeps_.kind, event.mirrored = keeps_.mirrored;
    Hold(event);
  }
  ShowKept();  // it may have changed during the race, or that was an admin's pick
  if (online::PartyEvent event = party_.Event(); AskComputers(event, Owner()), event != party_.Event()) Hold(event);  // for all to see
  int able = 0, ready = 0;
  for (const online::PartyMember& m : party_.Members()) {
    if (m.computer || m.signal == online::Signal::Lost) continue;  // the last race's computer riders are still listed
    ++able;
    if (m.canPlay && m.ready && std::none_of(before_.begin(), before_.end(), [&](const Before& b) { return b.id == m.id; })) ++ready;
  }
  // Where somebody picks, nothing starts by itself before they did.
  const bool waits = party_.Room().Votes() || picked_;
  if (able == 0 || !waits) startsAt_.reset();
  else if (!startsAt_) startsAt_ = now + kSomebody;  // who comes later doesn't make it longer
  if (able == 0 || ready != able) readyAt_.reset();
  else if (!readyAt_) readyAt_ = std::max(now + kAllReady, freeSince_ + kChoose);
  if (!startsAt_ && !readyAt_) {
    party_.SetStartsIn(std::nullopt);
    return;
  }
  const double at = std::min(startsAt_.value_or(1e300), readyAt_.value_or(1e300));
  if (now >= at) {
    startsAt_.reset(), readyAt_.reset();  // anew, if nobody can play it
    return Begin(Party::Who::Able);
  }
  party_.SetStartsIn(at - now);
}

std::string Keeper::About() const {
  const online::PartyEvent& e = later_ && !party_.RaceOn() ? *later_ : party_.Event();
  return std::format("{} {} {} {}", e.courseId.empty() ? "-" : e.courseId, e.courseId.empty() ? "-" : NameOf(e.kind, e.mirrored), party_.RaceOn() ? 1 : 0, e.playId);
}

}  // namespace ssx::room
