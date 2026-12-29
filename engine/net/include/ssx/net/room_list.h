#pragma once

#include "ssx/net/transport.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ssx::net {

// Rooms that machines on the same network tell each other of. Whoever looks for rooms asks everybody on the network; whoever
// hosts one that is to be found answers, and is silent otherwise. Nothing of it leaves the network: other addresses get no
// answer.
struct RoomInfo {
  std::string name, host;     // the room's (may be empty) and its host's, for people
  std::string compatibility;  // SessionConfig::compatibility
  std::string playId, courseId;
  u8 event = 0;               // the application's
  u8 players = 0, most = 0;
  bool racing = false;
  u16 port = 0;               // where its session is
  bool operator==(const RoomInfo&) const = default;
};

// The ports they are asked on, for as many programs on one machine.
inline constexpr u16 kFirstRoomPort = 27016;
inline constexpr int kRoomPorts = 4;

// Answers for one room. `transport` is on one of those ports.
class RoomAnswerer {
public:
  explicit RoomAnswerer(std::unique_ptr<Transport> transport) : transport_(std::move(transport)) {}
  void Update(double now, const RoomInfo& room);

private:
  std::unique_ptr<Transport> transport_;
  double from_ = 0.0;  // the second that the answers in it are counted from
  int answers_ = 0;
};

// Looks for rooms while it is updated. `everybody`: the addresses to ask on, which `kRoomPorts` ports each are added to.
class RoomFinder {
public:
  RoomFinder(std::unique_ptr<Transport> transport, std::vector<u32> everybody, u32 nonce) : transport_(std::move(transport)), everybody_(std::move(everybody)), nonce_(nonce) {}
  struct Found {
    RoomInfo room;
    platform::NetAddress address;  // of its session
    double heard = 0.0;
    int ping = 0;  // ms
  };
  void Update(double now);
  const std::vector<Found>& Rooms() const { return rooms_; }  // in the order they were found
  static constexpr double kAskEvery = 2.0, kForgetAfter = 7.0;  // seconds

private:
  std::unique_ptr<Transport> transport_;
  std::vector<u32> everybody_;
  u32 nonce_;
  double asked_ = -1.0;
  std::vector<Found> rooms_;
};

// Whether an address is of this machine or its own network, and not the internet's.
bool OnThisNetwork(u32 ip);

}  // namespace ssx::net
