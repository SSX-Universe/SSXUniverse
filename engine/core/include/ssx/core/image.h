#pragma once

#include "ssx/core/math.h"
#include "ssx/core/types.h"

#include <memory>
#include <span>
#include <vector>

namespace ssx {

struct DetailedPicture;  // packed_image.h

// An 8-bit RGBA image with straight (non-premultiplied) alpha, rows top to bottom.
struct Image {
  u32 width = 0;
  u32 height = 0;
  std::vector<u8> rgba;  // width * height * 4
  // The same picture in more detail, from a texture pack, for whoever draws it to show in its place. Everything else goes by the
  // pixels above, so that no such picture changes anything but what is seen. Whoever changes those pixels leaves it out, or
  // changes it as well.
  std::shared_ptr<const DetailedPicture> detail = {};

  bool Empty() const { return width == 0 || height == 0; }
};

// Copies a rectangle out of an image (clamped to the image).
Image Crop(const Image& src, u32 x, u32 y, u32 width, u32 height);

// The picture at another size, smoothed between its pixels. For larger ones, or smaller by less than half.
Image Scaled(const Image& from, u32 width, u32 height);

// Lays a painted picture over another, which gets as large as the larger of the two. `whole`: all of its colours, and its alpha
// if it has any that isn't solid, which `solid` stands for in `under`. Otherwise it shows as much as it is opaque, and the alpha
// stays as it was. True if the alpha is another now.
bool LayOver(Image& under, const Image& over, bool whole, u8 solid = 255);

// Bounding box of pixels with alpha above `threshold`, searched inside `region`
// (in pixels, clamped). Returns an empty rect if nothing is visible there.
Rect VisibleBounds(const Image& image, const Rect& region, u8 threshold = 16);

// Uncompressed 32-bit TGA, top-left origin. Used for small UI art the launcher extracts
// at install time; any image viewer opens it.
std::vector<u8> EncodeTga(const Image& image);
// Reads uncompressed 24/32-bit TGA (either row order). False for anything else.
bool DecodeTga(std::span<const u8> data, Image& out);

}  // namespace ssx
