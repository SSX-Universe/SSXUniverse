#pragma once

#include "ssx/core/types.h"

#include <optional>
#include <span>
#include <vector>

namespace ssx::platform {

// Random bytes that nobody can foresee. False if the system gives none.
bool SecretBytes(std::span<u8> out);

// Something to keep on the disk that only this user of this machine can read again (Windows: DPAPI; Linux: a key
// in a file of theirs, so whoever can read all of this machine's disk can read it too). Nothing where the system can't, and for
// what was protected elsewhere: a copy on another machine is of no use there.
std::optional<std::vector<u8>> Protect(std::span<const u8> plain);
std::optional<std::vector<u8>> Unprotect(std::span<const u8> kept);

}  // namespace ssx::platform
