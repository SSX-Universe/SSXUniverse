#pragma once

// Reader for EA "shape" texture containers (.SSH) as used on PS2 ("SHPS").
//
// Ported from SSX-Library by GlitcherOG (GPL-3.0, third_party/SSX-Library):
//   SSX-Library/EATextureLibrary/OldShapeHandler.cs (container, records, palettes, alpha fix)
//   SSX-Library/Internal/Utilities/ByteUtil.cs      (Unswizzle8, Unswizzle4bpp, UnswizzlePalette)
//   SSX-Library/EATextureLibrary/EADecode.cs        (DecodeMatrix1/2/5)
// Only the PS2 formats are ported: 4-bit and 8-bit indexed with an RGBA palette, and 32-bit
// RGBA. RefPack-compressed and other consoles' formats are reported as unsupported.
//
// Shared by the SSX titles: the PS2 releases all store textures in this container.
#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::common {

struct ShapeImage {
  std::string shortName;  // 4-character directory name, e.g. "ssxt"
  std::string longName;   // from the long-name record, e.g. "ssxtext"; may be empty
  Image image;            // empty if the format is not supported (see `error`)
  std::string error;
};

// Reads every shape. False only if the container itself is unreadable; individual shapes in
// an unsupported format come back with an empty image and an error.
bool ReadShapeFile(std::span<const u8> data, std::vector<ShapeImage>& out, std::string* error = nullptr);

// Finds a shape by short or long name (exact match).
const ShapeImage* FindShape(const std::vector<ShapeImage>& shapes, std::string_view name);

}  // namespace ssx::games::common
