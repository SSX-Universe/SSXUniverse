#include "party_link.h"

#include "event_types.h"

#include "ssx/core/log.h"
#include "ssx/platform/time.h"
#include "ssx/platform/udp.h"

#include <chrono>
#include <thread>

namespace ssx::app {
namespace {

// Raise it when what a party sends changes (online/src/party.cpp, online/src/rider_wire.cpp): only the same play together.
constexpr const char* kCompatibility = "ssx-universe party 29";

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
  const platform::NetAddress here = platform::LocalNetworkAddress(socket->Port()).value_or(platform::NetAddress{0x7F000001, socket->Port()});
  address_ = platform::ToString(here);
  log::Info("SSX Online: hosting a party on UDP port {}", here.port);
  party_ = online::Party::Host(Transport(std::move(socket)), name, kCompatibility);
}

void PartyLink::Join(const std::string& address, const std::string& name) {
  Leave();
  name_ = name;
  joinAddress_ = address;
  joining_ = true;
  // On a thread nobody waits for: looking a name up can take the system many seconds.
  std::promise<std::optional<platform::NetAddress>> found;
  looksUp_ = found.get_future();
  std::thread([address, found = std::move(found)]() mutable { found.set_value(platform::ResolveAddress(address, net::kDefaultPort)); }).detach();
}

void PartyLink::Leave() {
  party_.reset();  // tells the others
  looksUp_ = {};
  joining_ = false;
  address_.clear();
  end_.reset();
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
    if (!host) return Fail("There is no such address: " + joinAddress_);
    std::unique_ptr<platform::UdpSocket> socket = platform::OpenUdpSocket(0, loopbackOnly_);
    if (!socket) return Fail("The network could not be opened.");
    party_ = online::Party::Join(Transport(std::move(socket)), *host, name_, kCompatibility);
  }
  if (!party_) return;
  party_->Update(now);
  if (party_->GetStage() == online::Party::Stage::Closed) return Fail(party_->WhyClosed());
  if (party_->GetStage() != online::Party::Stage::Connecting) joining_ = false;
}

std::optional<PartyLink::End> PartyLink::TakeEnd() {
  std::optional<End> end = std::move(end_);
  end_.reset();
  return end;
}

launcher::PartyView PartyLink::View() const {
  using Stage = online::Party::Stage;
  launcher::PartyView view;
  if (!party_ || party_->GetStage() == Stage::Connecting) {
    if (party_ || looksUp_.valid()) view.state = launcher::PartyView::State::Connecting, view.address = joinAddress_;
    return view;
  }
  view.state = launcher::PartyView::State::Open;
  view.host = party_->IsHost();
  view.most = online::Party::kMostPlayers;
  view.address = address_;
  view.gameId = party_->Event().playId;
  view.courseId = party_->Event().courseId;
  view.choices = online::ReadChoices(party_->Event().choices);
  view.eventType = TypeOf(party_->Event().kind, party_->Event().mirrored);
  view.raceOn = party_->RaceOn();
  view.opponents = party_->Event().opponents;
  for (const online::PartyMember& m : party_->Members()) {
    if (m.computer) continue;  // there for a race
    const bool riding = view.raceOn && m.races && m.here;
    view.players.push_back({.name = m.name, .characterId = m.characterId, .me = m.id == party_->Me(), .host = m.id == net::kHostId, .ready = m.ready, .canPlay = m.canPlay, .riding = riding});
  }
  return view;
}

}  // namespace ssx::app
