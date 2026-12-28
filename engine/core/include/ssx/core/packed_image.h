#pragma once

// Pictures packed the way graphics cards read them (BC7, blocks of 4x4 pixels in 16 bytes), with all their smaller levels, as
// a DDS file. They take a quarter of the memory and nothing has to be unpacked to show them; packing takes a while, so it is
// done once, ahead. Of BC7's kinds of block only the sixth is written and read: a line of 16 colours with alpha through the
// block's own, which suits large pictures. A CPU rasteriser unpacks them (UnpackImage).
#include "ssx/core/image.h"

#include <span>
#include <vector>

namespace ssx {

// Whether PackImage takes a picture of this size: both sides powers of two and at least 4.
bool CanPack(u32 width, u32 height);
// `alpha` is what is solid in the result, 255 for no change. Empty if the size doesn't do.
std::vector<u8> PackImage(const Image& image, u32 alpha = 255);

struct PackedInfo {
  u32 width = 0, height = 0;
  u32 levels = 0;  // each half of the one before, down to a side of 4
};
constexpr size_t kPackedHeader = 148;  // before the first level

// Reads the start of such a file; `size` is that of all of it. False for anything PackImage doesn't make, or one cut short.
bool ReadPackedInfo(std::span<const u8> start, u64 size, PackedInfo& out);
constexpr u64 PackedBytes(u32 width, u32 height) { return u64{width} * height; }  // of one level
u64 PackedOffset(const PackedInfo& info, u32 level);                               // of it in the file

// One level's pixels.
void UnpackImage(std::span<const u8> blocks, u32 width, u32 height, Image& out);

// Half as wide and high, each pixel the middle of the four it stands for.
void HalveImage(Image& image);

}  // namespace ssx
