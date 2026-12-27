#pragma once

#include "ssx/core/image.h"
#include "ssx/online/course.h"

#include <array>
#include <span>

// What games' content readers have in common when they put an online::Course together.
namespace ssx::online {

// Finds or adds a material, so that equal ones are drawn together.
u32 MaterialIndex(Course& course, const CourseMaterial& material);

// The middle of the vertices from `firstVertex` on, which see-through parts are sorted by.
Vec3 PartCentre(const CourseMesh& mesh, size_t firstVertex);

// From a console's alpha, 128 for opaque, to the usual one.
void WidenAlpha(Image& image);

// A curved piece of ground (GroundPatch::c) as a grid of triangles, the same number for every piece, so that neighbours
// meet without gaps. `uv` are the texture's corners at (u, v) = (0, 0), (0, 1), (1, 0), (1, 1); the light map's part starts
// at `lightStart`.
void AddPatchMesh(CourseMesh& mesh, const std::array<Vec3, 16>& curve, const std::array<Vec2, 4>& uv, Vec2 lightStart, Vec2 lightSize, u32 material);

// The colour of such a piece in its light, for GroundPatch::colour. Either picture may be null.
std::array<std::array<u8, 3>, 16> GroundColours(const Image* texture, const Image* lightMap, Vec2 lightStart, Vec2 lightSize);

// Puts another course's sky (Content::LoadSky) over this one, in place of its own.
void HangIn(Course& course, const Course& sky);
// `picture` for a screen `aspect` times as wide as high: all of it in the middle, and beside it itself again, larger and dark.
Image OnScreen(const Image& picture, float aspect);

}  // namespace ssx::online
