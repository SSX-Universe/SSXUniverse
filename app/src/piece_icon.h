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

// Any picture as an icon: a square of at most kIconSize, with all of the picture in it.
Image AsIcon(Image picture);

}  // namespace ssx::app
