#include "party_link.h"

#include "event_types.h"
#include "own_room.h"

#include "ssx/core/log.h"
#include "ssx/platform/time.h"
#include "ssx/platform/udp.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <random>
#include <thread>

namespace ssx::app {
namespace {

const std::string kCompatibility = online::PartyCompatibility();

// Where others on the same network find this machine.
std::string AddressHere(u16 port) { return platform::ToString(platform::LocalNetworkAddress(port).value_or(platform::NetAddress{0x7F000001, port})); }

}  // namespace

std::unique_ptr<net::Transport> PartyLink::Transport(std::unique_ptr<platform::UdpSocket> socket) const {
  std::unique_ptr<net::Transport> transport = net::MakeUdpTransport(std::move(socket));
  return trouble_ ? net::MakeTroubledTransport(std::move(transport), *trouble_, &platform::NowSeconds) : std::move(transport);
}

void PartyLink::Host(const std::string& name) {
  Leave();
  name_ = name;
  // The usual port, so that its forwarding can be set up once; another program, or copy of this one, may have it.
  std::unique_ptr<platform::UdpSocket> socket = platform::OpenUdpSocket(net::kDefaultPort, loopbackOnly_);
  if (!socket) socket = platform::OpenUdpSocket(0, loopbackOnly_);
  if (!socket) return Fail("The network could not be opened.");
  port_ = socket->Port();
  address_ = AddressHere(port_);
  log::Info("SSX Online: hosting a party on UDP port {}", port_);
  party_ = online::Party::Host(Transport(std::move(socket)), name, kCompatibility);
}

void PartyLink::Join(const std::string& address, const std::string& name) {
  Leave();
  name_ = name;
  joinAddress_ = address;
  joining_ = true;
  LookUp(address);
}

void PartyLink::GoThrough(const net::RelayTicket& relay, bool host, const std::string& code, const std::string& name) {
  Leave();
  name_ = name;
  joinAddress_ = "the server";
  joining_ = !host;
  ticket_ = relay;
  hosts_ = host;
  code_ = code;
  LookUp(relay.address);
}

void PartyLink::LookUp(const std::string& address) {
  // On a thread nobody waits for: looking a name up can take the system many seconds.
  std::promise<std::optional<platform::NetAddress>> found;
  looksUp_ = found.get_future();
  std::thread([address, found = std::move(found)]() mutable { found.set_value(platform::ResolveAddress(address, net::kDefaultPort)); }).detach();
}

void PartyLink::Leave() {
  party_.reset();  // tells the others
  relay_.reset();  // and the relay
  ticket_.reset();
  code_.clear();
  looksUp_ = {};
  joining_ = false;
  address_.clear();
  end_.reset();
  answerer_.reset();
}

void PartyLink::Fail(std::string reason) {
  const std::string title = joining_ ? "Couldn't join the party" : party_ ? "The party is over" : "Couldn't host a party";
  log::Info("SSX Online: {}: {}", title, reason);
  Leave();
  end_ = End{title, std::move(reason)};
}

void PartyLink::Update(double now) {
  if (looksUp_.valid() && looksUp_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    const std::optional<platform::NetAddress> host = looksUp_.get();
    if (!host) return Fail(ticket_ ? "The server can't be reached. Try again later." : "There is no such address: " + joinAddress_);
    std::unique_ptr<platform::UdpSocket> socket = platform::OpenUdpSocket(0, loopbackOnly_);
    if (!socket) return Fail("The network could not be opened.");
    port_ = socket->Port();
    if (ticket_) {
      relay_ = std::make_shared<net::RelayLine>(Transport(std::move(socket)), *host, *ticket_);
      ticket_.reset();
      relay_->Update(now);
      if (hosts_) party_ = online::Party::Host(net::MakeRelayTransport(relay_), name_, kCompatibility);
      else party_ = online::Party::Join(net::MakeRelayTransport(relay_), net::RelayHost(), name_, kCompatibility);
      log::Info("SSX Online: {} a party through the server", hosts_ ? "hosting" : "joining");
    } else party_ = online::Party::Join(Transport(std::move(socket)), *host, name_, kCompatibility);
  }
  if (finder_ && now - looked_ > 1.0) finder_.reset();
  if (!party_) return;
  party_->SetGoesOn(goesOn_ && !relay_);  // through the server nobody knows the others' addresses
  if (relay_) relay_->Update(now);
  party_->SetServerPing(relay_ ? relay_->RoundTrip() : 0.0);  // over a direct connection the host is where everybody goes
  party_->Update(now);
  if (relay_) {
    for (const u8 slot : relay_->TakeGone()) party_->Drop(net::RelayAddress(slot));
  }
  if (relay_ && relay_->Ended() != net::RelayLine::End::None) {
    using End = net::RelayLine::End;
    const End why = relay_->Ended();
    if (why == End::Removed) {  // it goes on without them
      log::Info("SSX Online: the host removed this player from the party");
      Leave();
      end_ = {"You were removed", "The host put you out of the party. You can't come back to it."};
      return;
    }
    return Fail(why == End::Over ? "The host closed it, or a new one of theirs took its place." : why == End::Stopping ? "The server was switched off or is being restarted. Try again later."
                : "The connection to the server was lost.");
  }
  if (party_->GetStage() == online::Party::Stage::Closed) return Fail(party_->WhyClosed());
  if (party_->GetStage() != online::Party::Stage::Connecting) joining_ = false;
  if (party_->IsHost() && address_.empty() && !relay_) address_ = AddressHere(port_);  // since the one before is gone
  Answer(now);
}

void PartyLink::Answer(double now) {
  if (!listed_ || relay_ || !party_->IsHost() || !party_->Room().open || party_->Event().courseId.empty()) return answerer_.reset();
  if (!answerer_) {
    if (now < noAnswererUntil_) return;
    std::unique_ptr<platform::UdpSocket> socket;
    for (int i = 0; i < net::kRoomPorts && !socket; ++i) socket = platform::OpenUdpSocket(static_cast<u16>(net::kFirstRoomPort + i), loopbackOnly_);
    if (!socket) return void(noAnswererUntil_ = now + 30.0);
    log::Info("SSX Online: the party is listed on this network, by UDP port {}", socket->Port());
    answerer_ = std::make_unique<net::RoomAnswerer>(net::MakeUdpTransport(std::move(socket)));
  }
  const auto players = std::count_if(party_->Members().begin(), party_->Members().end(), [](const online::PartyMember& m) { return !m.computer; });
  answerer_->Update(now, {.name = party_->Room().name, .host = name_, .compatibility = kCompatibility, .playId = party_->Event().playId, .courseId = party_->Event().courseId,
                          .event = static_cast<u8>(TypeOf(party_->Event().kind, party_->Event().mirrored)), .players = static_cast<u8>(players), .most = party_->Room().most, .racing = party_->RaceOn(), .port = port_});
}

std::vector<launcher::ListedRoom> PartyLink::Rooms(double now) {
  looked_ = now;
  if (!finder_) {
    std::unique_ptr<platform::UdpSocket> socket = platform::OpenUdpSocket(0, loopbackOnly_, true);
    if (!socket) return {};
    finder_ = std::make_unique<net::RoomFinder>(net::MakeUdpTransport(std::move(socket)), std::vector<u32>{loopbackOnly_ ? 0x7F000001u : platform::kEverybody}, std::random_device{}());
  }
  finder_->Update(now);
  std::vector<launcher::ListedRoom> out;
  for (const net::RoomFinder::Found& f : finder_->Rooms()) {
    if (f.room.event >= static_cast<u8>(launcher::EventType::Count)) continue;
    out.push_back({.id = platform::ToString(f.address), .name = f.room.name, .host = f.room.host, .gameId = f.room.playId, .courseId = f.room.courseId, .type = static_cast<launcher::EventType>(f.room.event),
                   .players = f.room.players, .most = f.room.most, .raceOn = f.room.racing, .otherVersion = f.room.compatibility != kCompatibility, .ping = f.ping});
    if (launcher::ListedRoom& r = out.back(); r.name == OwnRoomName(r.host)) r.host.clear();  // it says so already
  }
  return out;
}

static_assert(std::string_view(online::kAnyPick) == launcher::kAnyPick);
static_assert(static_cast<int>(online::NextPick::Winner) == static_cast<int>(launcher::NextEvent::Winner) && static_cast<int>(online::NextPick::Vote) == static_cast<int>(launcher::NextEvent::Vote) &&
              static_cast<int>(online::NextPick::VoteRandom) == static_cast<int>(launcher::NextEvent::VoteRandom));

launcher::PartyPick PickOf(const online::PartyPick& p) {
  return {.gameId = p.playId, .courseId = p.courseId, .event = p.kind == online::EventKind::Slopestyle ? launcher::EventType::Slopestyle : launcher::EventType::Race};
}

online::PartyPick PickOf(const launcher::PartyPick& p) {
  return {.playId = p.gameId, .courseId = p.courseId, .kind = p.event == launcher::EventType::Slopestyle ? online::EventKind::Slopestyle : online::EventKind::Race};
}

LobbyWish WishOf(const launcher::EventLobbyScreen& lobby) {
  const online::EventRules rules = RulesOf(lobby.Settings().type, {});
  const launcher::RoomSettings& r = lobby.Room();
  return {{.playId = lobby.CurrentGame()->id, .courseId = lobby.MapContentId(), .choices = online::WriteChoices(lobby.Choices()), .kind = rules.kind, .mirrored = rules.mirrored},
          {.most = static_cast<u8>(r.most), .open = r.open, .toFinish = static_cast<u16>(r.toFinish), .nextPlay = static_cast<online::NextPick>(r.nextGame), .nextCourse = static_cast<online::NextPick>(r.nextMap), .chat = r.chat, .listed = r.listed ? online::Listed::Yes : online::Listed::No}};
}

launcher::VoteResult VoteOf(const online::Party& party) {
  const auto count = [](const online::PartyVote::Count& c, bool game, online::NextPick next) {
    launcher::VoteResult::Count out{.won = c.won, .held = next == online::NextPick::Vote || next == online::NextPick::VoteRandom, .drawn = next == online::NextPick::VoteRandom};
    for (const auto& o : c.choices) out.choices.push_back({PickOf(online::PartyPick{game ? o.id : std::string(), game ? std::string() : o.id, o.kind}), o.votes});
    return out;
  };
  const online::PartyEvent& event = party.Event();
  return {.games = count(party.Vote().plays, true, party.Room().nextPlay), .maps = count(party.Vote().courses, false, party.Room().nextCourse), .played = PickOf(online::PartyPick{event.playId, event.courseId, event.kind}), .event = TypeOf(event.kind, event.mirrored), .seed = party.Seed()};
}

std::vector<std::pair<std::string, std::string>> PartyLink::TakeNews() {
  using Kind = online::Party::News::Kind;
  std::vector<std::pair<std::string, std::string>> out;
  if (!party_) return out;
  for (const online::Party::News& n : party_->TakeNews()) {
    const bool host = n.who == party_->HostId() && !party_->IsHost();
    switch (n.kind) {
      case Kind::Lost: out.emplace_back("Connection lost", host ? "Trying to reach the host again" : n.name); break;
      case Kind::Back: out.emplace_back("Connected again", host ? "The host" : n.name); break;
      case Kind::NewHost: out.emplace_back("The host left", party_->IsHost() ? "You are the host now" : n.name + " is the host now"); break;
    }
  }
  return out;
}

std::optional<PartyLink::End> PartyLink::TakeEnd() {
  std::optional<End> end = std::move(end_);
  end_.reset();
  return end;
}

launcher::PartyView PartyLink::View() const {
  using Stage = online::Party::Stage;
  launcher::PartyView view;
  view.server = OnServer();
  view.code = code_;
  if (!party_ || party_->GetStage() == Stage::Connecting) {
    if (party_ || looksUp_.valid()) view.state = launcher::PartyView::State::Connecting, view.address = joinAddress_;
    return view;
  }
  view.state = launcher::PartyView::State::Open;
  view.host = party_->IsHost();
  view.most = party_->Room().most;
  view.roomHosts = party_->Room().server;
  if (const std::optional<double> in = party_->StartsIn()) view.startsIn = static_cast<int>(std::ceil(*in));
  view.room = {.most = party_->Room().most, .open = party_->Room().open, .toFinish = party_->Room().toFinish, .nextGame = static_cast<launcher::NextEvent>(party_->Room().nextPlay), .nextMap = static_cast<launcher::NextEvent>(party_->Room().nextCourse), .chat = party_->Room().chat, .name = party_->Room().name};
  view.room.listed = party_->Room().listed == online::Listed::Yes;
  view.sets = party_->Keeps();
  if (const online::PartyMember* m = party_->Find(party_->Room().keeper); m && !view.sets) view.keeper = m->name;
  view.settling = party_->Wishes();
  view.turn = party_->Turn();
  if (const net::PlayerId winner = party_->Picker(online::NextPick::Winner); winner == party_->Me()) view.won = true;
  else if (const online::PartyMember* m = party_->Find(winner); m && winner != party_->HostId()) view.picker = m->name;
  view.address = address_;
  view.gameId = party_->Event().playId;
  view.courseId = party_->Event().courseId;
  view.choices = online::ReadChoices(party_->Event().choices);
  view.eventType = TypeOf(party_->Event().kind, party_->Event().mirrored);
  view.raceOn = party_->RaceOn();
  view.canWatch = party_->CanLookOn() && !party_->AllDone();
  view.opponents = party_->Event().opponents;
  for (const online::PartyMember& m : party_->Members()) {
    if (m.computer) continue;  // there for a race
    const bool riding = view.raceOn && m.races && m.here;
    // Only the server can keep somebody out, and only its host may ask it to.
    const std::optional<platform::NetAddress> at = relay_ && m.id != party_->Me() ? party_->AddressOf(m.id) : std::nullopt;
    view.players.push_back({.name = m.name, .characterId = m.characterId, .me = m.id == party_->Me(), .host = m.id == party_->HostId(), .ready = m.ready, .canPlay = m.canPlay, .riding = riding, .pick = PickOf(m.pick), .games = m.plays, .signal = static_cast<launcher::PartyPlayer::Signal>(m.signal), .ping = m.ping < 0.0f ? -1 : static_cast<int>(m.ping * 1000.0f + 0.5f), .slot = at ? net::RelaySlot(*at).value_or(0) : 0});
  }
  for (const online::Party::Line& l : party_->Chat()) view.chat.push_back({l.name, l.text, l.from == party_->Me()});
  view.chatPasses = party_->ChatPasses();
  view.canSay = party_->CanSay();
  return view;
}

}  // namespace ssx::app
