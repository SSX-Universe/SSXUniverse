#pragma once

// Reader for EA "BIG" archives of the BIGF and BIG4 kinds, as used by the SSX titles' PS2
// releases (e.g. SSX 3's DATA/UI/CHARPIC.BIG).
//
// Ported from SSX-Library by GlitcherOG (GPL-3.0, third_party/SSX-Library):
//   SSX-Library/Internal/BIG/BIGF4.cs (header and member table)
// Format notes: https://ssx.computernewb.com/wiki/Formats/Common:BIG
//
// Only reading is ported. Members compressed with RefPack are listed but flagged, since the
// decompressor is not ported yet.
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::common {

struct BigMember {
  std::string path;  // as stored, e.g. "zoe_flat.ssh"; may use '\' as a separator
  u32 offset = 0;
  u32 size = 0;
  bool compressed = false;  // RefPack: data needs decompressing before use (unsupported)
};

// Reads the member table. False (with `error`) if the data is not a BIGF/BIG4 archive or the
// table runs past the end; members whose data lies outside the archive are left out. `data` can be just the start of a
// large archive, with the table in it, when `archiveSize` gives the whole size.
bool ReadBigArchive(std::span<const u8> data, std::vector<BigMember>& out, std::string* error = nullptr, u64 archiveSize = 0);

// The older kind of archive ("C0 FB", such as SSX Tricky's PS2LOAD.BIG), with places and sizes of three bytes. The whole
// archive is in `data`. False for any other kind, the ones above included.
bool ReadC0fbArchive(std::span<const u8> data, std::vector<BigMember>& out);

// The member's bytes inside `data` (empty for a member outside it).
std::span<const u8> BigMemberData(std::span<const u8> data, const BigMember& member);

// Finds a member by path, ignoring case and treating '/' and '\' alike.
const BigMember* FindBigMember(const std::vector<BigMember>& members, std::string_view path);

}  // namespace ssx::games::common
