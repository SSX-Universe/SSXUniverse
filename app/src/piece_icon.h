#pragma once

#include "ssx/core/image.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

namespace ssx::app {

// The picture that a painted piece of clothing has in the lists of clothes.
inline constexpr u32 kIconSize = 256;

// `figure` with nothing left but what one texture is on, and of that only the places that are painted: `marked` is the same
// figure with that texture painted another colour everywhere.
online::Figure PaintedPart(const online::Figure& figure, const online::Figure& marked);

// A figure as large as fits in a square with nothing behind it, as somebody stands and is looked at. Drawn by the CPU, so that it can
// be kept without taking it from the screen. Empty if there is nothing to see.
Image DrawIcon(const online::Figure& figure, const online::Standing::State& state);

// The camera that has all of `figure` in the picture, from the side that `state` is looked at from.
struct Framing {
  float ratio = 1.0f;   // of the picture, how much wider than high
  float fills = 0.9f;   // how much of it the figure takes, one way
  float top = 1.0f;     // how much of the figure is wanted, from its top
  float roll = 0.0f;    // radians the picture is turned
  float least = 0.0f;   // m of what is around that show at least, up and down
};
online::CameraView Framed(const online::Figure& figure, const online::Standing::State& state, const Framing& by);

// Any picture as an icon: a square of at most kIconSize, with all of the picture in it.
Image AsIcon(Image picture);

}  // namespace ssx::app
