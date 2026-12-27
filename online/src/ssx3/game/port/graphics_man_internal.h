// Copied from SSX Universe's SSX 3 port (games/ssx3/port/game/graphics_man_internal.h): changed only to run in SSX Online (// ONLINE:).
// Helpers graphics_man.cpp shares with the other native renderer files (graphics_3d.cpp, graphics_char.cpp).
#pragma once

#include "simd.h"
#include "port/graphics_native.h"

namespace ssx::online::ssx3::game {

class cPS2GraphicsMan;
struct t4Vector;

namespace port {
namespace gfx {

// Queues a primitive with the manager's current draw state and the active view's scissor rectangle; returns count
// vertices to fill.
Vertex* queue_draw(cPS2GraphicsMan* gm, Primitive primitive, bool textured, int count);
// A mesh moved by bones, with the same state (add_skin).
void queue_skin(cPS2GraphicsMan* gm, bool textured, const SsxGfxSkin& skin);
// Several triangle strips as one draw: lengths holds how many of the count vertices each takes, one after another.
Vertex* queue_strips(cPS2GraphicsMan* gm, bool textured, int count, const int* lengths, int strips);

// A world point through the clip matrix (CurrentNetMatrix) and the VU1 programs' screen scale and offset, as clip space
// for the current target.
void clip_vertex(const cPS2GraphicsMan* gm, const t4Vector& p, Vertex& v);

// clip_vertex's whole map (the clip matrix, the screen scale and offset, the target's size and GL clip space) as one
// matrix, for loops over many vertices: build it once with clip_map, then clip_apply each point (same results as
// clip_vertex; a point is a row vector, out[k] = sum p[i] * m[i][k]). Valid while the clip matrix and the target
// stay the same.
// ONLINE: points are taken relative to the eye, and m is for those. On top of the mountain a point is 7 km from the middle
// of the world: put through one matrix with the eye's place in it, its sums round by a millimetre and more, otherwise in every
// picture, and its depth by a third of a metre at 100 m, so that the course shook and its surfaces fought.
struct ClipMap {
    float m[4][4];
    float eye[3]; // 0 for points that are in the camera's space already
};
ClipMap clip_map(const cPS2GraphicsMan* gm);
// The same for points that another matrix than the clip matrix takes to clip space.
ClipMap clip_map(const cPS2GraphicsMan* gm, const t4Matrix& net);
inline void clip_apply(const ClipMap& c, const t4Vector& p, Vertex& v)
{
    const float(*m)[4] = c.m;
    const float x = p.x - c.eye[0] * p.w, y = p.y - c.eye[1] * p.w, z = p.z - c.eye[2] * p.w;
    v.x = x * m[0][0] + y * m[1][0] + z * m[2][0] + p.w * m[3][0];
    v.y = x * m[0][1] + y * m[1][1] + z * m[2][1] + p.w * m[3][1];
    v.z = x * m[0][2] + y * m[1][2] + z * m[2][2] + p.w * m[3][2];
    v.w = x * m[0][3] + y * m[1][3] + z * m[2][3] + p.w * m[3][3];
}

// The models' per-vertex maths, four lanes at a time. A matrix's rows (a point is a row vector, as in clip_apply).
struct Rows {
    __m128 r[4];
};
inline Rows load_rows(const float (*m)[4])
{
    return {{_mm_loadu_ps(m[0]), _mm_loadu_ps(m[1]), _mm_loadu_ps(m[2]), _mm_loadu_ps(m[3])}};
}
inline __m128 rotate(const Rows& m, float x, float y, float z)
{
    return _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_set1_ps(x), m.r[0]), _mm_mul_ps(_mm_set1_ps(y), m.r[1])),
                      _mm_mul_ps(_mm_set1_ps(z), m.r[2]));
}
inline __m128 transform(const Rows& m, float x, float y, float z)
{
    return _mm_add_ps(rotate(m, x, y, z), m.r[3]);
}
// a, then b, as one matrix.
inline Rows multiply(const Rows& a, const Rows& b)
{
    Rows out;
    for (int i = 0; i < 4; i++) {
        float v[4];
        _mm_storeu_ps(v, a.r[i]);
        out.r[i] = _mm_add_ps(rotate(b, v[0], v[1], v[2]), _mm_mul_ps(_mm_set1_ps(v[3]), b.r[3]));
    }
    return out;
}
// ONLINE: a world point through a clip map.
inline __m128 transform(const ClipMap& c, const Rows& clip, float x, float y, float z)
{
    return transform(clip, x - c.eye[0], y - c.eye[1], z - c.eye[2]);
}
// ONLINE: a matrix that places something in the world, then a clip map (its rows), as one matrix.
inline Rows multiply(const Rows& place, const ClipMap& c, const Rows& clip)
{
    Rows near = place;
    near.r[3] = _mm_sub_ps(near.r[3], _mm_setr_ps(c.eye[0], c.eye[1], c.eye[2], 0.0f));
    return multiply(near, clip);
}
// irradiance_at (below) with its result still in lanes.
inline __m128 irradiance_lanes(const float (*rows)[4], __m128 normal)
{
    const __m128 sq = _mm_mul_ps(normal, normal);
    const float len2 = _mm_cvtss_f32(sq) + _mm_cvtss_f32(_mm_shuffle_ps(sq, sq, 1)) + _mm_cvtss_f32(_mm_shuffle_ps(sq, sq, 2));
    __m128 n = _mm_setr_ps(0.0f, 0.0f, 1.0f, 0.0f);
    if (len2 > 1e-12f) {
        n = _mm_div_ps(normal, _mm_sqrt_ps(_mm_set1_ps(len2)));
    }
    const __m128 x = _mm_shuffle_ps(n, n, _MM_SHUFFLE(0, 0, 0, 0));
    const __m128 y = _mm_shuffle_ps(n, n, _MM_SHUFFLE(1, 1, 1, 1));
    const __m128 z = _mm_shuffle_ps(n, n, _MM_SHUFFLE(2, 2, 2, 2));
    auto row = [rows](int k) { return _mm_loadu_ps(rows[k]); };
    auto mad = [](__m128 a, __m128 b, __m128 c) { return _mm_add_ps(_mm_mul_ps(a, b), c); };
    const __m128 ex = mad(x, row(1), mad(y, row(4), mad(z, row(5), row(7))));
    const __m128 ey = mad(y, row(2), mad(z, row(6), row(8)));
    const __m128 ez = mad(z, row(3), row(9));
    return mad(x, ex, mad(y, ey, mad(z, ez, row(0))));
}
// Scales colour lanes and clamps them to a GS colour's 0..255.
inline __m128 colour_lanes(__m128 value, float scale)
{
    return _mm_min_ps(_mm_max_ps(_mm_mul_ps(value, _mm_set1_ps(scale)), _mm_setzero_ps()), _mm_set1_ps(255.0f));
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
// shadow texture covers, recorded for the texture; the ground pass maps points into it.
struct ShadowSquare {
    float centreX, centreY, half;
};
void set_shadow_square(int textureId, const ShadowSquare& square);
// Forgets a texture's square: it was cleared for a new shadow (ShadowClearLockTexture), or removed.
void remove_shadow_square(int textureId);
// Draws the rider DrawCharShadowModel gathered into the locked texture and records its square (RestoreFrameLock).
void finish_shadow(cPS2GraphicsMan* gm);
bool get_shadow_square(int textureId, ShadowSquare& square);

} // namespace gfx
} // namespace port

} // namespace ssx::online::ssx3::game
