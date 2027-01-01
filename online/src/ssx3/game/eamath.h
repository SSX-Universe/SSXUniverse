// Copied from SSX 3 (the decomp's include/eamath.h).
#ifndef EAMATH_H
#define EAMATH_H

#include "ssx/core/same_math.h"
#include <math.h>
#include <string.h>
#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// EA's shared float math helpers. fSin, fCos, fSinCos, fASin and fATan are real functions; the rest are inline
// (on PS2 they compile to expf/logf calls or to inline instructions).
namespace EA {
namespace Math {

// From the PSP debug map (EA::Math::kPi, file-local in every object that includes this header). It must stay
// visible in the translation unit: `180.0f / kPi` then folds to retail's 0x42652EE0 at compile time.
static const float kPi = 3.1415927f;

float fATan(float x);
float fASin(float x);
float fSin(float x);
float fCos(float x);
void fSinCos(float angle, float& sine, float& cosine);

inline float fExp(float x) { return ssx::same::Exp(x); }
inline float fLog(float x) { return ssx::same::Log(x); }
// The arc cosine, as pi/2 less the arc sine (EA::Math::fACos in the PSP build is a real function; the PS2 inlines it).
inline float fACos(float x) { return kPi / 2.0f - fASin(x); }
inline float fAbs(float x) { return fabsf(x); }
// PORT: the EE's square root takes a negative number's size (1 - x * x just below 0, in fASin), not NaN.
inline float fSqrt(float x) { return sqrtf(fabsf(x)); }

// Truncates towards zero without leaving the FPU.
inline float fTrunc(float x) { return truncf(x); }

inline float fFloor(float x)
{
    float f = fTrunc(x);
    if (x < f) {
        f -= 1.0f;
    }
    return f;
}

inline float fCeil(float x)
{
    float f = fTrunc(x);
    if (f < x) {
        f += 1.0f;
    }
    return f;
}

// The next VU0 R-register random number after seeding R with `seed` (result in [1, 2)).
inline float fVURandom(float seed)
{
    // VU0's R register: vrinit keeps the seed's mantissa with exponent 0 (a float in [1, 2)), vrnext steps a
    // 23-bit shift register (taps at bits 4 and 22).
    unsigned int bits;
    memcpy(&bits, &seed, 4);
    unsigned int r = (bits & 0x007FFFFF) | 0x3F800000;
    unsigned int feedback = ((r >> 4) & 1) ^ ((r >> 22) & 1);
    r = (((r << 1) ^ feedback) & 0x007FFFFF) | 0x3F800000;
    float result;
    memcpy(&result, &r, 4);
    return result;
}

inline float fPow(float x, float y) { return fExp(fLog(x) * y); }

inline float fMin(float a, float b) { return a < b ? a : b; }

inline float fMax(float a, float b) { return a > b ? a : b; }

inline float fATan2(float y, float x)
{
    if (x == 0.0f) {
        if (y == 0.0f) {
            return y;
        }
        if (y >= 0.0f) {
            return 1.5707964f;
        }
        return -1.5707964f;
    }

    float angle = fATan(y / x);
    if (x < 0.0f) {
        if (y > 0.0f) {
            angle += kPi;
        } else {
            angle -= kPi;
        }
    }
    return angle;
}

} // namespace Math
} // namespace EA

// The rotation as an angle about a unit axis (tquat::getAngleAxis in the PSP build). Below 1e-5 radians the axis is
// the x axis. Retail clamps w with min.s/max.s, so the g++ operators.
inline void tquat::getAngleAxis(float& angle, t4Vector& axis) const
{
    if (w > 0.0f) {
        angle = 2.0f * EA::Math::fACos(ps2_min(w, 1.0f));
        if (angle >= 1e-5f) {
            axis = t4Vector(x, y, z, 0.0f) / EA::Math::fSin(angle * 0.5f);
        } else {
            axis = t4Vector::XAxis;
        }
    } else {
        angle = 2.0f * EA::Math::fACos(-(ps2_max(w, -1.0f)));
        if (angle >= 1e-5f) {
            axis = t4Vector(x, y, z, 0.0f) / EA::Math::fSin(angle * -0.5f);
        } else {
            axis = t4Vector::XAxis;
        }
    }
}

// t2vect::operator~ in the PSP build: the vector's length.
inline float t2Vector::operator~() const { return EA::Math::fSqrt(x * x + y * y); }

// The unit vector, or the vector itself when its length is 0 (t2vect::operator! in the PSP build). Returning
// constructed vectors keeps x in a register and reloads y for the zero case, as retail does.
inline t2Vector t2Vector::operator!() const
{
    float length = ~*this;
    if (length != 0.0f) {
        float inv = 1.0f / length;
        return t2Vector(x * inv, y * inv);
    }
    return t2Vector(x, y);
}

// t3Vector operators that need the math helpers (t3vect in the PSP build).
inline float t3Vector::operator~() const
{
    return EA::Math::fSqrt(x * x + y * y + z * z);
}

// The unit vector, or the vector itself when its length is 0. Retail keeps the components in registers for the
// length and the scaling (hence the locals) but reloads them for the zero case.
inline t3Vector t3Vector::operator!() const
{
    t3Vector result;
    float vx = x;
    float vy = y;
    float vz = z;
    float length = EA::Math::fSqrt(vx * vx + vy * vy + vz * vz);
    if (length != 0.0f) {
        float inv = 1.0f / length;
        result.x = vx * inv;
        result.y = vy * inv;
        result.z = vz * inv;
    } else {
        result.x = x;
        result.y = y;
        result.z = z;
    }
    return result;
}

// Degrees to radians (a global helper in the PSP build). Its pi has six digits, not kPi: retail's factor is
// 0x3C8EFA36 (36 copies in .lit4) and deg2rad(180) is 0x40490FDC, one ulp above kPi.
inline float deg2rad(float degrees) { return degrees * (3.141593f / 180.0f); }

// Table sine and cosine (PSP name; the PSP build's sincos is out of line, the PS2's is inline).
// Fills a table of 640 sine values, 512 steps to a turn, and returns it (unnamed; render/vifpacket).
float* buildSinTable(float* table);

class cSinCosTable {
public:
    // The sine table: 512 steps per turn, the cosine 128 entries on (PSP name).
    static float gSinCosTable[640];

    static void sincos(float angle, float& s, float& c)
    {
        int index = static_cast<int>(angle * (256.0f / EA::Math::kPi)) & 0x1FF;
        s = gSinCosTable[index];
        c = gSinCosTable[index + 0x80];
    }
    // The sine from the table (PSP name).
    static float use_fsin(float angle) { return gSinCosTable[static_cast<int>(angle * (256.0f / EA::Math::kPi)) & 0x1FF]; }
};

// The grow of a confirm pulse: a sine wobble of the given amplitude that settles as t reaches 1 (a global helper in
// the PSP build).
inline float getConfirmScaleMult(float t, float amp)
{
    return cSinCosTable::use_fsin(t * 12.566371f) * amp * (1.0f - t * t) + 1.0f;
}

// Wraps an angle in radians into [-pi, pi).
inline float minradian(float angle)
{
    return angle - EA::Math::fFloor(angle * 0.15915494f + 0.5f) * 6.2831855f;
}

// Moves cur towards target by at most rate (a global helper in the PSP build).
inline float rateslide(float cur, float target, float rate)
{
    float result;
    if (target + rate < cur) {
        result = cur - rate;
    } else if (cur < target - rate) {
        result = cur + rate;
    } else {
        result = target;
    }
    return result;
}

// The int overload (rateslide(int, int, int) in the PSP build).
inline int rateslide(int cur, int target, int rate)
{
    int result;
    if (target + rate < cur) {
        result = cur - rate;
    } else if (cur < target - rate) {
        result = cur + rate;
    } else {
        result = target;
    }
    return result;
}

// Clamps x to [lo, hi] (a global helper in the PSP build). The upper clamp is the g++ minimum operator, which
// compiles to min.s. Written as an if with one result local (not a conditional expression): retail loads hi
// before the lo test, e.g. cRailslideMotion::setCrookedAngle.
inline float bracket(float lo, float x, float hi)
{
    float result;
    if (lo <= x) {
        result = ps2_min(x, hi);
    } else {
        result = lo;
    }
    return result;
}

// The int overload (bracket(int, int, int) in the PSP build): a conditional expression with the g++ minimum.
inline int bracket(int lo, int x, int hi) { return lo <= x ? (ps2_min(x, hi)) : lo; }

// 0 below lo, 1 above hi, and the fraction of the way from lo to hi in between (a global helper in the PSP build).
inline float rampStep(const float lo, const float hi, const float x)
{
    float result;
    if (lo <= x) {
        if (x <= hi) {
            result = (x - lo) / (hi - lo);
        } else {
            result = 1.0f;
        }
    } else {
        result = 0.0f;
    }
    return result;
}

// Moves current part of the way towards target, keeping the fraction smoothness of the old value, and puts the
// result in both result and current (a global helper in the PSP build).
inline void asymptote(t4Vector& result, t4Vector& current, const t4Vector& target, float smoothness)
{
    result = smoothness * current + (1.0f - smoothness) * target;
    current = result;
}

// The point at w on the cubic whose coefficient rows are emat: (w^3, w^2, w, 1) times emat (a global helper in the
// PSP build). The PSP writes v through the float& accessors t4vect::w()/z()/y()/x(); the references stand in for
// them, so that GCC does not keep the address of v.w in a callee-saved register across a caller loop.
inline t4Vector splineEval(const t4Matrix& emat, float w)
{
    t4Vector v;
    float& vx = v.x;
    float& vy = v.y;
    float& vz = v.z;
    float& vw = v.w;
    vw = 1.0f;
    vz = w;
    vy = w * vz;
    vx = w * vy;
    return emat * v;
}

// The cubic's tangent at w: (3w^2, 2w, 1, 0) times emat (a global helper in the PSP build).
inline t4Vector splineSlope(const t4Matrix& emat, float w)
{
    t4Vector v;
    float& vx = v.x;
    float& vy = v.y;
    float& vz = v.z;
    float& vw = v.w;
    vw = 0.0f;
    vz = 1.0f;
    vy = w * 2.0f;
    vx = w * (w * 3.0f);
    return emat * v;
}

// t3Matrix helpers that need fSinCos (t3mat in the PSP build).
inline void t3Matrix::setRotation(const t3Vector& axis, float angle)
{
    float s, c;
    EA::Math::fSinCos(angle, s, c);
    float t = 1.0f - c;
    float tx = t * axis.x;
    float ty = t * axis.y;
    float tz = t * axis.z;
    float sx = s * axis.x;
    float sy = s * axis.y;
    float sz = s * axis.z;
    Matrix.M[0][0] = tx * axis.x + c;
    Matrix.M[1][0] = tx * axis.y + sz;
    Matrix.M[2][0] = tx * axis.z - sy;
    Matrix.M[0][1] = ty * axis.x - sz;
    Matrix.M[1][1] = ty * axis.y + c;
    Matrix.M[2][1] = ty * axis.z + sx;
    Matrix.M[0][2] = tz * axis.x + sy;
    Matrix.M[1][2] = tz * axis.y - sx;
    Matrix.M[2][2] = tz * axis.z + c;
}

inline void t3Matrix::rotate(const t3Vector& axis, float angle)
{
    t3Matrix rotation;
    rotation.setRotation(axis, angle);
    *this *= rotation;
}

// t4Matrix helpers that need fSinCos (t4mat in the PSP build).
inline void t4Matrix::makeAnimMat(const t3Vector& pos, const t3Vector& rot)
{
    float sx, cx, sy, cy, sz, cz;
    EA::Math::fSinCos(rot.x, sx, cx);
    EA::Math::fSinCos(rot.y, sy, cy);
    EA::Math::fSinCos(rot.z, sz, cz);
    float sxsy = sx * sy;
    float cxsz = cx * sz;
    Matrix.M[0][0] = cy * cz;
    Matrix.M[0][1] = -cy * sz;
    Matrix.M[0][2] = sy;
    Matrix.M[0][3] = 0.0f;
    Matrix.M[1][0] = sxsy * cz + cxsz;
    Matrix.M[1][1] = cx * cz - sxsy * sz;
    Matrix.M[1][2] = -sx * cy;
    Matrix.M[1][3] = 0.0f;
    Matrix.M[2][0] = sx * sz - cx * sy * cz;
    Matrix.M[2][1] = cxsz * sy + sx * cz;
    Matrix.M[2][2] = cx * cy;
    Matrix.M[2][3] = 0.0f;
    Matrix.M[3][0] = pos.x;
    Matrix.M[3][1] = pos.y;
    Matrix.M[3][2] = pos.z;
    Matrix.M[3][3] = 1.0f;
}

inline void t4Matrix::makeAnimDerivMat(const t3Vector& rot)
{
    float sy, cy, sz, cz;
    EA::Math::fSinCos(rot.y, sy, cy);
    EA::Math::fSinCos(rot.z, sz, cz);
    Matrix.M[0][0] = cy * cz;
    Matrix.M[0][1] = -cy * sz;
    Matrix.M[0][2] = sy;
    Matrix.M[0][3] = 0.0f;
    Matrix.M[1][0] = sz;
    Matrix.M[1][1] = cz;
    Matrix.M[1][2] = 0.0f;
    Matrix.M[1][3] = 0.0f;
    Matrix.M[2][0] = 0.0f;
    Matrix.M[2][1] = 0.0f;
    Matrix.M[2][2] = 1.0f;
    Matrix.M[2][3] = 0.0f;
    Matrix.M[3][0] = 0.0f;
    Matrix.M[3][1] = 0.0f;
    Matrix.M[3][2] = 0.0f;
    Matrix.M[3][3] = 1.0f;
}

// The rotation by angle about axis (PSP tquat::setrotation): *this = tQuaternion(cos, sin * axis).
inline void tquat::setrotation(const t4Vector& axis, float angle)
{
    float s, c;
    EA::Math::fSinCos(angle * 0.5f, s, c);
    *this = tQuaternion(c, s * axis.x, s * axis.y, s * axis.z);
}

inline void t4Matrix::setRotation(const t4Vector& axis, float angle)
{
    float s, c;
    EA::Math::fSinCos(angle, s, c);
    float t = 1.0f - c;
    float tx = t * axis.x;
    float ty = t * axis.y;
    float tz = t * axis.z;
    float sx = s * axis.x;
    float sy = s * axis.y;
    float sz = s * axis.z;
    Matrix.M[0][0] = tx * axis.x + c;
    Matrix.M[1][0] = tx * axis.y + sz;
    Matrix.M[2][0] = tx * axis.z - sy;
    Matrix.M[3][0] = 0.0f;
    Matrix.M[0][1] = ty * axis.x - sz;
    Matrix.M[1][1] = ty * axis.y + c;
    Matrix.M[2][1] = ty * axis.z + sx;
    Matrix.M[3][1] = 0.0f;
    Matrix.M[0][2] = tz * axis.x + sy;
    Matrix.M[1][2] = tz * axis.y - sx;
    Matrix.M[2][2] = tz * axis.z + c;
    Matrix.M[3][2] = 0.0f;
    Matrix.M[0][3] = 0.0f;
    Matrix.M[1][3] = 0.0f;
    Matrix.M[2][3] = 0.0f;
    Matrix.M[3][3] = 1.0f;
}

inline void t4Matrix::rotate(const t4Vector& axis, float angle)
{
    t4Matrix rotation;
    rotation.setRotation(axis, angle);
    *this *= rotation;
}

inline void t4Matrix::preRotate(const t4Vector& axis, float angle)
{
    t4Matrix old(*this);
    t4Vector offset = old.getOffset();
    old.setOffset(t4Vector::Origin);
    setRotation(axis, angle);
    setOffset(offset);
    *this *= old;
}

// From animation/animmodel.h.
// A quaternion (PSP name). Only what decompiled code uses is declared.
inline void tquat::setAxisAngle(const t4Vector& axis, float angle)
{
    float s;
    float c;
    EA::Math::fSinCos(angle * 0.5f, s, c);
    w = c;
    x = s * axis.x;
    y = s * axis.y;
    z = s * axis.z;
}

// Turns the quaternion by angle about axis (PSP tquat::rotate, which asserts axis.w == 0 first).
inline void tquat::rotate(const t4Vector& axis, float angle)
{
    float s;
    float c;
    EA::Math::fSinCos(angle * 0.5f, s, c);
    *this = *this * tQuaternion(c, s * axis.x, s * axis.y, s * axis.z);
}

// The same turn applied on the left (PSP tquat::prerotate).
inline void tquat::prerotate(const t4Vector& axis, float angle)
{
    float s;
    float c;
    EA::Math::fSinCos(angle * 0.5f, s, c);
    *this = tQuaternion(c, s * axis.x, s * axis.y, s * axis.z) * *this;
}

} // namespace ssx::online::ssx3::game

#endif /* EAMATH_H */
