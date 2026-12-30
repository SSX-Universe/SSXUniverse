// Copied from SSX (2000)'s decomp (math/eamath.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#ifndef MATH_EAMATH_H
#define MATH_EAMATH_H

#include "common.h"

namespace ssx::online::ssx1::game {

// EA's shared float math helpers, as in the SSX 3 decomp's eamath.h. They are inline: retail's callers contain
// the truncation (cvt.w.s / cvt.s.w) in place.

namespace EA {
namespace Math {

static const float kPi = 3.1415927f;
// ONLINE: the game's own arc sine and tangent (bx/math3d.cpp), not the C library's: what is compared with an angle goes by
// how far off they are. A flip and a spin at once are 0.7853855 here, just under the 0.7853982 that parts one trick from another.
inline float fSqrt(float x);
static const float kASinCoeff[4] = { 0.167702273f, 0.0676585063f, 0.0520050302f, 0.0549847297f };

// The polynomial for the arc sine, asin(x) / x - 1 with t = x * x (SSX Tricky's asinSeries).
inline float asinSeries(float t)
{
    return t * (kASinCoeff[0] + t * (kASinCoeff[1] + t * (kASinCoeff[2] + t * kASinCoeff[3])));
}

inline float fASin(float x)
{
    if (x < -0.70710677f) {
        float t = 1.0f - x * x;
        x = fSqrt(t);
        return x * (asinSeries(t) + 1.0f) + -kPi / 2.0f;
    }
    if (x > 0.70710677f) {
        float t = 1.0f - x * x;
        x = fSqrt(t);
        return kPi / 2.0f - x * (asinSeries(t) + 1.0f);
    }
    float t = x * x;
    return asinSeries(t) * x + x;
}

inline float fATan(float x)
{
    if (x < -1.0f) {
        float t = 1.0f / (x * x + 1.0f);
        x = fSqrt(t);
        return x * (asinSeries(t) + 1.0f) + -kPi / 2.0f;
    }
    if (x > 1.0f) {
        float t = 1.0f / (x * x + 1.0f);
        x = fSqrt(t);
        return kPi / 2.0f - x * (asinSeries(t) + 1.0f);
    }
    float xSq = x * x;
    float t = xSq / (xSq + 1.0f);
    float root = fSqrt(t);
    float result = root * (asinSeries(t) + 1.0f);
    if (x < 0.0f) {
        result = -result;
    }
    return result;
}

// The arc cosine, as pi/2 less the arc sine (SSX 3's inline).
inline float fACos(float x) { return 3.1415927f / 2.0f - fASin(x); }

inline float fAbs(float x)
{ return fabsf(x); }

// The bare instruction: retail's callers have no test for a NaN and no call to sqrtf (SSX 3's name and body).
inline float fSqrt(float x)
{ return sqrtf(fabsf(x)); }

// Truncates towards zero without leaving the FPU.
inline float fTrunc(float x)
{ return truncf(x); }

// Descriptive name (SSX Tricky's): truncates x towards zero and gives the integer as well.
inline int truncate(float& x)
{
    // PORT: in C (games/ssx/port)
    int whole = static_cast<int>(x);
    x = static_cast<float>(whole);
    return whole;
}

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

// REVISIT (user-approved exception, 2026-12-23; docs/style_guide.md): the asm hard-codes $f4, which is close to a
// register pin. Retail has this pair of instructions at 218 sites in 75 functions, and our compiler never picks $f4
// for a cast; that the original was inline asm too is a reasoned guess. Use it only where retail has `cvt.w.s $f4`
// with the mfc1 right after it, and a plain cast everywhere else.
// Descriptive name: truncates towards zero to an int.
inline int floatToInt(float x)
{ return (int)x; }

// The next random number of VU0's R register after seeding it with seed; the result is in [1, 2) (SSX 3's name and body).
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

// The angle of (x, y) (SSX 3's inline).
inline float fATan2(float y, float x)
{
    if (x == 0.0f) {
        if (y == 0.0f) {
            return y;
        }
        if (y >= 0.0f) {
            return 3.1415927f / 2.0f;
        }
        return -(3.1415927f / 2.0f);
    }

    float angle = fATan(y / x);
    if (x < 0.0f) {
        if (y > 0.0f) {
            angle += 3.1415927f;
        } else {
            angle -= 3.1415927f;
        }
    }
    return angle;
}

} // namespace Math
} // namespace EA

// Wraps an angle in radians into [-pi, pi) (SSX 3's name and body).
inline float minradian(float angle)
{
    return angle - EA::Math::fFloor(angle * 0.15915494f + 0.5f) * 6.2831855f;
}

// Clamps x to [lo, hi] (a global helper in the PSP build). SSX 3's name; its body takes the upper clamp with the g++
// minimum operator, while the callers compare and branch. A conditional expression, as in the int overload: with two returns
// cResultsOverlay::updateOverlay doesn't match.
inline float bracket(float lo, float x, float hi) { return x < lo ? lo : hi < x ? hi : x; }

// The int overload (SSX 3's name and body): a conditional expression with the g++ minimum.
inline int bracket(int lo, int x, int hi) { return lo <= x ? (ps2_min(x, hi)) : lo; }

// Moves cur towards target by at most rate (SSX 3's, from the PSP build, which has these two overloads).
inline float rateslide(float cur, float target, float rate)
{
    if (cur > target + rate) {
        return cur - rate;
    }
    if (cur < target - rate) {
        return cur + rate;
    }
    return target;
}

inline int rateslide(int cur, int target, int rate)
{
    if (cur > target + rate) {
        return cur - rate;
    }
    if (cur < target - rate) {
        return cur + rate;
    }
    return target;
}

} // namespace ssx::online::ssx1::game

#endif /* MATH_EAMATH_H */
