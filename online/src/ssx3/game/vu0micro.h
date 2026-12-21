// Copied from SSX 3 (the decomp's src/../include/vu0micro.h).
#ifndef VU0MICRO_H
#define VU0MICRO_H

#include <string.h>
#include "vector.h"

namespace ssx::online::ssx3::game {

// VU0 microprogram calls.
//
// On the PS2 these load fixed vf registers and run a VU0 micro subroutine (vcallms). The port has no VU0, so each
// helper is C++ with the same interface, worked out from the microcode retail uploads (the chain at 0x43BD00): the
// same tests and the same result codes. One difference: the launcher can show more to the left and right than the
// PS2's 4:3 screen, so the box clip's side planes move out with it (gVu0ClipWiden).

// The picture's width over the 4:3 screen's, 1 or more (port/game/graphics_record.cpp).
extern float gVu0ClipWiden;
// Testing: every test answers "visible" (SSX3AR_NO_CULLING).
extern bool gVu0CullOff;

// Micro subroutine 0x570: the box min..max against the clip volume of m. Each corner gets the VU's six CLIP bits
// (+x -x +y -y +z -z against |w|). vi1 = all corners' bits or'd (0: wholly inside), vi2 = and'd (not 0: wholly
// outside one plane).
inline void vu0Micro570(const t4Vector& min, const t4Vector& max, const t4Matrix& m, int& vi1, int& vi2)
{
    int any = 0;
    int all = 0x3F;
    if (gVu0CullOff) {
        vi1 = 0;
        vi2 = 0;
        return;
    }
    const float(*r)[4] = m.Matrix.M;
    const float xs[2] = { min.x, max.x };
    const float ys[2] = { min.y, max.y };
    const float zs[2] = { min.z, max.z };
    for (int i = 0; i < 8; i++) {
        float x = xs[i & 1];
        float y = ys[(i >> 1) & 1];
        float z = zs[i >> 2];
        float cx = r[3][0] + r[2][0] * z + r[1][0] * y + r[0][0] * x;
        float cy = r[3][1] + r[2][1] * z + r[1][1] * y + r[0][1] * x;
        float cz = r[3][2] + r[2][2] * z + r[1][2] * y + r[0][2] * x;
        float w = r[3][3] + r[2][3] * z + r[1][3] * y + r[0][3] * x;
        if (w < 0.0f) {
            w = -w;
        }
        float side = w * gVu0ClipWiden;
        int code = (cx > side) | (cx < -side) << 1 | (cy > w) << 2 | (cy < -w) << 3 | (cz > w) << 4 | (cz < -w) << 5;
        any |= code;
        all &= code;
    }
    vi1 = any;
    vi2 = all;
}

// Point-in-triangle test behind gIsPointInsideTri: nonzero when point lies inside the triangle a, b, c (taken as
// a prism along the triangle's normal: the point is on the inner side of all three edges).
inline int vu0Micro6E0(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& point)
{
    t4Vector ab = b - a;
    t4Vector bc = c - b;
    t4Vector ca = a - c;
    t4Vector n = ab % (c - a);
    float s0 = ((ab % (point - a)) * n);
    float s1 = ((bc % (point - b)) * n);
    float s2 = ((ca % (point - c)) * n);
    return (s0 >= 0.0f && s1 >= 0.0f && s2 >= 0.0f) ? 1 : 0;
}

// The sphere's distance from a plane.
inline float vu0PlaneDistance(const t4Vector& plane, const t4Vector& sphere)
{
    return plane.x * sphere.x + plane.y * sphere.y + plane.z * sphere.z + plane.w;
}

// Micro subroutine 0x828: a sphere against a vis curtain (cOcclusionMan::isSphereOccluded): 1 = hidden, the sphere is
// wholly on the inner side of all five planes (the curtain's own and the four through the eye and its edges).
inline int vu0Micro828(const t4Vector* planes, const t4Vector& sphere)
{
    if (gVu0CullOff) {
        return 0;
    }
    for (int i = 0; i < 5; i++) {
        if (vu0PlaneDistance(planes[i], sphere) - sphere.w < 0.0f) {
            return 0;
        }
    }
    return 1;
}

// Micro subroutine 0x948: a sphere sorted against a vis curtain (FrustumCallback): 0 = hidden, 1 = clear of it
// (wholly on the outer side of a plane), 2 = crossing it.
inline int vu0Micro948(const t4Vector* planes, const t4Vector& sphere)
{
    if (gVu0CullOff) {
        return 1;
    }
    int result = 0;
    for (int i = 0; i < 5; i++) {
        float distance = vu0PlaneDistance(planes[i], sphere);
        if (distance + sphere.w < 0.0f) {
            return 1;
        }
        if (distance - sphere.w < 0.0f) {
            result = 2;
        }
    }
    return result;
}

// What retail keeps in VU0's data memory and registers between calls (main/gamerender.cpp).
struct tVu0CullState {
    const t4Matrix* clip = 0;         // quadword 0x40: the view's clip matrix (loadClipMatrices)
    const t4Matrix* guardband = 0;    // quadword 0x44: the guard band's
    const t4Vector* curtains[2] = {}; // from quadword 0x50: the active curtains' planes (loadOcclusionSlot)
    int cellAny = 0;                  // vi1 and vi2 of the last vu0Micro570Cell
    int cellAll = 0;
    int code = 0;                     // vi1 of the last vu0MicroDB8
};
extern tVu0CullState gVu0Cull;

// Nash cell box clip, started asynchronously on the PS2: the box is (key + corners[0]) to (key + corners[1]) cell
// sizes, the size a float in key[3]. vu0Micro570Result picks up the codes.
inline void vu0Micro570Cell(const int* key, const t4Vector* corners, const t4Matrix& m)
{
    float size;
    memcpy(&size, &key[3], sizeof(size));
    t4Vector min((key[0] + corners[0].x) * size, (key[1] + corners[0].y) * size, (key[2] + corners[0].z) * size, 1.0f);
    t4Vector max((key[0] + corners[1].x) * size, (key[1] + corners[1].y) * size, (key[2] + corners[1].z) * size, 1.0f);
    vu0Micro570(min, max, m, gVu0Cull.cellAny, gVu0Cull.cellAll);
}

inline void vu0Micro570Result(int& vi1, int& vi2)
{
    vi1 = gVu0Cull.cellAny;
    vi2 = gVu0Cull.cellAll;
}

// Micro subroutine 0xEF0: 2 = one of the curtains in visMask hides the sphere, else 0.
inline int vu0MicroEF0(const t4Vector& sphere, unsigned int visMask)
{
    for (int i = 0; i < 2; i++) {
        if ((visMask & (1u << i)) && gVu0Cull.curtains[i] && vu0Micro828(gVu0Cull.curtains[i], sphere) == 1) {
            return 2;
        }
    }
    return 0;
}

// Micro subroutine 0xDB8, started asynchronously on the PS2: a box and its sphere against the view and the curtains
// in visMask. The code is 1 = outside the view, 2 = hidden by a curtain, 0 = wholly inside, 3 = inside the guard band,
// so it needs no clipping, 4 = crossing that too.
inline void vu0MicroDB8(const t4Vector& min, const t4Vector& max, const t4Vector& sphere, unsigned int visMask)
{
    int any;
    int all;
    vu0Micro570(min, max, *gVu0Cull.clip, any, all);
    if (all != 0) {
        gVu0Cull.code = 1;
    } else if (vu0MicroEF0(sphere, visMask) == 2) {
        gVu0Cull.code = 2;
    } else if (any == 0) {
        gVu0Cull.code = 0;
    } else {
        vu0Micro570(min, max, *gVu0Cull.guardband, any, all);
        gVu0Cull.code = any == 0 ? 3 : 4;
    }
}

// The code the last vu0MicroDB8 test left.
inline int vu0MicroDB8Result() { return gVu0Cull.code; }

} // namespace ssx::online::ssx3::game

#endif /* VU0MICRO_H */
