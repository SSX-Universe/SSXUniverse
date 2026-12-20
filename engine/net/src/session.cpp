// The protocol. Every packet: "SSXO", the protocol's version (u16), a type (u8) and the connection's token (u64), a
// random number the joining side picks, so that somebody who can't see the packets can't speak for either side.
//   Hello    name, compatibility: asks to join, repeated until it is answered
//   Welcome  the new player's id, the host's name
//   Refuse   why (u8)
//   Data     the next reliable message expected (u32: all before it arrived), the sender's clock in ms (u32), the last
//            clock value it got (u32) and how long ago in ms (u16, 0xFFFF: none yet); then messages, each with its size
//            (u16) in front: kind (u8), sequence (u32), from (u8), to (u8), the contents
//   Bye      leaves
#include "ssx/net/session.h"

#include "ssx/core/log.h"
#include "ssx/net/wire.h"

#include <algorithm>
#include <random>

namespace ssx::net {
namespace {

constexpr u32 kMagic = 0x4F585353;  // "SSXO"
constexpr u16 kProtocol = 1;
enum : u8 { kHello = 1, kWelcome = 2, kRefuse = 3, kData = 4, kBye = 5 };
enum : u8 { kRefusedFull = 1, kRefusedVersion = 2 };
// From a player to players, or the host's word on who is there (contents: the id; for a newcomer then the name).
enum : u8 { kMessage = 0, kMessageLatest = 1, kJoined = 2, kLeft = 3 };

constexpr double kHelloEvery = 0.25;
constexpr double kJoinTimeout = 8.0;
constexpr double kSilenceTimeout = 10.0;  // long enough for a machine that is loading
constexpr double kReplaceAfter = 2.0;     // a program started again takes over its old place once that has gone quiet
constexpr double kKeepAliveEvery = 0.1;
constexpr int kWindow = 256;              // reliable messages on their way at once
constexpr size_t kMaxBacklog = 4096;      // reliable messages waiting for somebody too slow to keep in the event
constexpr int kPacketsPerFlush = 32;
constexpr size_t kMaxNameBytes = 32;
constexpr size_t kMaxCompatibilityBytes = 256;
constexpr size_t kBodyHeader = 1 + 4 + 1 + 1;  // of a message, after its size
constexpr size_t kPacketHeader = 4 + 2 + 1 + 8;
constexpr size_t kDataHeader = 4 + 4 + 4 + 2;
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
  std::string out;
  for (size_t i = 0; i < name.size();) {
    const Character c = ReadCharacter(name, i);
    if (c.length == 0) {
      ++i;
      continue;
    }
    if (CanShow(c.code) && !(out.empty() && c.code == ' ')) {
      if (out.size() + c.length > kMaxNameBytes) break;
      out.append(name.substr(i, c.length));
    }
    i += c.length;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out.empty() ? "Player" : out;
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

std::optional<double> Session::RoundTrip(PlayerId player) const {
  for (const Peer& p : peers_) {
    if (p.id == player) return p.roundTrip;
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
  const auto found = std::ranges::find_if(peers_, [&](const Peer& p) { return p.address == from && p.token == token; });
  if (found == peers_.end()) return;
  // Understood from any version, so this part of the protocol must stay as it is.
  if (!host_ && type == kRefuse && state_ == State::Connecting) {
    Reader why(body);
    Close(why.U8() == kRefusedFull ? "The event is full" : "The host has another version of the game or its content");
    return;
  }
  if (protocol != kProtocol) return;
  found->lastHeard = now_;
  switch (type) {
    case kWelcome: {
      if (host_ || state_ != State::Connecting) return;
      Reader w(body);
      const PlayerId id = w.U8();
      const std::string name = w.Text();
      if (!w.Ok() || id == kHostId || id > kLastPlayerId) return;
      localId_ = id;
      state_ = State::Open;
      players_ = {{kHostId, CleanPlayerName(name)}, {id, config_.name}};
      events_.push_back({SessionEvent::Kind::Connected, id, {}, {}});
      return;
    }
    case kData:
      if (state_ == State::Open) HandleData(*found, body);
      return;
    case kBye:
      if (host_) {
        DropPeer(static_cast<size_t>(found - peers_.begin()));
      } else {
        Close("The host ended the event");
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
    if (p.id != kHostId) Queue(peer, kJoined, kHostId, peer.id, 0, roster(p));
  }
  for (Peer& other : peers_) Queue(other, kJoined, kHostId, other.id, 0, roster(player));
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
  if (!r.Ok()) return;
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
  if (host_ || data.empty()) return;
  const PlayerId who = data[0];
  if (who == localId_ || who == kHostId || who > kLastPlayerId) return;
  if (kind == kJoined) {
    AddPlayer(who, CleanPlayerName({reinterpret_cast<const char*>(data.data()) + 1, data.size() - 1}));
  } else if (kind == kLeft) {
    RemovePlayer(who);
  }
}

// A player's message: for this machine, and at the host for the others.
void Session::Deliver(PlayerId from, PlayerId to, std::span<const u8> data, Delivery delivery, u32 latestSequence) {
  if (from == localId_ || data.size() > kMaxMessage || !HasPlayer(from)) return;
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
  };
  const auto end = [&] {
    transport_->Send(peer.address, packet);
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
  for (Peer& p : peers_) Queue(p, kLeft, kHostId, p.id, 0, {&id, 1});
  RemovePlayer(id);
}

// The free id given longest ago, so that what is still on its way from somebody who left isn't taken for the
// newcomer's.
PlayerId Session::FreeId() {
  do {
    lastGivenId_ = lastGivenId_ + 1 > kLastPlayerId ? PlayerId{kHostId + 1} : static_cast<PlayerId>(lastGivenId_ + 1);
  } while (HasPlayer(lastGivenId_));
  return lastGivenId_;
}

}  // namespace ssx::net
