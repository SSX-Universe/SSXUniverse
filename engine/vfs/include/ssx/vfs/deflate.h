#pragma once

#include "ssx/core/types.h"

#include <span>
#include <vector>

namespace ssx::vfs {

// Raw deflate, as in a zip but without one around it.
std::vector<u8> Deflate(std::span<const u8> bytes);
// Fills all of `out`. False if it is anything but exactly that much, or if anything stands behind it; `packed` can be from anybody.
bool Inflate(std::span<const u8> packed, std::span<u8> out);

}  // namespace ssx::vfs
