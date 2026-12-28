#pragma once

#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <span>

namespace ssx::platform {

// Reads a PNG file from memory, by the library that windows come from. False if it isn't one, is damaged, or has a side longer
// than `longest` pixels, which is found out before anything is unpacked.
bool DecodePng(std::span<const u8> file, u32 longest, Image& out);

}  // namespace ssx::platform
