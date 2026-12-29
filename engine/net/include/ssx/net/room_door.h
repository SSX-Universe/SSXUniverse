#pragma once

#include "ssx/net/fresh_counters.h"
#include "ssx/net/transport.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ssx::net {

// Somebody whom the official server lets into a room that is reached directly.
struct DoorGuest {
  u8 slot = 0;  // kDoorServer: the server itself, which only looks whether the room can be reached
  u64 connection = 0;
  std::array<u8, 32> sendKey{}, receiveKey{};  // of the room's
};
inline constexpr u8 kDoorServer = 255;

// The port of a room on somebody's own machine: it does for its players what the server's relay does for a party's, so that they
// need nothing else than with that one. It takes, and answers, only packets sealed with the key of somebody who was let in: to
// anybody else there is nothing here. The session has the players by RelayAddress(slot).
class RoomDoor final : public Transport {
public:
  explicit RoomDoor(std::unique_ptr<Transport> under) : under_(std::move(under)) {}
  ~RoomDoor() override;  // tells them that it is over
  RoomDoor(const RoomDoor&) = delete;
  RoomDoor& operator=(const RoomDoor&) = delete;

  void SetGuests(std::span<const DoorGuest> guests);  // all of them; who isn't among them any more was put out
  void Update(double now);
  void Send(const platform::NetAddress& to, std::span<const u8> packet) override;
  bool Receive(platform::NetAddress& from, std::vector<u8>& packet) override;
  // The slots of who has gone since the last time.
  std::vector<u8> TakeGone() { return std::exchange(gone_, {}); }
  // The connections that are over and that the server still has.
  std::vector<u64> Left() const;

private:
  struct Guest {
    DoorGuest who;
    std::optional<platform::NetAddress> at;  // where their latest genuine packet came from
    u64 sent = 0, newest = 0;
    FreshCounters had;
    double heard = 0.0;
    bool left = false;
  };
  void Put(Guest& g, u8 type, std::span<const u8> contents);
  void Lose(Guest& g);

  std::unique_ptr<Transport> under_;
  std::vector<Guest> guests_;
  std::vector<u8> gone_;
  double now_ = -1.0;
  int budget_ = 0;  // packets to look at until the next Update, so that a flood doesn't stop everything else
};

}  // namespace ssx::net
