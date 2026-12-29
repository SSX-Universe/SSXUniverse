#pragma once

// Helpers for the launcher art the SSX titles' importers cut from the player's own disc (logos, style pictures).
// Every title keeps its menus' pictures in EA shapes; these work on the decoded pictures only.
#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <span>

namespace ssx::games::common {

// The part of `image` inside `region` that is visible, with `margin` pixels round it (kept inside the image). Empty if
// nothing there is visible.
Image CropVisible(const Image& image, const Rect& region, float margin = 2.0f);

// Alpha as the console keeps it, where 128 is opaque, widened to 0..255 (ShapeImage::storedAlpha).
void WidenStoredAlpha(Image& image);

// Gives a picture without any alpha that of another in its place, for textures whose alpha says how much they shine. One that has
// some already keeps it. Whether it changed anything.
bool TakeAlpha(std::vector<u8>& rgba, u32 width, u32 height, std::span<const u8> from, u32 fromWidth, u32 fromHeight);

// Every alpha made opaque, for whole pictures whose alpha means something else.
void MakeOpaque(Image& image);

// The picture as wide as asked for, its rows as they are: for those the console keeps narrower than it shows them.
Image StretchAcross(const Image& image, u32 width);

// One piece of a picture made of several, at its place in the whole.
struct PlacedPicture {
  const Image* image;
  int x, y;
};

// The pieces drawn over each other in order, on a clear picture just big enough for them all (pieces at negative
// places are shifted in). Empty if no piece has pixels.
Image JoinPictures(std::span<const PlacedPicture> pieces);

}  // namespace ssx::games::common
