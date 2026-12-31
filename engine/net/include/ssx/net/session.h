#pragma once

#include "ssx/net/round_trip.h"
#include "ssx/net/transport.h"

#include <deque>
#include <functional>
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
  bool open = true;     // the host's: whether anybody new is let in
  // Whether this machine goes on with the others who want that, too, when the host is gone, and may become the host itself.
  // Only among those is anybody but the host told where a machine can be reached: its address on the network.
  bool goesOn = false;
};

struct SessionPlayer {
  PlayerId id = kNobody;
  std::string name;
};

struct SessionEvent {
  enum class Kind { Connected, PlayerJoined, PlayerLeft, Message, HostChanged, Closed } kind;
  PlayerId player = kNobody;  // who joined or left, who sent the message, or who is the host now
  std::vector<u8> data;       // Message
  std::string reason;         // Closed: for the player
};

// A group of machines in one event: a host, and those who joined it (ADR 0006). The others only talk to the host, which
// passes their messages on, so only the host has to be reachable. Who loses the connection for less than kSilenceTimeout keeps
// their place, and what was sent to them reliably still arrives. When the host is gone for good, those who want to
// (SessionConfig::goesOn) go on with the first of them as the host: what was on its way then may be lost. Not thread-safe; nothing in it waits. Call Update
// often (every frame or more) with a clock in seconds.
class Session {
public:
  enum class State { Connecting, Open, Closed };
  enum class Delivery {
    Reliable,  // arrives, once, in the order sent
    Latest,    // for state sent many times a second: may get lost, and one older than the last that arrived is dropped
  };

  static constexpr double kSilenceTimeout = 45.0;  // seconds until somebody who isn't heard of is given up
  static constexpr double kQuietAfter = 3.0;       // and until their connection is taken for lost for now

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
  // The host's: asked before a Latest message, its own or one it passes on, goes out to one player. False leaves it out for
  // them, for state that they can do with less of.
  using Filter = std::function<bool(PlayerId to, std::span<const u8> data)>;
  void SetFilter(Filter filter) { filter_ = std::move(filter); }
  // The host's: asked about every message that somebody else sends, to all or to one. False drops it for everybody, for good.
  using Gate = std::function<bool(PlayerId from, std::span<const u8> data)>;
  void SetGate(Gate gate) { gate_ = std::move(gate); }
  // The host's: somebody is gone, as whatever carries the packets knows. Nobody waits for them any more.
  void Drop(const platform::NetAddress& address);
  std::optional<platform::NetAddress> AddressOf(PlayerId id) const;  // the host's, of another's
  // Tells the others and closes.
  void Leave();

  State GetState() const { return state_; }
  bool IsHost() const { return host_; }
  PlayerId HostId() const { return hostId_; }  // kHostId, until another takes over
  void SetGoesOn(bool on);                     // SessionConfig::goesOn, at any time
  // SessionConfig::maxPlayers and open, at any time. Whoever is in already stays, however many they are.
  void SetRoom(int maxPlayers, bool open);
  PlayerId LocalId() const { return localId_; }
  const std::vector<SessionPlayer>& Players() const { return players_; }  // this one included
  // There and back in seconds: to the host, or the host's to a player. Nothing until it is known.
  std::optional<double> RoundTrip(PlayerId player) const;
  // The part of the packets that got lost lately on the way to them or from them, 0 to 1: as RoundTrip, only the host's.
  float Loss(PlayerId player) const;
  // For how many seconds nothing has come from them, and whether that is too long. For the host that is everybody: the others
  // only know it of the host.
  double QuietFor(PlayerId player) const;
  bool Quiet(PlayerId player) const { return QuietFor(player) > kQuietAfter; }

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
    std::optional<double> roundTrip;  // evened out, for when to send again
    RoundTripMeter quickest;          // for who wants to know
    u32 theirTime = 0;       // the last clock value they sent, and when it came, to send back
    double theirTimeAt = -1.0;
    u32 nextSequence = 0;
    std::deque<Outgoing> reliable;           // not known to have arrived yet
    std::vector<std::vector<u8>> latest;     // for the next packets
    u32 expected = 0;                        // their next reliable message
    std::map<u32, std::vector<u8>> waiting;  // reliable ones that came early
    bool overflowed = false;
    bool goesOn = false;                     // theirs, at the host
    u32 packetsSent = 0;
    // Of their packets: the newest number, how many came since the count began and from which number on, and what that made.
    u32 newest = 0, came = 0, countedFrom = 0;
    double countedSince = -1.0;
    float lost = 0.0f, lostThere = 0.0f;     // of theirs here, and of this machine's there as they say
  };
  // Who goes on without the host, by their ids, as the host last said.
  struct Heir {
    PlayerId id = kNobody;
    platform::NetAddress address;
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
  void SendHeirs();
  void ReadHeirs(std::span<const u8> data);
  void HostGone(std::string why);
  void LookForHost();
  void HandleGoOn(const platform::NetAddress& from, u64 token, std::span<const u8> body);
  void TakeOver();
  void SendTaken(const Peer& peer);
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
  double flushed_ = -1.0;
  double started_ = -1.0;
  double nextHello_ = 0.0;
  std::vector<SessionPlayer> players_;
  Filter filter_;
  Gate gate_;
  std::vector<Peer> peers_;  // the host's: everybody else; otherwise the host
  std::deque<SessionEvent> events_;
  u32 latestSequence_ = 0;
  std::map<PlayerId, u32> newestLatest_;  // by sender
  PlayerId hostId_ = kHostId;
  std::vector<Heir> heirs_;
  u64 heirsSecret_ = 0;       // what those tell each other by
  double hostGone_ = -1.0;    // since when, while another is looked for
  double nextLook_ = 0.0;
  bool saidSo_ = false;       // the host did, rather than going quiet
  bool othersLook_ = false;   // another who goes on has lost the host as well
  double tookOver_ = -1.0;    // when this machine did
  std::vector<PlayerId> gone_;  // since then
};

// A player's name as it is shown: valid UTF-8 without control characters, up to 32 bytes; never empty.
std::string CleanPlayerName(std::string_view name);
// Any text that others see, likewise, up to so many bytes; may be empty.
std::string CleanText(std::string_view text, size_t mostBytes);

}  // namespace ssx::net
