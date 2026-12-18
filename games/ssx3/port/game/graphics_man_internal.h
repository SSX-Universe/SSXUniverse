// Helpers graphics_man.cpp shares with the other native renderer files (graphics_3d.cpp, graphics_char.cpp).
#pragma once

#include "graphics_native.h"

class cPS2GraphicsMan;
struct t4Vector;

namespace port {
namespace gfx {

// Queues a primitive with the manager's current draw state and the active view's scissor rectangle; returns count
// vertices to fill.
Vertex* queue_draw(cPS2GraphicsMan* gm, Primitive primitive, bool textured, int count);

// A world point through the clip matrix (CurrentNetMatrix) and the VU1 programs' screen scale and offset, as clip space
// for the current target.
void clip_vertex(const cPS2GraphicsMan* gm, const t4Vector& p, Vertex& v);

// clip_vertex's whole map (the clip matrix, the screen scale and offset, the target's size and GL clip space) as one
// matrix, for loops over many vertices: build it once with clip_map, then clip_apply each point (same results as
// clip_vertex; a point is a row vector, out[k] = sum p[i] * m[i][k]). Valid while the clip matrix and the target
// stay the same.
struct ClipMap {
    float m[4][4];
};
ClipMap clip_map(const cPS2GraphicsMan* gm);
inline void clip_apply(const ClipMap& c, const t4Vector& p, Vertex& v)
{
    const float(*m)[4] = c.m;
    v.x = p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + p.w * m[3][0];
    v.y = p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + p.w * m[3][1];
    v.z = p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + p.w * m[3][2];
    v.w = p.x * m[0][3] + p.y * m[1][3] + p.z * m[2][3] + p.w * m[3][3];
    float iw = (p.w != 0.0f) ? 1.0f / p.w : 1.0f;
    v.wx = p.x * iw;
    v.wy = p.y * iw;
    v.wz = p.z * iw;
    v.ww = 1.0f;
}

// The depth-sort key of a point (retail's VU0 sort key for alpha-sorted models): w through the clip matrix, scaled
// and clamped by SortZScale.
int sort_key(cPS2GraphicsMan* gm, const t4Vector& v);

// A stand-in for the VU1 programs' lighting (their irradiance input isn't known yet): a raw GS colour value
// (128 = 1.0) from a world-space normal, lit by a fixed key light and a fill.
float stand_in_light(float nx, float ny, float nz);

// A stand-in for the specular term the VU1 character programs put in the vertex alpha (HIGHLIGHT2 adds it to the
// colour): raw GS units.
float stand_in_highlight(float nx, float ny, float nz);

// An irradiance (cIrradiance's ten rows of RGB and a sun channel) at a world normal: the spherical harmonic
// polynomial cIrradiance::AddDirectional builds (rows 0 constant, 1-3 x^2, y^2, z^2, 4-6 xy, xz, yz, 7-9 x, y, z).
void irradiance_at(const float (*rows)[4], const t4Vector& normal, float out[4]);

// A vertex colour channel for an irradiance value: textures are stored at half their colour, so 1.0 is twice 128
// (clamped to 255).
float irradiance_colour(float value);

// A rider shadow natively: the square of the ground (seen straight down, retail's light direction) that its
// shadow texture covers. DrawCharShadowModel records it for the texture it draws into; the ground pass maps
// points into it.
struct ShadowSquare {
    float centreX, centreY, half;
    bool fresh; // its texture was cleared since: the next part drawn places the square again
};
void set_shadow_square(int textureId, const ShadowSquare& square);
// The texture was cleared for a new shadow (ShadowClearLockTexture): the first part drawn into it places its square.
void begin_shadow_square(int textureId);
bool get_shadow_square(int textureId, ShadowSquare& square);

} // namespace gfx
} // namespace port
