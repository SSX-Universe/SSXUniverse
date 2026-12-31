#pragma once

// Pictures packed the way graphics cards read them (BC7, blocks of 4x4 pixels in 16 bytes), with all their smaller levels, as
// a DDS file. They take a quarter of the memory and nothing has to be unpacked to show them; packing takes a while, so it is
// done once, ahead. Of BC7's kinds of block only the sixth is written: a line of 16 colours with alpha through the block's own,
// which suits large pictures. All are read, as others pack theirs with them too. A CPU rasteriser unpacks them (UnpackImage).
#include "ssx/core/image.h"

#include <functional>
#include <memory>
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

// Reads the start of such a file; `size` is that of all of it. False for anything that isn't BC7 of a size
// that PackImage takes, or one cut short. Others' may have smaller levels still at their end.
bool ReadPackedInfo(std::span<const u8> start, u64 size, PackedInfo& out);
constexpr u64 PackedBytes(u32 width, u32 height) { return u64{width} * height; }  // of one level
u64 PackedOffset(const PackedInfo& info, u32 level);                               // of it in the file

// One level's pixels.
void UnpackImage(std::span<const u8> blocks, u32 width, u32 height, Image& out);

// Doubles the alpha of packed blocks, as they lie: for pictures with the PS2's, where 128 is solid.
void WidenPackedAlpha(std::span<u8> blocks);
// Makes them opaque, but for a 255th at most.
void SolidPackedAlpha(std::span<u8> blocks);

// Image::detail. Its alpha is as in the Image once that is ready to be shown: 255 is solid.
struct DetailedPicture {
  PackedInfo info;        // 0 levels: `bytes` is RGBA, without smaller ones
  std::vector<u8> bytes;  // of all levels, the largest first
  // One that isn't read yet, for who can show the game's own until it is: this reads it, on any thread. Null if it can't.
  std::function<std::shared_ptr<const DetailedPicture>()> later = {};
};
// An image's detail, read by now. Null if there is none.
inline std::shared_ptr<const DetailedPicture> ReadDetail(const Image& image) { return image.detail && image.detail->later ? image.detail->later() : image.detail; }
Image DetailPixels(const DetailedPicture& picture);
// Does to such a picture's detail, if it has any, what was done to its own pixels: `change` gets those of all of it as RGBA.
template <class Change>
void ChangeDetail(Image& image, const Change& change) {
  const std::shared_ptr<const DetailedPicture> had = ReadDetail(image);
  if (!had) return void(image.detail = nullptr);
  Image pixels = DetailPixels(*had);
  change(std::span<u8>(pixels.rgba));
  image.detail = std::make_shared<DetailedPicture>(DetailedPicture{{pixels.width, pixels.height, 0}, std::move(pixels.rgba)});
}

// Half as wide and high, each pixel the middle of the four it stands for.
void HalveImage(Image& image);

}  // namespace ssx
