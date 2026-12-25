// Copied from SSX Tricky's decomp (bx/math3d.h): changed only to run in SSX Online (// ONLINE:).
#ifndef BX_MATH3D_H
#define BX_MATH3D_H

namespace ssx::online::tricky::game {
struct tquat;

// The functions of bx/math3d (SSX 3's EA::Math).

// The sine and the cosine of an angle.
float fSin(float angle);
float fCos(float angle);
// Both at once.
void fSinCos(float angle, float* sine, float* cosine);

// Spherical interpolation from one quaternion (amount = 0) to another (amount = 1) along the shorter arc.
tquat slerp(const tquat& from, const tquat& to, float amount);

} // namespace ssx::online::tricky::game

#endif /* BX_MATH3D_H */
