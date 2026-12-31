// The protocol. Every packet: "SSXO", the protocol's version (u16), a type (u8) and the connection's token (u64), a
// random number the joining side picks, so that somebody who can't see the packets can't speak for either side.
//   Hello    name, compatibility: asks to join, repeated until it is answered
//   Welcome  the new player's id, the host's id and name
//   Refuse   why (u8)
//   Data     the next reliable message expected (u32: all before it arrived), the sender's clock in ms (u32), the last
//            clock value it got (u32) and how long ago in ms (u16, 0xFFFF: none yet), the packet's number (u32), how many of
//            the other's lately got lost (u8, 255: all); then messages, each with its size
//            (u16) in front: kind (u8), sequence (u32), from (u8), to (u8), the contents
//   Bye      leaves
// When the host is gone, between those who wanted to go on, who know each other and a secret from it (Heirs):
//   GoOn     that secret (u64), the sender's id: to the one who should be the host now, repeated until it is answered
//   Taken    the new host's id: it has taken over, and both begin to count their messages again
#include "ssx/net/session.h"

#include "ssx/core/log.h"
#include "ssx/net/wire.h"

#include <algorithm>
#include <random>
#include <utility>

namespace ssx::net {
namespace {

constexpr u32 kMagic = 0x4F585353;  // "SSXO"
constexpr u16 kProtocol = 2;
enum : u8 { kHello = 1, kWelcome = 2, kRefuse = 3, kData = 4, kBye = 5, kGoOn = 6, kTaken = 7 };
enum : u8 { kRefusedFull = 1, kRefusedVersion = 2, kRefusedClosed = 3 };
// From a player to players, or the host's word on who is there (contents: the id; for a newcomer then the name), or on who goes
// on without it (a secret, u64, then the id, address and port of each; nothing for whoever doesn't), which a player asks for (u8).
enum : u8 { kMessage = 0, kMessageLatest = 1, kJoined = 2, kLeft = 3, kHeirs = 4, kWantsHeirs = 5 };

constexpr double kHelloEvery = 0.25;
constexpr double kJoinTimeout = 8.0;
constexpr double kHostGoneAfter = 10.0;   // long enough for a machine that is loading; then who goes on looks for another host
constexpr double kLookEvery = 0.25;
constexpr double kEachHeir = 3.0;         // seconds one has to answer before the next is asked
constexpr double kComesAlong = 10.0;      // and for the others to get to a new host
constexpr double kMovesAfter = 1.0;       // quiet for this long, somebody may go on from another address (a network changed)
constexpr double kCountsFor = 2.0;        // seconds of packets for how many get lost
constexpr double kReplaceAfter = 2.0;     // a program started again takes over its old place once that has gone quiet
constexpr double kKeepAliveEvery = 0.1;
constexpr int kWindow = 256;              // reliable messages on their way at once
constexpr size_t kMaxBacklog = 4096;      // reliable messages waiting for somebody too slow to keep in the event
constexpr int kPacketsPerFlush = 32;
constexpr size_t kMaxNameBytes = 32;
constexpr size_t kMaxCompatibilityBytes = 256;
constexpr size_t kBodyHeader = 1 + 4 + 1 + 1;  // of a message, after its size
constexpr size_t kPacketHeader = 4 + 2 + 1 + 8;
constexpr size_t kDataHeader = 4 + 4 + 4 + 2 + 4 + 1;
static_assert(kPacketHeader + kDataHeader + 2 + kBodyHeader + kMaxMessage <= kMaxPacket);

u64 RandomToken() {
  std::random_device random;
  return (static_cast<u64>(random()) << 32) | random();
}

u32 Milliseconds(double seconds) { return static_cast<u32>(static_cast<u64>(seconds * 1000.0)); }

// How far a is past b. Sequence numbers wrap around.
i32 Ahead(u32 a, u32 b) { return static_cast<i32>(a - b); }

void PutHeader(Writer& w, u8 type, u64 token) {
  w.U32(kMagic);
  w.U16(kProtocol);
  w.U8(type);
  w.U64(token);
}

// Whether a name can show it: not half of a surrogate pair, a C1 control or one that changes the text's direction.
bool CanShow(u32 code) {
  return code <= 0x10FFFF && !(code >= 0xD800 && code < 0xE000) && !(code < 0x20 || (code >= 0x7F && code < 0xA0)) &&
         !(code >= 0x200B && code <= 0x200F) && !(code >= 0x2028 && code <= 0x202E) && !(code >= 0x2066 && code <= 0x2069);
}

// The UTF-8 character at text[at], or a length of 0 when there is no valid one.
struct Character {
  u32 code = 0;
  size_t length = 0;
};
Character ReadCharacter(std::string_view text, size_t at) {
  const u8 c = static_cast<u8>(text[at]);
  if (c < 0x80) return {c, 1};
  const size_t length = c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
  if (length == 0 || at + length > text.size()) return {};
  u32 code = c & (0x7Fu >> length);
  for (size_t i = 1; i < length; ++i) {
    const u8 next = static_cast<u8>(text[at + i]);
    if ((next & 0xC0) != 0x80) return {};
    code = (code << 6) | (next & 0x3Fu);
  }
  if ((length == 3 && code < 0x800) || (length == 4 && code < 0x10000)) return {};  // longer than it needs to be
  return {code, length};
}

}  // namespace

std::string CleanPlayerName(std::string_view name) {
  std::string out = CleanText(name, kMaxNameBytes);
  return out.empty() ? "Player" : out;
}

std::string CleanText(std::string_view name, size_t mostBytes) {
  std::string out;
  for (size_t i = 0; i < name.size();) {
    const Character c = ReadCharacter(name, i);
    if (c.length == 0) {
      ++i;
      continue;
    }
    if (CanShow(c.code) && !(out.empty() && c.code == ' ')) {
      if (out.size() + c.length > mostBytes) break;
      out.append(name.substr(i, c.length));
    }
    i += c.length;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

Session::Session(std::unique_ptr<Transport> transport, SessionConfig config, bool host)
    : transport_(std::move(transport)), config_(std::move(config)), host_(host) {
  config_.name = CleanPlayerName(config_.name);
  config_.maxPlayers = std::clamp(config_.maxPlayers, 1, kMaxPlayers);
  if (config_.compatibility.size() > kMaxCompatibilityBytes) config_.compatibility.resize(kMaxCompatibilityBytes);
}

Session Session::Host(std::unique_ptr<Transport> transport, SessionConfig config) {
  Session s(std::move(transport), std::move(config), true);
  s.state_ = State::Open;
  s.localId_ = kHostId;
  s.players_.push_back({kHostId, s.config_.name});
  return s;
}

Session Session::Join(std::unique_ptr<Transport> transport, const platform::NetAddress& host, SessionConfig config) {
  Session s(std::move(transport), std::move(config), false);
  Peer peer;
  peer.address = host;
  peer.token = RandomToken();
  peer.id = kHostId;
  s.peers_.push_back(std::move(peer));
  return s;
}

Session::~Session() { Leave(); }

bool Session::Poll(SessionEvent& event) {
  if (events_.empty()) return false;
  event = std::move(events_.front());
  events_.pop_front();
  return true;
}

float Session::Loss(PlayerId player) const {
  for (const Peer& p : peers_) {
    if (p.id == player) return std::max(p.lost, p.lostThere);
  }
  return 0.0f;
}

double Session::QuietFor(PlayerId player) const {
  if (state_ != State::Open || player == localId_) return 0.0;
  for (const Peer& p : peers_) {
    if (p.id == player) return now_ - p.lastHeard + (hostGone_ >= 0.0 && saidSo_ ? kQuietAfter : 0.0);
  }
  return host_ && tookOver_ >= 0.0 && HasPlayer(player) ? now_ - tookOver_ : 0.0;  // hasn't come along to the new host yet
}

std::optional<double> Session::RoundTrip(PlayerId player) const {
  for (const Peer& p : peers_) {
    if (p.id == player) return p.quickest.Best();
  }
  return std::nullopt;
}

void Session::Leave() {
  if (!transport_ || state_ == State::Closed) return;
  // Twice, as nobody answers it; somebody who gets neither notices the silence.
  for (int i = 0; i < 2; ++i) {
    for (const Peer& p : peers_) SendBare(p.address, p.token, kBye, {});
  }
  peers_.clear();
  players_.clear();
  state_ = State::Closed;
}

void Session::Close(std::string reason) {
  if (state_ == State::Closed) return;
  Leave();
  events_.push_back({SessionEvent::Kind::Closed, kNobody, {}, std::move(reason)});
}

void Session::Update(double now) {
  if (state_ == State::Closed) return;
  now_ = now;
  if (started_ < 0.0) started_ = now;
  for (Peer& peer : peers_) peer.quickest.Look(now);

  platform::NetAddress from;
  std::vector<u8> packet;
  while (state_ != State::Closed && transport_->Receive(from, packet)) HandlePacket(from, packet);
  if (state_ == State::Closed) return;

  if (state_ == State::Connecting) {
    if (now - started_ > kJoinTimeout) {
      Close("The host did not answer");
    } else if (now >= nextHello_) {
      nextHello_ = now + kHelloEvery;
      SendHello();
    }
    return;
  }

  if (hostGone_ >= 0.0) {
    LookForHost();
    return;
  }
  if (!host_ && !heirs_.empty() && now - peers_[0].lastHeard > kHostGoneAfter) {
    HostGone("The connection to the host was lost");
    return;
  }
  if (tookOver_ >= 0.0 && now - tookOver_ > kComesAlong) {
    tookOver_ = -1.0;
    const std::vector<SessionPlayer> players = players_;
    for (const SessionPlayer& player : players) {
      if (player.id == localId_ || std::ranges::any_of(peers_, [&](const Peer& p) { return p.id == player.id; })) continue;
      for (Peer& p : peers_) Queue(p, kLeft, localId_, p.id, 0, {&player.id, 1});
      RemovePlayer(player.id);
    }
    heirs_.clear();
    heirsSecret_ = 0;  // another one for those who are here now
    SendHeirs();
  }
  for (size_t i = peers_.size(); i-- > 0;) {
    const bool silent = now - peers_[i].lastHeard > kSilenceTimeout;
    if (!silent && !peers_[i].overflowed) continue;
    log::Warn("Network: {} {}", platform::ToString(peers_[i].address), silent ? "went quiet" : "can't keep up");
    if (!host_) {
      Close("The connection to the host was lost");
      return;
    }
    DropPeer(i);
  }
  // To many at once, word that comes in from one after the other goes on together, or it would be a packet each time.
  constexpr size_t kMany = 8;
  constexpr double kTogether = 0.015;
  if (peers_.size() > kMany && now_ >= flushed_ && now_ - flushed_ < kTogether) return;
  flushed_ = now_;
  for (Peer& p : peers_) FlushPeer(p);
}

bool Session::Send(PlayerId to, std::span<const u8> data, Delivery delivery) {
  if (state_ != State::Open || data.size() > kMaxMessage || to == localId_) return false;
  if (to != kEveryone && !HasPlayer(to)) return false;
  const u8 kind = delivery == Delivery::Latest ? kMessageLatest : kMessage;
  const u32 sequence = delivery == Delivery::Latest ? ++latestSequence_ : 0;
  for (Peer& p : peers_) {
    if (!host_ || to == kEveryone || to == p.id) Queue(p, kind, localId_, to, sequence, data);
  }
  return true;
}

void Session::HandlePacket(const platform::NetAddress& from, std::span<const u8> packet) {
  Reader r(packet);
  const u32 magic = r.U32();
  const u16 protocol = r.U16();
  const u8 type = r.U8();
  const u64 token = r.U64();
  if (!r.Ok() || magic != kMagic) return;
  const std::span<const u8> body = packet.subspan(kPacketHeader);
  if (host_ && type == kHello) {
    if (protocol != kProtocol) {
      const u8 why = kRefusedVersion;
      SendBare(from, token, kRefuse, {&why, 1});
      return;
    }
    HandleHello(from, token, body);
    return;
  }
  if (type == kGoOn && protocol == kProtocol) {
    HandleGoOn(from, token, body);
    return;
  }
  if (type == kTaken && protocol == kProtocol && !host_ && hostGone_ >= 0.0 && !peers_.empty() && peers_[0].token == token) {
    Reader t(body);
    const PlayerId id = t.U8();
    const auto heir = std::ranges::find_if(heirs_, [&](const Heir& h) { return h.id == id && h.address == from; });
    if (!t.Ok() || id == localId_ || heir == heirs_.end()) return;
    Peer peer;
    peer.address = from, peer.token = token, peer.id = id, peer.lastHeard = now_;
    peers_.clear();
    peers_.push_back(std::move(peer));
    const PlayerId before = std::exchange(hostId_, id);
    hostGone_ = -1.0;
    heirs_.clear();
    RemovePlayer(before);
    if (config_.goesOn) SetGoesOn(true);
    log::Info("Network: player {} is the host now", id);
    events_.push_back({SessionEvent::Kind::HostChanged, id, {}, {}});
    return;
  }
  const auto found = std::ranges::find_if(peers_, [&](const Peer& p) {
    // Whoever knows the token is who they were, but only word of somebody who has gone quiet is taken from elsewhere.
    return p.token == token && (p.address == from || (host_ && type == kData && protocol == kProtocol && now_ - p.lastHeard > kMovesAfter));
  });
  if (found == peers_.end()) return;
  if (found->address != from) {
    log::Info("Network: {} goes on from {}", platform::ToString(found->address), platform::ToString(from));
    found->address = from;
    SendHeirs();
  }
  // Understood from any version, so this part of the protocol must stay as it is.
  if (!host_ && type == kRefuse && state_ == State::Connecting) {
    Reader why(body);
    const u8 reason = why.U8();
    Close(reason == kRefusedFull ? "The event is full" : reason == kRefusedClosed ? "The host isn't letting anybody else in" : "The host has another version of the game or its content");
    return;
  }
  if (protocol != kProtocol) return;
  found->lastHeard = now_;
  switch (type) {
    case kWelcome: {
      if (host_ || state_ != State::Connecting) return;
      Reader w(body);
      const PlayerId id = w.U8(), host = w.U8();
      const std::string name = w.Text();
      if (!w.Ok() || id == host || id > kLastPlayerId || host > kLastPlayerId) return;
      localId_ = id;
      hostId_ = found->id = host;
      state_ = State::Open;
      players_ = {{host, CleanPlayerName(name)}, {id, config_.name}};
      if (config_.goesOn) SetGoesOn(true);
      events_.push_back({SessionEvent::Kind::Connected, id, {}, {}});
      return;
    }
    case kData:
      if (state_ == State::Open) HandleData(*found, body);
      return;
    case kBye:
      if (host_) {
        DropPeer(static_cast<size_t>(found - peers_.begin()));
      } else if (state_ == State::Connecting) {
        Close("The host left");
      } else {
        HostGone("The host left");
      }
      return;
    default: return;
  }
}

void Session::HandleHello(const platform::NetAddress& from, u64 token, std::span<const u8> body) {
  Reader r(body);
  const std::string name = r.Text();
  const std::string compatibility = r.Text();
  if (!r.Ok()) return;
  for (size_t i = 0; i < peers_.size(); ++i) {
    if (peers_[i].address != from) continue;
    if (peers_[i].token == token) {  // the welcome got lost
      peers_[i].lastHeard = now_;
      SendWelcome(peers_[i]);
      return;
    }
    if (now_ - peers_[i].lastHeard < kReplaceAfter) return;
    DropPeer(i);
    break;
  }
  u8 refused = 0;
  if (compatibility != config_.compatibility) {
    refused = kRefusedVersion;
  } else if (!config_.open) {
    refused = kRefusedClosed;
  } else if (players_.size() >= static_cast<size_t>(config_.maxPlayers)) {
    refused = kRefusedFull;
  }
  if (refused) {
    SendBare(from, token, kRefuse, {&refused, 1});
    return;
  }
  Peer peer;
  peer.address = from;
  peer.token = token;
  peer.id = FreeId();
  peer.lastHeard = now_;
  const SessionPlayer player{peer.id, CleanPlayerName(name)};
  const auto roster = [](const SessionPlayer& p) {
    std::vector<u8> data{p.id};
    data.insert(data.end(), p.name.begin(), p.name.end());
    return data;
  };
  for (const SessionPlayer& p : players_) {
    if (p.id != localId_) Queue(peer, kJoined, localId_, peer.id, 0, roster(p));
  }
  for (Peer& other : peers_) Queue(other, kJoined, localId_, other.id, 0, roster(player));
  log::Info("Network: {} joined from {}", player.name, platform::ToString(from));
  SendWelcome(peer);
  peers_.push_back(std::move(peer));
  AddPlayer(player.id, player.name);
}

void Session::HandleData(Peer& peer, std::span<const u8> body) {
  Reader r(body);
  const u32 arrived = r.U32();
  const u32 theirTime = r.U32();
  const u32 myTime = r.U32();
  const u16 held = r.U16();
  const u32 number = r.U32();
  const float lostThere = static_cast<float>(r.U8()) / 255.0f;
  if (!r.Ok()) return;
  peer.lostThere = lostThere;
  if (peer.countedSince < 0.0 || std::abs(Ahead(number, peer.newest)) > 10000) {
    peer.newest = peer.countedFrom = number, peer.came = 0, peer.countedSince = now_;
  } else {
    ++peer.came;
    if (Ahead(number, peer.newest) > 0) peer.newest = number;
    if (const i32 sent = Ahead(peer.newest, peer.countedFrom); now_ - peer.countedSince > kCountsFor && sent > 0) {
      peer.lost = std::clamp(1.0f - static_cast<float>(peer.came) / static_cast<float>(sent), 0.0f, 1.0f);
      peer.countedFrom = peer.newest, peer.came = 0, peer.countedSince = now_;
    }
  }
  // Only what was really sent can have arrived.
  while (!peer.reliable.empty() && peer.reliable.front().sentAt >= 0.0 && Ahead(peer.nextSequence, arrived) >= 0 &&
         Ahead(arrived, peer.reliable.front().sequence) > 0) {
    peer.reliable.pop_front();
  }
  peer.theirTime = theirTime;
  peer.theirTimeAt = now_;
  if (held != 0xFFFF) {
    const i32 ms = Ahead(Milliseconds(now_), myTime) - held;
    if (ms >= 0 && ms < 60000) {
      const double sample = ms / 1000.0;
      peer.roundTrip = peer.roundTrip ? *peer.roundTrip + (sample - *peer.roundTrip) / 8.0 : sample;
      peer.quickest.Add(now_, sample);
    }
  }
  while (r.Ok() && !r.AtEnd()) {
    const std::span<const u8> message = r.Bytes(r.U16());
    if (r.Ok()) HandleMessage(peer, message);
  }
}

void Session::HandleMessage(Peer& peer, std::span<const u8> body) {
  Reader r(body);
  const u8 kind = r.U8();
  const u32 sequence = r.U32();
  if (!r.Ok()) return;
  if (kind == kMessageLatest) {
    OpenMessage(peer, body);
    return;
  }
  peer.answerDue = true;
  const i32 ahead = Ahead(sequence, peer.expected);
  if (ahead < 0 || ahead >= kWindow) return;  // had it already, or not one that can be on its way
  if (ahead > 0) {
    peer.waiting.try_emplace(sequence, body.begin(), body.end());
    return;
  }
  OpenMessage(peer, body);
  ++peer.expected;
  for (auto next = peer.waiting.find(peer.expected); next != peer.waiting.end(); next = peer.waiting.find(peer.expected)) {
    OpenMessage(peer, next->second);
    peer.waiting.erase(next);
    ++peer.expected;
  }
}

void Session::OpenMessage(Peer& peer, std::span<const u8> body) {
  Reader r(body);
  const u8 kind = r.U8();
  const u32 sequence = r.U32();
  PlayerId from = r.U8();
  const PlayerId to = r.U8();
  if (!r.Ok()) return;
  const std::span<const u8> data = body.subspan(kBodyHeader);
  if (kind == kMessage || kind == kMessageLatest) {
    if (host_) from = peer.id;  // whatever it says
    Deliver(from, to, data, kind == kMessageLatest ? Delivery::Latest : Delivery::Reliable, sequence);
    return;
  }
  if (host_ && kind == kWantsHeirs && data.size() == 1) {
    if (std::exchange(peer.goesOn, data[0] != 0) == (data[0] != 0)) return;
    const bool wants = peer.goesOn;
    const PlayerId id = peer.id;
    if (!wants) Queue(peer, kHeirs, localId_, id, 0, {});
    SendHeirs();
    return;
  }
  if (!host_ && kind == kHeirs) {
    ReadHeirs(data);
    return;
  }
  if (host_ || data.empty()) return;
  const PlayerId who = data[0];
  if (who == localId_ || who == hostId_ || who > kLastPlayerId) return;
  if (kind == kJoined) {
    AddPlayer(who, CleanPlayerName({reinterpret_cast<const char*>(data.data()) + 1, data.size() - 1}));
  } else if (kind == kLeft) {
    RemovePlayer(who);
  }
}

// A player's message: for this machine, and at the host for the others.
void Session::Deliver(PlayerId from, PlayerId to, std::span<const u8> data, Delivery delivery, u32 latestSequence) {
  if (from == localId_ || data.size() > kMaxMessage || !HasPlayer(from)) return;
  if (host_ && gate_ && !gate_(from, data)) return;
  if (delivery == Delivery::Latest) {
    const auto [newest, first] = newestLatest_.try_emplace(from, latestSequence);
    if (!first && Ahead(latestSequence, newest->second) <= 0) return;
    newest->second = latestSequence;
  }
  if (host_) {
    for (Peer& p : peers_) {
      if (p.id == from || (to != kEveryone && to != p.id)) continue;
      Queue(p, delivery == Delivery::Latest ? kMessageLatest : kMessage, from, to, latestSequence, data);
    }
  }
  if (to == kEveryone || to == localId_) {
    events_.push_back({SessionEvent::Kind::Message, from, {data.begin(), data.end()}, {}});
  }
}

void Session::Queue(Peer& peer, u8 kind, PlayerId from, PlayerId to, u32 latestSequence, std::span<const u8> data) {
  const bool latest = kind == kMessageLatest;
  if (latest && now_ - peer.lastHeard > kQuietAfter) return;  // it would be out of date by the time they are back
  if (latest && host_ && filter_ && !filter_(peer.id, data)) return;
  if (!latest && peer.reliable.size() >= kMaxBacklog) {
    peer.overflowed = true;  // Update lets them go
    return;
  }
  std::vector<u8> body;
  body.reserve(kBodyHeader + data.size());
  Writer w(body);
  w.U8(kind);
  w.U32(latest ? latestSequence : peer.nextSequence);
  w.U8(from);
  w.U8(to);
  w.Bytes(data);
  if (latest) {
    peer.latest.push_back(std::move(body));
  } else {
    peer.reliable.push_back({std::move(body), peer.nextSequence++, -1.0});
  }
}

void Session::FlushPeer(Peer& peer) {
  std::vector<u8> packet;
  int packets = 0;
  const auto begin = [&] {
    packet.clear();
    Writer w(packet);
    PutHeader(w, kData, peer.token);
    w.U32(peer.expected);
    w.U32(Milliseconds(now_));
    w.U32(peer.theirTime);
    const double held = (now_ - peer.theirTimeAt) * 1000.0;
    w.U16(peer.theirTimeAt < 0.0 || held >= 0xFFFF ? u16{0xFFFF} : static_cast<u16>(held));
    w.U32(peer.packetsSent + 1);
    w.U8(static_cast<u8>(peer.lost * 255.0f + 0.5f));
  };
  const auto end = [&] {
    transport_->Send(peer.address, packet);
    ++peer.packetsSent;
    peer.lastSent = now_;
    peer.answerDue = false;
    ++packets;
    begin();
  };
  const auto add = [&](const std::vector<u8>& body) {
    if (packet.size() + 2 + body.size() > kMaxPacket) end();
    Writer w(packet);
    w.U16(static_cast<u16>(body.size()));
    w.Bytes(body);
  };
  begin();
  const size_t empty = packet.size();
  for (const std::vector<u8>& body : peer.latest) add(body);
  peer.latest.clear();
  const double again = std::clamp(peer.roundTrip.value_or(0.2) * 1.5 + 0.03, 0.05, 1.0);
  for (Outgoing& message : peer.reliable) {
    if (packets >= kPacketsPerFlush || Ahead(message.sequence, peer.reliable.front().sequence) >= kWindow) break;
    if (message.sentAt >= 0.0 && now_ - message.sentAt < again) continue;
    add(message.body);
    message.sentAt = now_;
  }
  if (packet.size() > empty || (packets == 0 && (peer.answerDue || now_ - peer.lastSent >= kKeepAliveEvery))) end();
}

void Session::SendHello() {
  std::vector<u8> body;
  Writer w(body);
  w.Text(config_.name);
  w.Text(config_.compatibility);
  SendBare(peers_[0].address, peers_[0].token, kHello, body);
}

void Session::SendWelcome(const Peer& peer) {
  std::vector<u8> body;
  Writer w(body);
  w.U8(peer.id);
  w.U8(localId_);
  w.Text(config_.name);
  SendBare(peer.address, peer.token, kWelcome, body);
}

void Session::SendBare(const platform::NetAddress& to, u64 token, u8 type, std::span<const u8> body) {
  std::vector<u8> packet;
  Writer w(packet);
  PutHeader(w, type, token);
  w.Bytes(body);
  transport_->Send(to, packet);
}

bool Session::HasPlayer(PlayerId id) const {
  return std::ranges::any_of(players_, [&](const SessionPlayer& p) { return p.id == id; });
}

void Session::AddPlayer(PlayerId id, std::string name) {
  if (HasPlayer(id)) return;
  newestLatest_.erase(id);  // somebody else may have had the id before
  players_.push_back({id, std::move(name)});
  events_.push_back({SessionEvent::Kind::PlayerJoined, id, {}, {}});
}

void Session::RemovePlayer(PlayerId id) {
  if (std::erase_if(players_, [&](const SessionPlayer& p) { return p.id == id; }) == 0) return;
  events_.push_back({SessionEvent::Kind::PlayerLeft, id, {}, {}});
}

void Session::DropPeer(size_t index) {
  const PlayerId id = peers_[index].id;
  SendBare(peers_[index].address, peers_[index].token, kBye, {});
  peers_.erase(peers_.begin() + static_cast<std::ptrdiff_t>(index));
  for (Peer& p : peers_) Queue(p, kLeft, localId_, p.id, 0, {&id, 1});
  RemovePlayer(id);
  SendHeirs();
}

void Session::Drop(const platform::NetAddress& address) {
  if (!host_ || state_ != State::Open) return;
  for (size_t i = 0; i < peers_.size(); ++i) {
    if (peers_[i].address == address) return DropPeer(i);
  }
}

std::optional<platform::NetAddress> Session::AddressOf(PlayerId id) const {
  if (!host_) return std::nullopt;
  for (const Peer& p : peers_) {
    if (p.id == id) return p.address;
  }
  return std::nullopt;
}

void Session::SetRoom(int maxPlayers, bool open) {
  config_.maxPlayers = std::clamp(maxPlayers, 1, kMaxPlayers);
  config_.open = open;
}

void Session::SetGoesOn(bool on) {
  config_.goesOn = on;
  const u8 wants = on ? 1 : 0;
  if (!host_ && state_ == State::Open && !peers_.empty()) Queue(peers_[0], kWantsHeirs, localId_, hostId_, 0, {&wants, 1});
}

// To each who goes on without this host: who else does, and where. Nobody else is told, nor are they told of anybody else.
void Session::SendHeirs() {
  if (!host_) return;
  std::vector<u8> all;
  Writer w(all);
  if (!heirsSecret_) heirsSecret_ = RandomToken();
  w.U64(heirsSecret_);
  for (const Peer& p : peers_) {
    if (!p.goesOn) continue;
    w.U8(p.id);
    w.U32(p.address.ip);
    w.U16(p.address.port);
  }
  if (all.size() > kMaxMessage) return;  // more than a session of this kind is for
  for (Peer& p : peers_) {
    if (p.goesOn) Queue(p, kHeirs, localId_, p.id, 0, all);
  }
}

void Session::ReadHeirs(std::span<const u8> data) {
  std::vector<Heir> heirs;
  Reader r(data);
  u64 secret = 0;
  if (!data.empty()) secret = r.U64();
  while (r.Ok() && !r.AtEnd()) {
    Heir h;
    h.id = r.U8();
    h.address.ip = r.U32(), h.address.port = r.U16();
    if (r.Ok() && h.id <= kLastPlayerId && h.id != hostId_ && h.address.port != 0) heirs.push_back(h);
  }
  if (!r.Ok()) return;
  // Whoever no longer wants to, or isn't in it, goes on with nobody.
  if (!config_.goesOn || std::ranges::none_of(heirs, [this](const Heir& h) { return h.id == localId_; })) heirs.clear();
  std::ranges::sort(heirs, {}, &Heir::id);
  heirs_ = std::move(heirs);
  heirsSecret_ = secret;
}

// Looks for another host, or that is the end of it.
void Session::HostGone(std::string why) {
  if (heirs_.empty()) {
    Close(std::move(why));
    return;
  }
  log::Info("Network: {}; going on without it", why);
  saidSo_ = now_ - peers_[0].lastHeard < kHostGoneAfter;
  hostGone_ = now_;
  nextLook_ = now_;
  othersLook_ = saidSo_;  // then it is gone for everybody
}

// The first of those who go on is the host now, or if that one doesn't answer the next. One who only lost their own connection
// mustn't become one while there is hope, so without word from the host that it ends, another has to have lost it, too.
void Session::LookForHost() {
  if (!saidSo_ && now_ - peers_[0].lastHeard < kMovesAfter) {
    log::Info("Network: the host is back");
    hostGone_ = -1.0;
    return;
  }
  if (now_ - hostGone_ > kSilenceTimeout - kHostGoneAfter) {
    TakeOver();  // of nobody but this player, who can finish what they are at
    return;
  }
  const size_t turn = static_cast<size_t>((now_ - hostGone_) / kEachHeir) % heirs_.size();
  for (size_t i = 0; i <= turn; ++i) {
    if (heirs_[i].id == localId_ && othersLook_) {
      TakeOver();
      return;
    }
  }
  if (now_ < nextLook_) return;
  nextLook_ = now_ + kLookEvery;
  std::vector<u8> body;
  Writer w(body);
  w.U64(heirsSecret_);
  w.U8(localId_);
  // To all of them, which also opens the way for their answers through this side's router.
  for (const Heir& h : heirs_) {
    if (h.id != localId_) SendBare(h.address, peers_[0].token, kGoOn, body);
  }
}

void Session::HandleGoOn(const platform::NetAddress& from, u64 token, std::span<const u8> body) {
  Reader r(body);
  const u64 secret = r.U64();
  const PlayerId id = r.U8();
  if (!r.Ok() || heirsSecret_ == 0 || secret != heirsSecret_ || id == localId_ || !HasPlayer(id)) return;
  if (hostGone_ >= 0.0) {
    if (std::ranges::any_of(heirs_, [id](const Heir& h) { return h.id == id; })) othersLook_ = true;
    return;  // they ask again
  }
  if (!host_ || tookOver_ < 0.0) return;
  for (Peer& p : peers_) {
    if (p.id != id) continue;
    if (p.token == token) SendTaken(p);  // the answer got lost
    return;
  }
  Peer peer;
  peer.address = from, peer.token = token, peer.id = id, peer.lastHeard = now_;
  peer.goesOn = true;
  for (const SessionPlayer& p : players_) {
    if (p.id == localId_ || p.id == id) continue;
    std::vector<u8> data{p.id};
    data.insert(data.end(), p.name.begin(), p.name.end());
    Queue(peer, kJoined, localId_, id, 0, data);
  }
  for (const PlayerId gone : gone_) Queue(peer, kLeft, localId_, id, 0, {&gone, 1});
  SendTaken(peer);
  peers_.push_back(std::move(peer));
  events_.push_back({SessionEvent::Kind::HostChanged, localId_, {}, {}});  // for the application to tell this one, too
}

void Session::TakeOver() {
  log::Info("Network: this machine is the host now");
  const PlayerId before = std::exchange(hostId_, localId_);
  host_ = true;
  hostGone_ = -1.0;
  tookOver_ = now_;
  peers_.clear();
  gone_.clear();
  for (const SessionPlayer& p : players_) lastGivenId_ = std::max(lastGivenId_, p.id);
  // The host is gone, and so are those who didn't want to go on.
  const std::vector<SessionPlayer> players = players_;
  for (const SessionPlayer& p : players) {
    if (p.id == localId_ || (p.id != before && std::ranges::any_of(heirs_, [&](const Heir& h) { return h.id == p.id; }))) continue;
    gone_.push_back(p.id);
    RemovePlayer(p.id);
  }
  events_.push_back({SessionEvent::Kind::HostChanged, localId_, {}, {}});
}

void Session::SendTaken(const Peer& peer) { SendBare(peer.address, peer.token, kTaken, {&localId_, 1}); }

// The free id given longest ago, so that what is still on its way from somebody who left isn't taken for the
// newcomer's.
PlayerId Session::FreeId() {
  do {
    lastGivenId_ = lastGivenId_ + 1 > kLastPlayerId ? PlayerId{kHostId + 1} : static_cast<PlayerId>(lastGivenId_ + 1);
  } while (HasPlayer(lastGivenId_) || lastGivenId_ == hostId_);
  return lastGivenId_;
}

}  // namespace ssx::net
