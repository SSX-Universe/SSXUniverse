// What draws a mesh that stays with the host (graphics_record.h's add_mesh and skin_draw) needs in one place: for the
// models, riders and the course's surface.
#pragma once

#include <string.h>

#include <utility>

#include "math/matrix.h"
#include "math/vector.h"

#include "graphics_record.h"

namespace port {
namespace gfx {

// A mesh the host holds (add_mesh), let go of with this.
struct HostMesh {
    int id = -1;
    HostMesh() = default;
    HostMesh(HostMesh&& other) noexcept : id(other.id) { other.id = -1; }
    HostMesh& operator=(HostMesh&& other) noexcept
    {
        std::swap(id, other.id);
        return *this;
    }
    ~HostMesh()
    {
        if (id >= 0) remove_mesh(id);
    }
};

inline void load(const t4Matrix& a, float m[4][4])
{
    for (int r = 0; r < 4; r++) {
        m[r][0] = a.Rows[r].Vector.X;
        m[r][1] = a.Rows[r].Vector.Y;
        m[r][2] = a.Rows[r].Vector.Z;
        m[r][3] = a.Rows[r].Vector.W;
    }
}

// out = a then b, row vectors.
inline void multiply(const float a[4][4], const float b[4][4], float out[4][4])
{
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + a[r][3] * b[3][c];
        }
    }
}

const int kBoneRows = 7; // SsxGfxSkin::bones

// Fills a bone's rows: to the host's clip space, and the turn of its normals.
inline void bone_rows(const float toClip[4][4], const float turn[4][4], float* rows)
{
    memcpy(rows, toClip, sizeof(float) * 16);
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) rows[16 + r * 4 + c] = turn[r][c];
        rows[16 + r * 4 + 3] = 0.0f;
    }
}

// The three rows that lead from a vertex's place on the screen back to where it is from the eye (SsxGfxSkin::eye). False if
// there is no eye, in a picture without depth.
inline bool eye_rows(const float toClip[4][4], float rows[12])
{
    const float a[3][3] = {{toClip[0][0], toClip[0][1], toClip[0][3]},
                           {toClip[1][0], toClip[1][1], toClip[1][3]},
                           {toClip[2][0], toClip[2][1], toClip[2][3]}};
    float cofactor[3][3];
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) {
            const int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (c + 1) % 3, c2 = (c + 2) % 3;
            cofactor[r][c] = a[r1][c1] * a[r2][c2] - a[r1][c2] * a[r2][c1];
        }
    }
    const float det = a[0][0] * cofactor[0][0] + a[0][1] * cofactor[0][1] + a[0][2] * cofactor[0][2];
    if (!(det > 1e-20f || det < -1e-20f)) return false;
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) rows[r * 4 + c] = cofactor[c][r] / det;
        rows[r * 4 + 3] = 0.0f;
    }
    return true;
}

// How a box lies in the host's view.
enum class Seen {
    kNot,  // all of it is past one side of the view: nothing to draw
    kEdge, // some of it is nearer than the near plane or past the far one, where the GS did other than a graphics card
           // does (graphics_record.cpp's strip)
    kIn,   // the graphics card draws it as it is
};
inline Seen box_seen(const float low[3], const float high[3], const float toClip[4][4])
{
    int left = 0, right = 0, below = 0, above = 0, near = 0, far = 0;
    for (int i = 0; i < 8; i++) {
        const float p[3] = {i & 1 ? high[0] : low[0], i & 2 ? high[1] : low[1], i & 4 ? high[2] : low[2]};
        float c[4];
        for (int k = 0; k < 4; k++) {
            c[k] = p[0] * toClip[0][k] + p[1] * toClip[1][k] + p[2] * toClip[2][k] + toClip[3][k];
        }
        left += c[0] < -c[3];
        right += c[0] > c[3];
        below += c[1] < -c[3];
        above += c[1] > c[3];
        near += c[2] > c[3] || c[3] <= 0.0f;
        far += c[2] < c[3] * kFarthest;
    }
    if (left == 8 || right == 8 || below == 8 || above == 8 || near == 8) return Seen::kNot;
    return near || far ? Seen::kEdge : Seen::kIn;
}

} // namespace gfx
} // namespace port
