#pragma once

#include "seal.h"

#include <vector>

// How the official server's relay has its packets: relay.cpp speaks to it, and room_door.cpp stands in for it.
namespace ssx::net {

inline constexpr size_t kEnvelopeHeader = 18;  // version and type, connection (8), counter (8), slot; what is sealed follows
inline constexpr u8 kEnvelopeVersion = 1;
enum class EnvelopeType : u8 { Data = 1, Alive, Leave, Gone, Closed };

inline void PutU64(std::vector<u8>& out, u64 v) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<u8>(v >> (8 * i)));
}
inline u64 GetU64(const u8* p) {
  u64 v = 0;
  for (int i = 7; i >= 0; --i) v = (v << 8) | p[i];
  return v;
}
inline SealNonce NonceOf(u64 counter) {
  SealNonce nonce{};
  for (size_t i = 0; i < 8; ++i) nonce[i] = static_cast<u8>(counter >> (8 * i));
  return nonce;
}
inline std::vector<u8> Enveloped(EnvelopeType type, u64 connection, u64 counter, u8 slot, const SealKey& key, std::span<const u8> contents) {
  std::vector<u8> packet;
  packet.reserve(contents.size() + kEnvelopeHeader + kSealSize);
  packet.push_back(static_cast<u8>((kEnvelopeVersion << 4) | static_cast<u8>(type)));
  PutU64(packet, connection);
  PutU64(packet, counter);
  packet.push_back(slot);
  Seal(key, NonceOf(counter), contents, packet);
  return packet;
}

}  // namespace ssx::net
