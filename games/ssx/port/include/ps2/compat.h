// Force-included into every game translation unit of the SSX module (games/ssx/module/CMakeLists.txt).
//
// The decomp was written for the PS2's EE: ILP32 pointers, 64-bit `long`, 128-bit quadwords. Natively pointers are 8
// bytes and memory can be anywhere. Where the game keeps an address in 32 bits it keeps a 4-byte reference instead
// (ps2/ptr32.h): ps2_ptr_cast converts. A copy of SSX 3's (games/ssx3/port/include/ps2/compat.h), less what SSX
// doesn't use.
#ifndef SSX1_PS2_COMPAT_H
#define SSX1_PS2_COMPAT_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

#define SSX1_PORT 1

#include "ps2/ptr32.h"
#include "ps2/riders.h"
#include "ps2/tick.h"
#include "ps2/sdk_names.h"

#ifdef _WIN32
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
// Sony's kernel call has the name of one of Windows' own (kernel32), which the linker would otherwise give the game.
#define CreateThread ps2_CreateThread
#endif

#ifdef __cplusplus
#include <new> // placement new
#include <type_traits>

// Replacement for reinterpret_cast<int>(pointer) and the reverse: a pointer to an integer is its reference and an
// integer to a pointer is what it references (ps2/ptr32.h), whatever the integer's width (the game's arithmetic on
// references often widens them, i * sizeof(T) + ref). Pointer to pointer and integer to integer are plain casts.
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


// g++ 2.95's minimum and maximum operators (a <? b, a >? b), rewritten in the prepared tree (SSX 3's compat.h).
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
#endif

// C-style spelling for .c units and macros: a pointer's reference, and the pointer an int references.
#define PS2_PTR2INT(p) ((int)ps2_encode((const void*)(p)))
#define PS2_PTR2UINT(p) ((unsigned int)ps2_encode((const void*)(p)))
// Only for 4-byte values: given a pointer by mistake, the address would be cut in two, so that does not compile.
#define PS2_INT2PTR(type, v) ((type)ps2_decode((uint32_t)(v) + 0 * (uint32_t)sizeof(char[sizeof(v) <= 4 ? 1 : -1])))

#endif // SSX1_PS2_COMPAT_H
