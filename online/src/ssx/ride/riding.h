// What every file here starts with. This file is ours: the riding is in a namespace of its own over the copies in ../game,
// some of which are only a part of what the game has under the same name (a course's `cBoarder` is just somebody to touch).
#ifndef RIDE1_RIDING_H
#define RIDE1_RIDING_H

#include "common.h"
#include "math/eamath.h"
#include "math/vector.h"
#include "ps2/tick.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace ssx::online::ssx1::ride {
using namespace game;

enum tBool { kFalse, kTrue };

// bxassert.h: the game's own checks tell only its makers something.
#define ASSERT(cond) ((void)0)

inline void MEM_fill(void* dest, unsigned int value, size_t count) { memset(dest, static_cast<int>(value & 0xFF), count); }
inline void MEM_copy(void* dest, const void* source, size_t count) { memcpy(dest, source, count); }

inline int libc__strcmp(const char* a, const char* b) { return strcmp(a, b); }
inline int libc__strncmp(const char* a, const char* b, size_t count) { return strncmp(a, b, count); }
inline size_t libc__strlen(const char* text) { return strlen(text); }

inline void debug_printf(const char*, ...) {}
// Never past the end of where it goes, whatever a file says.
template <size_t Room>
inline char* libc__strcpy_newlib_(char (&dest)[Room], const char* source)
{
    size_t i = 0;
    for (; i + 1 < Room && source[i]; i++) {
        dest[i] = source[i];
    }
    dest[i] = 0;
    return dest;
}

constexpr int port_tick_hz = 60; // ps2/tick.h: a step is always a 60th of a second here

// ps2/tick.h: what to divide the way to a target by, and a number of frames as updates: a step is a sixtieth of a second here.
inline float tickDivisor(float frames) { return frames; }
inline int tickFrames(int frames) { return frames; }

enum { kMaxRiders = 132 }; // descriptive name: the most riders a race has (the game's own has six)

// render/graphicstypes.h
// How what is drawn is blended with the picture (SSX Tricky's names).
enum eGMBlendMode {
    GM_BLEND_OPAQUE = 0, // S
    GM_BLEND_KEEP = 1, // D: only the depth and the alpha are drawn
    GM_BLEND_SCALE = 2, // D * A
    GM_BLEND_ALPHA = 3, // S * A + D * (1 - A)
    GM_BLEND_DARKEN = 4, // D * (1 - A)
    GM_BLEND_ADD = 5, // S * A + D
    GM_BLEND_INVERT = 6, // (D - S) * A
    GM_BLEND_SUBTRACT = 7, // D - S * A
    GM_BLEND_BRIGHTEN = 8, // D * (1 + A)
};

// A colour with float components, 0 to 1.
struct tRGB {
    tRGB() {}
    tRGB(float r, float g, float b) : R(r), G(g), B(b) {}
    float& operator[](int channel) { return (&R)[channel]; }
    /* 0x00 */ float R;
    /* 0x04 */ float G;
    /* 0x08 */ float B;
};

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_RIDING_H */
