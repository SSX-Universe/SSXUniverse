#pragma once

#include "ssx/core/types.h"

#include <array>
#include <span>
#include <vector>

namespace ssx::net {

// XChaCha20-Poly1305 (draft-irtf-cfrg-xchacha, RFC 8439): what the official server's relay seals packets with. Nobody without the
// key can read or change one. A nonce must never be used twice with one key.
using SealKey = std::array<u8, 32>;
using SealNonce = std::array<u8, 24>;
inline constexpr size_t kSealSize = 16;

// Appends `plain` sealed to `out`, whose bytes until then are `open` data: readable, but they can't be changed either.
void Seal(const SealKey& key, const SealNonce& nonce, std::span<const u8> plain, std::vector<u8>& out);
// What is in a packet whose first `open` bytes are such data. False, with nothing in `plain`, if it wasn't sealed with this key.
bool Unseal(const SealKey& key, const SealNonce& nonce, std::span<const u8> packet, size_t open, std::vector<u8>& plain);

}  // namespace ssx::net
