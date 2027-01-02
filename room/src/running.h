#pragma once

#include "keeper.h"

#include "ssx/net/relay.h"
#include "ssx/net/room_door.h"
#include "ssx/net/session.h"
#include "ssx/platform/udp.h"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::room {

struct Setup {
  std::string name = "Server room";
  std::string game = "ssx3";  // PartyEvent::playId, at first
  int most = 6;               // players, without the room itself
  online::NextPick nextPlay = online::NextPick::VoteRandom, nextCourse = online::NextPick::VoteRandom;
  EventType event;            // what it keeps to, on every map
  u16 port = net::kDefaultPort;  // of a room that is reached at this machine
};
// "--game ssx3", "--most 6", "--next vote" (for both the game and the map, or "--next-game" and "--next-map" for each) and "--event slopestyle". Of one that is
// said twice the last counts. Says what is wrong; empty: nothing is.
std::string ReadSetup(std::span<const std::string> args, Setup& setup);

// A party that nobody hosts, from its ticket until it is over.
class Room {
public:
  // Null, with `why`, if it can't begin.
  static std::unique_ptr<Room> Open(const net::RelayTicket& ticket, const Setup& setup, std::string& why);
  // One that players reach at this machine's own port, as the server lets them in (SetGuests).
  static std::unique_ptr<Room> OpenHere(u16 port, bool thisMachineOnly, const Setup& setup, std::string& why);
  void SetGuests(std::span<const net::DoorGuest> guests) { if (door_) door_->SetGuests(guests); }
  std::vector<u64> Left() const { return door_ ? door_->Left() : std::vector<u64>{}; }  // whose connections are over, for the server

  // All the time: it waits for a packet, 10 ms at most, and passes on what came. False once it is over (Why).
  bool Update();
  const std::string& Why() const { return why_; }
  bool Ready() const { return !line_ || line_->Answered(); }  // the relay has answered
  // "pick <course> <event>", "event <event>", which the room keeps to from then on, "start", "end" or "chat <0 or 1>". False if it is none of them, or names what there isn't.
  bool Order(std::string_view line);
  bool ChatPasses() const { return party_->ChatPasses(); }
  std::string About() const { return keeper_.About(); }
  Keeper::Listing HowListed() const { return keeper_.HowListed(); }
  int Players() const { return static_cast<int>(party_->Members().size()); }

private:
  Room(platform::UdpSocket& socket, std::shared_ptr<net::RelayLine> line, std::shared_ptr<net::RoomDoor> door, const Setup& setup);

  platform::UdpSocket& socket_;  // the line's
  std::shared_ptr<net::RelayLine> line_;  // one of these two
  std::shared_ptr<net::RoomDoor> door_;
  std::unique_ptr<online::Party> party_;
  Keeper keeper_;
  std::string why_;
};

double Now();  // seconds, of a clock that only goes on

}  // namespace ssx::room
