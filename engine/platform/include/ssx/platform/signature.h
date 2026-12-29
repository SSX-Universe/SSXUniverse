#pragma once

#include "ssx/core/types.h"

#include <span>

namespace ssx::platform {

// Whether `signature` (r and s, 32 bytes each, big-endian) is this key's for a SHA-256 digest: ECDSA on P-256, by the system's own
// cryptography. The key is 65 bytes: 04, x and y. False as well where the system has none that we use.
bool VerifyP256(std::span<const u8> key, std::span<const u8> digest, std::span<const u8> signature);

}  // namespace ssx::platform
