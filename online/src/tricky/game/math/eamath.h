// Copied from SSX Tricky's decomp (math/eamath.h): changed only to run in SSX Online (// ONLINE:).
#ifndef MATH_EAMATH_H
#define MATH_EAMATH_H

namespace ssx::online::tricky::game {
// EA's shared float math helpers (SSX 3's names).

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

// The arc cosine, as pi/2 less the arc sine.
inline float fACos(float x) { return kPi / 2.0f - fASin(x); }

// PORT: the EE's float instructions as C (games/tricky/port), as in SSX 3's eamath.h.
inline float fAbs(float x) { return fabsf(x); }

// The bare instruction, without sqrtf's test for a NaN.
// PORT: the EE's sqrt.s takes the root of the magnitude: no NaN (as SSX 3's port).
inline float fSqrt(float x) { return sqrtf(fabsf(x)); }

// Truncates towards zero without leaving the FPU.
inline float fTrunc(float x) { return truncf(x); }

// Descriptive name: truncates x towards zero in the FPU and gives the integer as well.
inline int truncate(float& x)
{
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

// Descriptive name: truncates towards zero to an int. Only for places where retail has `cvt.w.s $f4` with the mfc1 right
// after it; everywhere else a plain cast. REVISIT, an approved exception: doc/problematic_functions.md.
inline int floatToInt(float x) { return (int)x; }

// The next random number of VU0's R register after seeding it with seed; the result is in [1, 2).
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

// The angle of (x, y).
inline float fATan2(float y, float x)
{
    if (x == 0.0f) {
        if (y == 0.0f) {
            return y;
        }
        if (y >= 0.0f) {
            return kPi / 2.0f;
        }
        return -(kPi / 2.0f);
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

// Wraps an angle in radians into [-pi, pi). The factor is 1 / (2 * pi).
inline float minradian(float angle)
{
    return angle - EA::Math::fFloor(angle * 0.15915494f + 0.5f) * (2.0f * EA::Math::kPi);
}

// Clamps x to [lo, hi].
inline float bracket(float lo, float x, float hi) { return x < lo ? lo : hi < x ? hi : x; }

inline int bracket(int lo, int x, int hi) { return lo <= x ? (ps2_min(x, hi)) : lo; }

// Moves cur towards target by at most rate.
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

// Degrees to radians (SSX 3's name, from its PSP build). SSX 3's factor is 3.141593 / 180, one bit more: the
// constants for 80, 40 and 140 degrees only come out with this one, and not with degrees * kPi / 180 either.
inline float deg2rad(float degrees) { return degrees * (EA::Math::kPi / 180.0f); }

} // namespace ssx::online::tricky::game

#endif /* MATH_EAMATH_H */
