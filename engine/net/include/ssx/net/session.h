#pragma once

#include "ssx/net/transport.h"

#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ssx::net {

// The biggest packet sent: one that gets through the usual 1500-byte links, VPNs included, in one piece.
inline constexpr size_t kMaxPacket = 1200;
// The biggest message: what is left of a packet with the headers off. Cut up anything bigger before sending it.
inline constexpr size_t kMaxMessage = 1100;
inline constexpr u16 kDefaultPort = 27020;

using PlayerId = u8;
inline constexpr PlayerId kHostId = 0;
inline constexpr PlayerId kNobody = 0xFF;
inline constexpr PlayerId kEveryone = 0xFE;  // to: all the others
inline constexpr PlayerId kLastPlayerId = 0xBF;  // players' ids go up to here; those above are for the application's own use
inline constexpr int kMaxPlayers = kLastPlayerId + 1;  // the ids there are

struct SessionConfig {
  std::string name;  // this machine's player
  // Who can play together: two machines join only when theirs are the same (the program's and the content's version).
  std::string compatibility;
  int maxPlayers = 16;  // the host's: itself included, up to kMaxPlayers
};

struct SessionPlayer {
  PlayerId id = kNobody;
  std::string name;
};

struct SessionEvent {
  enum class Kind { Connected, PlayerJoined, PlayerLeft, Message, Closed } kind;
  PlayerId player = kNobody;  // who joined or left, or who sent the message
  std::vector<u8> data;       // Message
  std::string reason;         // Closed: for the player
};

// A group of machines in one event: a host, and those who joined it (ADR 0006). The others only talk to the host, which
// passes their messages on, so only the host has to be reachable. Not thread-safe; nothing in it waits. Call Update
// often (every frame or more) with a clock in seconds.
class Session {
public:
  enum class State { Connecting, Open, Closed };
  enum class Delivery {
    Reliable,  // arrives, once, in the order sent
    Latest,    // for state sent many times a second: may get lost, and one older than the last that arrived is dropped
  };

  static Session Host(std::unique_ptr<Transport> transport, SessionConfig config);
  static Session Join(std::unique_ptr<Transport> transport, const platform::NetAddress& host, SessionConfig config);
  ~Session();  // leaves
  Session(Session&&) noexcept = default;
  Session& operator=(Session&&) = delete;

  // Reads what arrived, then sends what is due.
  void Update(double now);
  // The next thing that happened, oldest first. False when there is none.
  bool Poll(SessionEvent& event);

  // At most kMaxMessage bytes, to a player or kEveryone. Goes out with the next Update. False when it can't be sent.
  bool Send(PlayerId to, std::span<const u8> data, Delivery delivery);
  // Tells the others and closes.
  void Leave();

  State GetState() const { return state_; }
  bool IsHost() const { return host_; }
  PlayerId LocalId() const { return localId_; }
  const std::vector<SessionPlayer>& Players() const { return players_; }  // this one included
  // There and back in seconds: to the host, or the host's to a player. Nothing until it is known.
  std::optional<double> RoundTrip(PlayerId player) const;

private:
  struct Outgoing {
    std::vector<u8> body;  // a message as it goes into a packet
    u32 sequence = 0;
    double sentAt = -1.0;  // -1: not yet
  };
  struct Peer {
    platform::NetAddress address;
    u64 token = 0;
    PlayerId id = kNobody;
    double lastHeard = 0.0;
    double lastSent = -1.0;
    bool answerDue = false;
    std::optional<double> roundTrip;
    u32 theirTime = 0;       // the last clock value they sent, and when it came, to send back
    double theirTimeAt = -1.0;
    u32 nextSequence = 0;
    std::deque<Outgoing> reliable;           // not known to have arrived yet
    std::vector<std::vector<u8>> latest;     // for the next packets
    u32 expected = 0;                        // their next reliable message
    std::map<u32, std::vector<u8>> waiting;  // reliable ones that came early
    bool overflowed = false;
  };

  Session(std::unique_ptr<Transport> transport, SessionConfig config, bool host);
  void HandlePacket(const platform::NetAddress& from, std::span<const u8> packet);
  void HandleHello(const platform::NetAddress& from, u64 token, std::span<const u8> body);
  void HandleData(Peer& peer, std::span<const u8> body);
  void HandleMessage(Peer& peer, std::span<const u8> body);
  void OpenMessage(Peer& peer, std::span<const u8> body);
  void Deliver(PlayerId from, PlayerId to, std::span<const u8> data, Delivery delivery, u32 latestSequence);
  void Queue(Peer& peer, u8 kind, PlayerId from, PlayerId to, u32 latestSequence, std::span<const u8> data);
  void FlushPeer(Peer& peer);
  void SendHello();
  void SendWelcome(const Peer& peer);
  void SendBare(const platform::NetAddress& to, u64 token, u8 type, std::span<const u8> body);
  bool HasPlayer(PlayerId id) const;
  void AddPlayer(PlayerId id, std::string name);
  void RemovePlayer(PlayerId id);
  void DropPeer(size_t index);
  PlayerId FreeId();
  void Close(std::string reason);

  std::unique_ptr<Transport> transport_;
  SessionConfig config_;
  bool host_ = false;
  State state_ = State::Connecting;
  PlayerId localId_ = kNobody;
  PlayerId lastGivenId_ = kHostId;
  double now_ = 0.0;
  double started_ = -1.0;
  double nextHello_ = 0.0;
  std::vector<SessionPlayer> players_;
  std::vector<Peer> peers_;  // the host's: everybody else; otherwise the host
  std::deque<SessionEvent> events_;
  u32 latestSequence_ = 0;
  std::map<PlayerId, u32> newestLatest_;  // by sender
};

// A player's name as it is shown: valid UTF-8 without control characters, up to 32 bytes; never empty.
std::string CleanPlayerName(std::string_view name);

}  // namespace ssx::net
