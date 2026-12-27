// Copied from SSX (2000)'s decomp (math/quat.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
// Descriptive file name (the real one isn't known).
#ifndef MATH_QUAT_H
#define MATH_QUAT_H

#include "math/eamath.h"
#include "math/matrix.h"
#include "math/vector.h"

namespace ssx::online::ssx1::game {

float fSin(float angle); // the sine
void fSinCos(float angle, float* sine, float* cosine);

// tquat itself is in math/vector.h, before the empty constructors; see there.

inline tquat tquat::deriv(const t4Vector& angVel) const
{
    tquat r;
    r.W = (-angVel.Vector.X * X - angVel.Vector.Y * Y - angVel.Vector.Z * Z) * 0.5f;
    r.X = (angVel.Vector.X * W + angVel.Vector.Y * Z - angVel.Vector.Z * Y) * 0.5f;
    r.Y = (angVel.Vector.Y * W + angVel.Vector.Z * X - angVel.Vector.X * Z) * 0.5f;
    r.Z = (angVel.Vector.Z * W + angVel.Vector.X * Y - angVel.Vector.Y * X) * 0.5f;
    return r;
}

inline tquat tquat::operator*(float scale) const
{
    tquat r;
    r.W = W * scale;
    r.X = X * scale;
    r.Y = Y * scale;
    r.Z = Z * scale;
    return r;
}

inline void tquat::matrix(t4Matrix& m, const t4Vector& offset) const
{
    m.Rows[3].Vector.X = 0.0f;
    m.Rows[3].Vector.Y = 0.0f;
    m.Rows[3].Vector.Z = 0.0f;
    m.Rows[3].Vector.W = 1.0f;
    m.Rows[3] = offset;
    float x2 = X + X;
    float y2 = Y + Y;
    float z2 = Z + Z;
    float xx = X * x2;
    float xy = X * y2;
    float xz = X * z2;
    float yy = Y * y2;
    float yz = Y * z2;
    float zz = Z * z2;
    float wx = W * x2;
    float wy = W * y2;
    float wz = W * z2;
    m.Rows[0].Vector.X = 1.0f - yy - zz;
    m.Rows[1].Vector.X = xy - wz;
    m.Rows[2].Vector.X = xz + wy;
    m.Rows[0].Vector.Y = xy + wz;
    m.Rows[1].Vector.Y = 1.0f - xx - zz;
    m.Rows[2].Vector.Y = yz - wx;
    m.Rows[0].Vector.Z = xz - wy;
    m.Rows[1].Vector.Z = yz + wx;
    m.Rows[2].Vector.Z = 1.0f - xx - yy;
    m.Rows[0].Vector.W = 0.0f;
    m.Rows[1].Vector.W = 0.0f;
    m.Rows[2].Vector.W = 0.0f;
}

inline void tquat::matrix(t4Matrix& m) const
{
    float x2 = X + X;
    float y2 = Y + Y;
    float z2 = Z + Z;
    float xx = X * x2;
    float xy = X * y2;
    float xz = X * z2;
    float yy = Y * y2;
    float yz = Y * z2;
    float zz = Z * z2;
    float wx = W * x2;
    float wy = W * y2;
    float wz = W * z2;
    m.Rows[0].Vector.X = 1.0f - yy - zz;
    m.Rows[1].Vector.X = xy - wz;
    m.Rows[2].Vector.X = xz + wy;
    m.Rows[0].Vector.Y = xy + wz;
    m.Rows[1].Vector.Y = 1.0f - xx - zz;
    m.Rows[2].Vector.Y = yz - wx;
    m.Rows[0].Vector.Z = xz - wy;
    m.Rows[1].Vector.Z = yz + wx;
    m.Rows[2].Vector.Z = 1.0f - xx - yy;
    m.Rows[3].Vector.X = 0.0f;
    m.Rows[3].Vector.Y = 0.0f;
    m.Rows[3].Vector.Z = 0.0f;
    m.Rows[3].Vector.W = 1.0f;
    m.Rows[0].Vector.W = 0.0f;
    m.Rows[1].Vector.W = 0.0f;
    m.Rows[2].Vector.W = 0.0f;
}
tquat multiplyQuats(const tquat& a, const tquat& b); // the product a * b

// Descriptive name: multiplyQuats in line.
inline tquat multiply(const tquat& a, const tquat& b)
{
    tquat result;
    result.W = a.W * b.W - a.X * b.X - a.Y * b.Y - a.Z * b.Z;
    result.X = a.W * b.X + a.X * b.W + a.Y * b.Z - a.Z * b.Y;
    result.Y = a.W * b.Y + a.Y * b.W + a.Z * b.X - a.X * b.Z;
    result.Z = a.W * b.Z + a.Z * b.W + a.X * b.Y - a.Y * b.X;
    return result;
}

inline tquat& tquat::operator*=(const tquat& q)
{
    return *this = multiplyQuats(*this, q);
}

// Those below are tquat's, with SSX 3's names.
inline void tquat::normalize()
{
    float length = EA::Math::fSqrt(X * X + Y * Y + Z * Z + W * W);
    if (length != 0.0f) {
        float scale = 1.0f / length;
        W *= scale;
        X *= scale;
        Y *= scale;
        Z *= scale;
    } else {
        W = 1.0f;
    }
}
inline void tquat::rotate(const t4Vector& axis, float angle)
{
    float sine;
    float cosine;
    fSinCos(angle * 0.5f, &sine, &cosine);
    tquat rotation(cosine, sine * axis.Vector.X, sine * axis.Vector.Y, sine * axis.Vector.Z);
    *this = multiplyQuats(*this, rotation);
}
inline void tquat::prerotate(const t4Vector& axis, float angle)
{
    float sine;
    float cosine;
    fSinCos(angle * 0.5f, &sine, &cosine);
    *this = multiplyQuats(tquat(cosine, sine * axis.Vector.X, sine * axis.Vector.Y, sine * axis.Vector.Z), *this);
}
// A scalar times a t3Vector, the scalar first (tquat::xform's products have it as their first operand).
inline t3Vector operator*(float scale, const t3Vector& v)
{
    return t3Vector(scale * v.Vector.X, scale * v.Vector.Y, scale * v.Vector.Z);
}
// This game's form (cRollerNode::getBodyPose and its constructor): the direction's w is asserted and the scaling is
// in line.
inline t4Vector tquat::xform(const t4Vector& v) const
{
    const t3Vector& axis = imaginary();
    const t3Vector& p = reinterpret_cast<const t3Vector&>(v);
    t3Vector cross = axis % p;
    t3Vector cross2 = axis % cross;
    return t4Vector(p + (W + W) * cross + 2.0f * cross2, 0.0f);
}
inline tquat tquat::invert() const
{
    tquat result = *this;
    result.X = -result.X;
    result.Y = -result.Y;
    result.Z = -result.Z;
    return result;
}
inline void tquat::getAngleAxis(float& angle, t4Vector& axis) const
{
    if (W > 0.0f) {
        angle = 2.0f * EA::Math::fACos(1.0f < W ? 1.0f : W);
        axis = t4Vector(X, Y, Z, 0.0f) / fSin(angle * 0.5f);
    } else {
        angle = 2.0f * EA::Math::fACos(-(W < -1.0f ? -1.0f : W));
        axis = t4Vector(X, Y, Z, 0.0f) / fSin(angle * -0.5f);
    }
}

struct tquat;
float fCos(float x); // the cosine
tquat slerp(const tquat& from, const tquat& to, float t);
using ::fabsf; // ONLINE: the library's

} // namespace ssx::online::ssx1::game

#endif /* MATH_QUAT_H */
