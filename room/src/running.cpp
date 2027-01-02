#include "running.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <random>
#include <sstream>
#include <utility>
#include <vector>

namespace ssx::room {

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

std::string ReadSetup(std::span<const std::string> args, Setup& setup) {
  for (size_t i = 0; i < args.size(); i += 2) {
    if (i + 1 == args.size()) return "an option without its value";
    const std::string &name = args[i], &value = args[i + 1];
    if (name == "--game") {
      if (std::find(AllGames().begin(), AllGames().end(), value) == AllGames().end()) return "no such game";
      setup.game = value;
    } else if (name == "--most") {
      const auto [at, error] = std::from_chars(value.data(), value.data() + value.size(), setup.most);
      if (error != std::errc() || at != value.data() + value.size() || setup.most < 2 || setup.most > online::Party::kMostPlayers) return "--most is out of range";
    } else if (name == "--next" || name == "--next-game" || name == "--next-map") {
      if (value != "vote" && value != "random" && value != "pick") return name + " is vote, random or pick";
      const online::NextPick next = value == "vote" ? online::NextPick::Vote : value == "random" ? online::NextPick::VoteRandom : online::NextPick::Host;
      if (name != "--next-map") setup.nextPlay = next;
      if (name != "--next-game") setup.nextCourse = next;
    } else if (name == "--event") {
      const std::optional<EventType> event = EventNamed(value);
      if (!event) return "--event is race, slopestyle, mirror-race, mirror-slopestyle, freeride, knockdown or time-challenge";
      setup.event = *event;
    } else if (name == "--port") {
      int port = 0;
      const auto [at, error] = std::from_chars(value.data(), value.data() + value.size(), port);
      if (error != std::errc() || at != value.data() + value.size() || port < 1024 || port > 65535) return "--port is a number from 1024 to 65535";
      setup.port = static_cast<u16>(port);
    } else return "an unknown option";
  }
  return {};
}

std::unique_ptr<Room> Room::Open(const net::RelayTicket& ticket, const Setup& setup, std::string& why) {
  const std::optional<platform::NetAddress> at = platform::ResolveAddress(ticket.address, 0);
  if (!at || at->port == 0) return why = "the relay's address can't be found", nullptr;
  std::unique_ptr<platform::UdpSocket> socket = platform::OpenUdpSocket(0, at->ip >> 24 == 127);
  if (!socket) return why = "no network", nullptr;
  platform::UdpSocket& same = *socket;
  auto line = std::make_shared<net::RelayLine>(net::MakeUdpTransport(std::move(socket)), *at, ticket);
  line->Update(Now());
  return std::unique_ptr<Room>(new Room(same, std::move(line), nullptr, setup));
}

std::unique_ptr<Room> Room::OpenHere(u16 port, bool thisMachineOnly, const Setup& setup, std::string& why) {
  std::unique_ptr<platform::UdpSocket> socket = platform::OpenUdpSocket(port, thisMachineOnly);
  if (!socket) return why = "UDP port " + std::to_string(port) + " is in use. Give it another one with --port", nullptr;
  platform::UdpSocket& same = *socket;
  auto door = std::make_shared<net::RoomDoor>(net::MakeUdpTransport(std::move(socket)));
  door->Update(Now());
  return std::unique_ptr<Room>(new Room(same, nullptr, std::move(door), setup));
}

namespace {

// The party owns its way out, and the room looks after the door as well.
class ThroughDoor final : public net::Transport {
public:
  explicit ThroughDoor(std::shared_ptr<net::RoomDoor> door) : door_(std::move(door)) {}
  void Send(const platform::NetAddress& to, std::span<const u8> packet) override { door_->Send(to, packet); }
  bool Receive(platform::NetAddress& from, std::vector<u8>& packet) override { return door_->Receive(from, packet); }

private:
  std::shared_ptr<net::RoomDoor> door_;
};

std::unique_ptr<net::Transport> WayOut(const std::shared_ptr<net::RelayLine>& line, const std::shared_ptr<net::RoomDoor>& door) {
  return line ? net::MakeRelayTransport(line) : std::make_unique<ThroughDoor>(door);
}

}  // namespace

Room::Room(platform::UdpSocket& socket, std::shared_ptr<net::RelayLine> line, std::shared_ptr<net::RoomDoor> door, const Setup& setup)
    : socket_(socket), line_(std::move(line)), door_(std::move(door)), party_(online::Party::Host(WayOut(line_, door_), setup.name, online::PartyCompatibility())),
      keeper_(*party_, setup, std::random_device{}()) {}

bool Room::Update() {
  socket_.Wait(0.01);  // what came is passed on at once
  const double now = Now();
  if (line_) line_->Update(now);
  else door_->Update(now);
  party_->Update(now);
  for (const u8 slot : line_ ? line_->TakeGone() : door_->TakeGone()) party_->Drop(net::RelayAddress(slot)), keeper_.Gone(net::RelayAddress(slot));
  if (line_ && line_->Ended() != net::RelayLine::End::None) return why_ = "the relay ended it", false;
  if (party_->GetStage() == online::Party::Stage::Closed) return why_ = "the party closed", false;
  keeper_.Update(now);
  return true;
}

bool Room::Order(std::string_view line) {
  std::istringstream in{std::string(line)};
  std::string what, course, event;
  in >> what >> course >> event;
  if (what == "pick") return keeper_.Pick(course, event);
  if (what == "event") return keeper_.KeepTo(course);
  if (what == "start") return keeper_.Start(), true;
  if (what == "end") return keeper_.End(), true;
  if (what == "chat" && event.empty() && (course == "0" || course == "1")) return party_->SetChatPasses(course == "1"), true;
  if (what == "owner" || what == "keeper") {
    const auto number = [](const std::string& text, int least, int most) -> std::optional<int> {
      int n = 0;
      const auto [at, error] = std::from_chars(text.data(), text.data() + text.size(), n);
      return error == std::errc() && at == text.data() + text.size() && n >= least && n <= most ? std::optional(n) : std::nullopt;
    };
    const std::optional<int> slot = number(course, what == "keeper" ? 0 : 1, 254);
    const std::optional<int> size = event.empty() ? kMostOnServer : number(event, 2, online::Party::kMostPlayers);
    if (!slot || !size) return false;
    if (*slot == 0) return keeper_.TakeControl(std::nullopt, 0), true;
    const platform::NetAddress whose = net::RelayAddress(static_cast<u8>(*slot));
    return what == "owner" ? keeper_.SetOwner(whose, *size) : keeper_.TakeControl(whose, *size), true;
  }
  return false;
}

}  // namespace ssx::room
