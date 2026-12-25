// Copied from games/ssx3/port/include/ps2/simd.h.
// The few SSE operations the port's drawing code uses. On x86 they are the compiler's own; on ARM (phones) the same
// names are given here over NEON, so that the code is written once. Only what is used is here: add what new code needs.
#pragma once

#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64)
#include <xmmintrin.h>
#else
#include <arm_neon.h>

typedef float32x4_t __m128;

#define _MM_SHUFFLE(z, y, x, w) (((z) << 6) | ((y) << 4) | ((x) << 2) | (w))
// Lanes 0 and 1 from a, 2 and 3 from b, two bits of the mask each, the lowest first.
#define _mm_shuffle_ps(a, b, mask) \
    __builtin_shufflevector((a), (b), (mask) & 3, ((mask) >> 2) & 3, (((mask) >> 4) & 3) + 4, (((mask) >> 6) & 3) + 4)

static inline __m128 _mm_loadu_ps(const float* p) { return vld1q_f32(p); }
static inline void _mm_storeu_ps(float* p, __m128 a) { vst1q_f32(p, a); }
static inline __m128 _mm_set1_ps(float a) { return vdupq_n_f32(a); }
static inline __m128 _mm_setzero_ps(void) { return vdupq_n_f32(0.0f); }
static inline __m128 _mm_setr_ps(float a, float b, float c, float d)
{
    const float v[4] = {a, b, c, d};
    return vld1q_f32(v);
}
static inline float _mm_cvtss_f32(__m128 a) { return vgetq_lane_f32(a, 0); }
static inline __m128 _mm_add_ps(__m128 a, __m128 b) { return vaddq_f32(a, b); }
static inline __m128 _mm_mul_ps(__m128 a, __m128 b) { return vmulq_f32(a, b); }
static inline __m128 _mm_div_ps(__m128 a, __m128 b) { return vdivq_f32(a, b); }
static inline __m128 _mm_sqrt_ps(__m128 a) { return vsqrtq_f32(a); }
// As SSE's: b when either is not a number.
static inline __m128 _mm_min_ps(__m128 a, __m128 b) { return vbslq_f32(vcltq_f32(a, b), a, b); }
static inline __m128 _mm_max_ps(__m128 a, __m128 b) { return vbslq_f32(vcgtq_f32(a, b), a, b); }
#endif
