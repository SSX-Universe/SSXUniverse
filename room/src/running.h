#pragma once

#include "keeper.h"

#include "ssx/net/relay.h"
#include "ssx/platform/udp.h"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ssx::room {

struct Setup {
  std::string name = "Server room";
  std::string game = "ssx3";  // PartyEvent::playId, at first
  int most = 6;               // players, without the room itself
  online::NextPick next = online::NextPick::Vote;
};
// "--game ssx3", "--most 6" and "--next vote", in any order. Says what is wrong; empty: nothing is.
std::string ReadSetup(std::span<const std::string> args, Setup& setup);

// A party that nobody hosts, from its ticket until it is over.
class Room {
public:
  // Null, with `why`, if it can't begin.
  static std::unique_ptr<Room> Open(const net::RelayTicket& ticket, const Setup& setup, std::string& why);

  // All the time: it waits for a packet, 10 ms at most, and passes on what came. False once it is over (Why).
  bool Update();
  const std::string& Why() const { return why_; }
  bool Ready() const { return line_->Answered(); }  // the relay has answered
  std::optional<double> RoundTrip() const { return line_->RoundTrip(); }  // to the relay, in seconds
  // "pick <course> <event>", "start" or "end". False if it is none of them, or names what there isn't.
  bool Order(std::string_view line);
  std::string About() const { return keeper_.About(); }
  int Players() const { return static_cast<int>(party_->Members().size()); }

private:
  Room(platform::UdpSocket& socket, std::shared_ptr<net::RelayLine> line, const Setup& setup);

  platform::UdpSocket& socket_;  // the line's
  std::shared_ptr<net::RelayLine> line_;
  std::unique_ptr<online::Party> party_;
  Keeper keeper_;
  std::string why_;
};

double Now();  // seconds, of a clock that only goes on

}  // namespace ssx::room
