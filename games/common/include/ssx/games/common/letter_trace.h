#pragma once

// Outlines for letters of which there are only small pictures, such as the PS2 games' fonts (ea_font.h).
#include "ssx/core/types.h"

#include <span>
#include <vector>

namespace ssx::games::common {

// A corner of an outline: straight lines run from one to the next, and `round` is how far before and after the corner an
// arc leaves them (0: sharp).
struct OutlineCorner {
  float x = 0.0f, y = 0.0f, round = 0.0f;
};
using Outline = std::vector<OutlineCorner>;  // closed; ink is on the same side of all of them

// The curve round a corner: from `a` to `b` in two quadratic pieces with `c1` and `c2` between, which meet halfway
// between those. For a sharp corner all are the corner.
struct CornerCurve {
  float ax, ay, c1x, c1y, c2x, c2y, bx, by;
};
CornerCurve CurveAt(const Outline& outline, size_t corner);

// What the letters of a font have in common.
struct FontHabits {
  float lean = 0.0f;    // to the right by so much for each pixel up
  float round = -1.0f;  // how its square corners are rounded; -1: not known
};

// The ways to trace a letter: what it starts from, how closely it keeps to the pixels, how square its corners are and
// which half is taken for both. By itself the likeliest of a few is used; some letters are better in one picked by eye.
constexpr int kTraceWays = 120;

// Finds the outlines whose picture is the given one: how much of each pixel is ink, 0 to 1, from the top left, lies
// between `least` and `most` (a stored picture has few steps, and may leave out the faintest). First come lines round what is mostly ink; then their corners are moved, joined and rounded for as long as that
// makes a picture drawn from them more like the letter's, or as like it with fewer corners. Lines that are level or as upright as the font's are taken as meant to be, and so
// are corners like the font's others.
std::vector<Outline> TraceLetter(std::span<const float> least, std::span<const float> most, int width, int height, const FontHabits& habits = {}, int way = -1);

// From some of the font's letters, traced: first without habits, then once more with the lean those showed.
FontHabits FindHabits(std::span<const std::vector<Outline>> letters, const FontHabits& known = {});

// The picture of outlines, `scale` pixels for each of the letter's. Adds nothing outside width x height (the letter's).
std::vector<float> DrawOutlines(std::span<const Outline> outlines, int width, int height, int scale);

}  // namespace ssx::games::common
