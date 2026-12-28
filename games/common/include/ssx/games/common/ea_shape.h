#pragma once

// Reader for EA "shape" texture containers (.SSH) as used on PS2: "SHPS" (SSX to SSX 3) and the newer "ShpS" (SSX On
// Tour).
//
// Ported from SSX-Library by GlitcherOG (GPL-3.0, third_party/SSX-Library):
//   SSX-Library/EATextureLibrary/OldShapeHandler.cs (container, records, palettes, alpha fix)
//   SSX-Library/EATextureLibrary/NewShapeHandler.cs (the ShpS container and its records)
//   SSX-Library/Internal/Utilities/ByteUtil.cs      (Unswizzle8, Unswizzle4bpp, UnswizzlePalette)
//   SSX-Library/EATextureLibrary/EADecode.cs        (DecodeMatrix1/2/5)
// Only the PS2 formats are ported: 4-bit and 8-bit indexed with an RGBA palette, and 32-bit
// RGBA. RefPack-compressed SHPS shapes and other consoles' formats are reported as unsupported.
//
// Shared by the SSX titles: the PS2 releases all store textures in this container.
#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <set>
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
  bool storedAlpha = false;  // its alpha is as the console has it, 128 for opaque; otherwise it was widened to 255
};

// Reads every shape. False only if the container itself is unreadable; individual shapes in
// an unsupported format come back with an empty image and an error.
// `wanted`, if given: the numbers of those that are needed; the others stay empty, which saves the time of decoding them.
bool ReadShapeFile(std::span<const u8> data, std::vector<ShapeImage>& out, std::string* error = nullptr, const std::set<size_t>* wanted = nullptr);

// One picture whose container the caller has read itself (SSX 3's world files hold shapes in a form of their own).
struct RawShape {
  u8 format = 0;  // the container's: 1 4-bit and 2 8-bit indexed, 5 32-bit RGBA
  u32 width = 0;
  u32 height = 0;
  bool swizzled = false;           // `pixels` (indexed formats)
  std::span<const u8> pixels;
  std::span<const u8> palette;     // RGBA
  bool paletteSwizzled = false;
};

// Decodes it with the console's alpha as stored, where 128 is opaque. False (with `error`) for an unknown format, a
// bad size or too little data.
bool DecodeRawShape(const RawShape& shape, Image& out, std::string* error = nullptr);

// Finds a shape by short or long name (exact match).
const ShapeImage* FindShape(const std::vector<ShapeImage>& shapes, std::string_view name);

}  // namespace ssx::games::common
