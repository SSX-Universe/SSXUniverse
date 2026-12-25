// What every file copied from SSX Tricky counts on: the game's own types and helpers, as the port spells them
// (games/tricky/port/include/ps2/compat.h).
#ifndef COMMON_H
#define COMMON_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <new>
#include <type_traits>

#include "ps2/ptr32.h"

namespace ssx::online::tricky::game {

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

// ee-gcc's minimum and maximum operators.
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

typedef unsigned int uint;

} // namespace ssx::online::tricky::game

#endif // COMMON_H
