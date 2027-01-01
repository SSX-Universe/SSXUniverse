// What every file copied from SSX 3 counts on: the game's own types and helpers, as the port spells them
// (games/ssx3/port/include/ps2/compat.h and tick.h). SSX Online always moves its riders 60 times a second, like the
// PS2 does, so the helpers for other rates are plain numbers here.
#ifndef COMMON_H
#define COMMON_H

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <new>
#include <type_traits>

#include "ps2/ptr32.h"

#define SSX3_PORT 1
#define TICK_DT (1.0f / 60.0f)

#define PORT_MAX_RIDERS 132 // four players and 128 computer riders

namespace ssx::online::ssx3::game {

// The port's compat.h: a pointer to an integer is its 32-bit reference and an integer to a pointer is what it
// references (ps2/ptr32.h), whatever the integer's width. Pointer to pointer and integer to integer are plain casts.
template <class T, class P>
static inline T ps2_ptr_cast(P p)
{
    if constexpr (std::is_pointer<T>::value && (std::is_pointer<P>::value || std::is_null_pointer<P>::value)) {
        return (T)p;
    } else if constexpr (std::is_pointer<P>::value) {
        return (T)ps2::encode((const void*)p);
    } else if constexpr (std::is_pointer<T>::value) {
        return (T)ps2::decode((uint32_t)p);
    } else {
        return (T)p;
    }
}
template <class T, class U>
static inline T ps2_ptr_cast(ps2::ptr32<U> p)
{
    if constexpr (std::is_pointer<T>::value) {
        return (T)p.get();
    } else {
        return (T)p.addr;
    }
}

typedef unsigned int uint;
typedef uint64_t ulong;

static inline bool tickFrame60() { return true; }
static inline float tickStep(float amount) { return amount; }
static inline float tickKeep(float keep) { return keep; }
static inline float tickPart(float part) { return part; }
static inline int tickFrames(int frames) { return frames; }
static constexpr int port_tick_hz = 60;
static constexpr float port_tick_scale = 1.0f;
static inline bool port_mirror_mode() { return false; }

static inline int strncasecmp(const char* a, const char* b, size_t length)
{
    for (; length > 0; a++, b++, length--) {
        int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a;
        int y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y || x == 0) {
            return x - y;
        }
    }
    return 0;
}
static inline int strcasecmp(const char* a, const char* b) { return strncasecmp(a, b, ~static_cast<size_t>(0)); }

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
    static void* operator new[](size_t size) { return operator new(size); }
    static void operator delete[](void* p) { operator delete(p); }
    static void operator delete(void* p) { ::operator delete(p, std::align_val_t(16)); }
};

// A world resource: section in the low byte, index above it; -1 when invalid (wscript/wscriptman.h).
struct _tResourceID {
    union {
        unsigned int m_ID;
        struct {
            unsigned int m_Section : 8;
            unsigned int m_Index : 24;
        };
    };
};

struct tResourceID : _tResourceID {
    tResourceID() {}
    tResourceID(unsigned int id) { m_ID = id; }
    tResourceID(const _tResourceID& id) { m_ID = id.m_ID; }
    tResourceID(unsigned int section, unsigned int index) { m_Section = section; m_Index = index; }
    static tResourceID Invalid() { return tResourceID(0xFFFFFFFF); }
    bool operator==(const tResourceID& other) const { return m_ID == other.m_ID; }
    bool operator!=(const tResourceID& other) const { return m_ID != other.m_ID; }
};

struct tInvalidResourceID : tResourceID {
    tInvalidResourceID() { m_ID = 0xFFFFFFFF; }
    tInvalidResourceID& operator=(const tResourceID& id)
    {
        m_ID = id.m_ID;
        return *this;
    }
};

// Which player view or camera a render setting applies to (render/graphicsman.h).
enum eRenderStateQueryId {
    eRSPlayer0 = 0,
    eRSPlayer1 = 1,
    eRSPlayer2 = 2,
    eRSPlayer3 = 3,
    eRSPlayer4 = 4,
    eRSPlayer5 = 5,
    eRSCamera0 = PORT_MAX_RIDERS,
    eRSCamera1 = PORT_MAX_RIDERS + 1,
    kNumRenderStateQueryIds = PORT_MAX_RIDERS + 4, // ONLINE: four views
};

} // namespace ssx::online::ssx3::game

namespace ssx::online::ssx3::game {
// A rectangle on the screen (render/graphicsman.h, and the HUD's fe/hudgraphics.h).
struct tRect {
    tRect() {}
    tRect(float x, float y, float w, float h) : X(x), Y(y), W(w), H(h) {}
    float X, Y, W, H;
};
} // namespace ssx::online::ssx3::game

namespace ssx::online::ssx3::game {
// What the game asks its heap to clear before it is built (the top bit of its allocation flags, bx/memman.cpp): new
// (kOnlineClear) T. It is given back by the usual delete.
struct tOnlineClear {};
inline constexpr tOnlineClear kOnlineClear{};
} // namespace ssx::online::ssx3::game
inline void* operator new(size_t size, ssx::online::ssx3::game::tOnlineClear)
{
    return memset(::operator new(size), 0, size);
}
inline void* operator new[](size_t size, ssx::online::ssx3::game::tOnlineClear)
{
    return memset(::operator new[](size), 0, size);
}
inline void operator delete(void* p, ssx::online::ssx3::game::tOnlineClear) noexcept { ::operator delete(p); }
inline void operator delete[](void* p, ssx::online::ssx3::game::tOnlineClear) noexcept { ::operator delete[](p); }

#include "argb.h"

namespace ssx::online::ssx3::game {
// The port's Terrain detail setting (games/ssx3/port/include/ps2/tick.h): SSX Online has the port's usual, High.
inline float port_terrain_detail() { return 2.0f; }
// How far a picture wider than 4:3 reaches out beside the screen (port/graphics_record.cpp; ps2/ui.h in the port).
float port_ui_margin();
} // namespace ssx::online::ssx3::game

#endif // COMMON_H
