#pragma once

#include "ssx/net/round_trip.h"
#include "ssx/net/transport.h"

#include <array>
#include <bitset>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ssx::net {

// What the official server gives a player for its relay, for one party. It has to be used within 30 seconds.
struct RelayTicket {
  std::string address;  // "name:port"
  u64 connection = 0;
  u8 slot = 0;          // 0: they host
  std::array<u8, 32> sendKey{}, receiveKey{};
};

inline constexpr size_t kRelayExtra = 34;  // bytes that the relay's packets have more than a session's

// A player's connection to the relay of the official server, which passes a session's packets on: nobody in a party learns
// anybody else's address, and nobody has to open a port. Each packet is sealed between this machine and the relay.
class RelayLine {
public:
  enum class End { None, Over, Removed, Silent, TooMuch, Stopping, Lost };

  RelayLine(std::unique_ptr<Transport> under, const platform::NetAddress& relay, const RelayTicket& ticket);
  ~RelayLine();  // tells the relay
  RelayLine(const RelayLine&) = delete;
  RelayLine& operator=(const RelayLine&) = delete;

  void Update(double now);  // every frame
  End Ended() const { return end_; }
  bool Answered() const { return roundTrip_.Answered(); }
  // To the relay and back, in seconds, once the connection has settled.
  std::optional<double> RoundTrip() const { return roundTrip_.Best(); }

  // `slot`: whom it is for or from. Only the host can reach others than the host.
  void Send(u8 slot, std::span<const u8> packet);
  bool Receive(u8& slot, std::vector<u8>& packet);
  // The host's: who has left the relay, or was removed there, since the last time.
  std::vector<u8> TakeGone() { return std::exchange(gone_, {}); }

private:
  enum class Type : u8 { Data = 1, Alive, Leave, Gone, Closed };
  void Put(Type type, u8 slot, std::span<const u8> contents);
  bool Fresh(u64 counter);  // and notes it

  std::unique_ptr<Transport> under_;
  platform::NetAddress relay_;
  RelayTicket ticket_;
  u64 sent_ = 0, newest_ = 0;
  std::bitset<1024> had_;  // of the counters up to the newest, by their remainder
  double now_ = -1.0, aliveAt_ = -1.0, heard_ = 0.0;
  RoundTripMeter roundTrip_;
  End end_ = End::None;
  std::vector<u8> gone_;  // slots
};

// How far it is to relays that this machine has no ticket for, for a list of parties: each sends a probe back as it came.
class RelayProbe {
public:
  RelayProbe(std::unique_ptr<Transport> under, std::vector<platform::NetAddress> relays, u64 nonce);
  bool Update(double now);  // often, for a second at most; false once there is nothing more to wait for
  std::optional<double> RoundTrip(size_t relay) const { return best_[relay]; }  // the quickest, in seconds

private:
  static constexpr int kTries = 3;
  std::unique_ptr<Transport> under_;
  std::vector<platform::NetAddress> relays_;
  u64 nonce_;
  double began_ = -1.0;
  std::vector<double> sent_;  // by try
  std::vector<std::optional<double>> best_;
  std::vector<int> came_;  // of each relay, a bit for each try
};

// The session's side of it. The players have made-up addresses, by their slots; the host's is RelayHost().
std::unique_ptr<Transport> MakeRelayTransport(std::shared_ptr<RelayLine> line);
platform::NetAddress RelayHost();
platform::NetAddress RelayAddress(u8 slot);
std::optional<u8> RelaySlot(const platform::NetAddress& address);

}  // namespace ssx::net
