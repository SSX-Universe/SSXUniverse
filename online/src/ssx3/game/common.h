// What every file copied from SSX 3 counts on: the game's own types and helpers, as the port spells them
// (games/ssx3/port/include/ps2/compat.h and tick.h). SSX Online always moves its riders 60 times a second, like the
// PS2 does, so the helpers for other rates are plain numbers here.
#ifndef COMMON_H
#define COMMON_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <new>
#include <type_traits>

#define SSX3_PORT 1
#define TICK_DT (1.0f / 60.0f)

namespace ssx::online::ssx3::game {

typedef unsigned int uint;
typedef uint64_t ulong;

static inline bool tickFrame60() { return true; }
static inline float tickStep(float amount) { return amount; }
static inline float tickKeep(float keep) { return keep; }
static inline float tickPart(float part) { return part; }
static inline int tickFrames(int frames) { return frames; }

// g++ 2.95's minimum and maximum operators.
template <class A, class B>
static inline auto ps2_min(A a, B b) -> typename std::decay<decltype(a < b ? a : b)>::type
{
    return a < b ? a : b;
}
template <class A, class B>
static inline auto ps2_max(A a, B b) -> typename std::decay<decltype(a > b ? a : b)>::type
{
    return a > b ? a : b;
}

// The game's classes don't set all of their members. What derives from this starts with the rest at 0, so that the
// same ride always looks the same.
struct cZeroed {
    static void* operator new(size_t size)
    {
        void* p = ::operator new(size, std::align_val_t(16));
        memset(p, 0, size);
        return p;
    }
    static void operator delete(void* p) { ::operator delete(p, std::align_val_t(16)); }
};

} // namespace ssx::online::ssx3::game

#endif // COMMON_H
