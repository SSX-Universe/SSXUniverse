#pragma once

// EA's RefPack compression ("10 FB" data), used inside many of the SSX titles' files.
//
// Decompression ported from SSX-Library by GlitcherOG (GPL-3.0, third_party/SSX-Library):
//   SSX-Library/Internal/Refpack.cs
// Format notes: http://wiki.niotso.org/RefPack
#include "ssx/core/types.h"

#include <span>
#include <vector>

namespace ssx::games::common {

bool IsRefPack(std::span<const u8> data);

// Unpacks `data`, which may run on past the packed bytes. False if it is not RefPack or is damaged.
bool RefPackDecompress(std::span<const u8> data, std::vector<u8>& out);

// Packs `data` (under 16 MB) with a plain "10 FB" header.
std::vector<u8> RefPackCompress(std::span<const u8> data, int maxTries = 128);  // fewer tries: sooner done, and somewhat bigger

}  // namespace ssx::games::common
