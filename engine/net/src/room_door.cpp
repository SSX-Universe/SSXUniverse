#include "ssx/net/room_door.h"

#include "envelope.h"

#include "ssx/net/relay.h"
#include "ssx/net/session.h"

#include <algorithm>

namespace ssx::net {
namespace {

constexpr double kSilent = 30.0;  // seconds, as at the server's relay
constexpr int kAtOnce = 4000;
constexpr size_t kMostAlive = 16;
constexpr u8 kOver = 1, kPutOut = 2, kNotHeard = 3;  // why something is closed

}  // namespace

RoomDoor::~RoomDoor() {
  for (Guest& g : guests_) {
    for (int i = 0; i < 3 && !g.left; ++i) Put(g, static_cast<u8>(EnvelopeType::Closed), std::array<u8, 1>{kOver});  // one may get lost
  }
}

void RoomDoor::Put(Guest& g, u8 type, std::span<const u8> contents) {
  if (g.at) under_->Send(*g.at, Enveloped(static_cast<EnvelopeType>(type), g.who.connection, ++g.sent, 0, g.who.sendKey, contents));
}

void RoomDoor::Lose(Guest& g) {
  if (g.left) return;
  g.left = true;
  if (g.who.slot != kDoorServer) gone_.push_back(g.who.slot);
}

void RoomDoor::SetGuests(std::span<const DoorGuest> guests) {
  std::erase_if(guests_, [&](Guest& g) {
    if (std::any_of(guests.begin(), guests.end(), [&](const DoorGuest& n) { return n.connection == g.who.connection; })) return false;
    for (int i = 0; i < 3 && !g.left; ++i) Put(g, static_cast<u8>(EnvelopeType::Closed), std::array<u8, 1>{kPutOut});
    Lose(g);
    return true;
  });
  for (const DoorGuest& n : guests) {
    if (n.slot == 0 || std::any_of(guests_.begin(), guests_.end(), [&](const Guest& g) { return g.who.connection == n.connection; })) continue;
    guests_.push_back({.who = n, .heard = std::max(now_, 0.0)});
  }
}

void RoomDoor::Update(double now) {
  // A machine that stood still heard nobody.
  if (now_ < 0.0 || now - now_ > 1.0) {
    for (Guest& g : guests_) g.heard = now_ < 0.0 ? now : g.heard + (now - now_);
  }
  now_ = now;
  budget_ = kAtOnce;
  for (Guest& g : guests_) {
    if (g.left || g.who.slot == kDoorServer || now - g.heard <= kSilent) continue;
    Put(g, static_cast<u8>(EnvelopeType::Closed), std::array<u8, 1>{kNotHeard});
    Lose(g);
  }
}

void RoomDoor::Send(const platform::NetAddress& to, std::span<const u8> packet) {
  const std::optional<u8> slot = RelaySlot(to);
  if (!slot || *slot == 0 || *slot == kDoorServer || packet.size() > kMaxPacket) return;
  for (Guest& g : guests_) {
    if (g.who.slot == *slot && !g.left) return Put(g, static_cast<u8>(EnvelopeType::Data), packet);
  }
}

bool RoomDoor::Receive(platform::NetAddress& from, std::vector<u8>& packet) {
  platform::NetAddress at;
  std::vector<u8> in;
  while (budget_ > 0 && under_->Receive(at, in)) {
    --budget_;
    if (in.size() < kEnvelopeHeader + kSealSize || in.size() > kMaxPacket + kRelayExtra || in[0] >> 4 != kEnvelopeVersion) continue;
    const u64 connection = GetU64(&in[1]), counter = GetU64(&in[9]);
    const auto g = std::find_if(guests_.begin(), guests_.end(), [&](const Guest& one) { return one.who.connection == connection && !one.left; });
    if (g == guests_.end() || !Unseal(g->who.receiveKey, NonceOf(counter), in, kEnvelopeHeader, packet) || !g->had.Take(counter)) continue;
    g->heard = std::max(now_, 0.0);
    if (counter > g->newest) g->newest = counter, g->at = at;  // an older one that comes late says nothing of where they are now
    const EnvelopeType type = static_cast<EnvelopeType>(in[0] & 15);
    if (type == EnvelopeType::Alive && packet.size() <= kMostAlive) Put(*g, static_cast<u8>(EnvelopeType::Alive), packet);
    if (g->who.slot == kDoorServer) continue;
    if (type == EnvelopeType::Leave) Lose(*g);
    if (type != EnvelopeType::Data || in[17] != 0) continue;
    from = RelayAddress(g->who.slot);
    return true;
  }
  return false;
}

std::vector<u64> RoomDoor::Left() const {
  std::vector<u64> out;
  for (const Guest& g : guests_) {
    if (g.left) out.push_back(g.who.connection);
  }
  return out;
}

}  // namespace ssx::net
