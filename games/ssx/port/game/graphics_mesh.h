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

// How a box lies in the host's view.
enum class Seen {
    kNot,  // all of it is past one side of the view: nothing to draw
    kEdge, // some of it is nearer than the near plane or past the far one, where the GS did other than a graphics card
           // does (graphics_record.cpp's strip)
    kIn,   // the graphics card draws it as it is
};
inline Seen box_seen(const float low[3], const float high[3], const float toClip[4][4])
{
    // Four corners at a time.
    typedef float Four __attribute__((vector_size(16)));
    typedef int Bits __attribute__((vector_size(16)));
    const Four x = {low[0], high[0], low[0], high[0]}, y = {low[1], low[1], high[1], high[1]};
    Bits left = {}, right = {}, below = {}, above = {}, near = {}, far = {}; // -1 for each corner that is
    for (int i = 0; i < 2; i++) {
        const float z = i ? high[2] : low[2];
        Four c[4];
        for (int k = 0; k < 4; k++) c[k] = x * toClip[0][k] + y * toClip[1][k] + z * toClip[2][k] + toClip[3][k];
        left += (Bits)(c[0] < -c[3]);
        right += (Bits)(c[0] > c[3]);
        below += (Bits)(c[1] < -c[3]);
        above += (Bits)(c[1] > c[3]);
        near += (Bits)(c[2] > c[3]) | (Bits)(c[3] <= 0.0f);
        far += (Bits)(c[2] < c[3] * kFarthest);
    }
    const auto count = [](Bits b) { return -(b[0] + b[1] + b[2] + b[3]); };
    if (count(left) == 8 || count(right) == 8 || count(below) == 8 || count(above) == 8) return Seen::kNot;
    const int nearer = count(near);
    if (nearer == 8) return Seen::kNot;
    return nearer || count(far) ? Seen::kEdge : Seen::kIn;
}

} // namespace gfx
} // namespace port
