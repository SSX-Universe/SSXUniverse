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
      if (error != std::errc() || at != value.data() + value.size() || setup.most < 2 || setup.most > online::Party::kMostPlayers - 1) return "--most is out of range";
    } else if (name == "--next") {
      if (value == "vote") setup.next = online::NextPick::Vote;
      else if (value == "random") setup.next = online::NextPick::VoteRandom;
      else if (value == "pick") setup.next = online::NextPick::Host;
      else return "--next is vote, random or pick";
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
  return std::unique_ptr<Room>(new Room(same, std::move(line), setup));
}

Room::Room(platform::UdpSocket& socket, std::shared_ptr<net::RelayLine> line, const Setup& setup)
    : socket_(socket), line_(std::move(line)), party_(online::Party::Host(net::MakeRelayTransport(line_), setup.name, online::PartyCompatibility())),
      keeper_(*party_, setup, std::random_device{}()) {}

bool Room::Update() {
  socket_.Wait(0.01);  // what came is passed on at once
  const double now = Now();
  line_->Update(now);
  party_->Update(now);
  for (const u8 slot : line_->TakeGone()) party_->Drop(net::RelayAddress(slot));
  if (line_->Ended() != net::RelayLine::End::None) return why_ = "the relay ended it", false;
  if (party_->GetStage() == online::Party::Stage::Closed) return why_ = "the party closed", false;
  keeper_.Update(now);
  return true;
}

bool Room::Order(std::string_view line) {
  std::istringstream in{std::string(line)};
  std::string what, course, event;
  in >> what >> course >> event;
  if (what == "pick") return keeper_.Pick(course, event);
  if (what == "start") return keeper_.Start(), true;
  if (what == "end") return keeper_.End(), true;
  return false;
}

}  // namespace ssx::room
