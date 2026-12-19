// Force-included into every game translation unit (see CMakeLists.txt).
//
// The decomp was written for the PS2's EE: ILP32 pointers, 64-bit `long`, 128-bit quadwords. Natively `long` and the
// quadword types keep their sizes, but pointers grow to 8 bytes and memory can be anywhere.
//
// Where the game keeps an address in 32 bits (an int, or a pointer field of a record read straight from a disc
// file), it keeps a 4-byte reference instead (port/include/ps2/ptr32.h): ps2_ptr_cast converts between the two, and
// ps2::ptr32<T> is such a field.
#ifndef PS2_COMPAT_H
#define PS2_COMPAT_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>

#define SSX3_PORT 1

#ifdef _WIN32
// POSIX names the EE's newlib had and the Windows C runtime spells differently.
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#endif

#include "ps2/ptr32.h"

#ifdef __cplusplus
#include "ps2/riders.h"
#include "ps2/tick.h"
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

// g++ 2.95's minimum and maximum operators (a <? b, a >? b), rewritten by tools/fix_minmax.py. They return a value:
// decltype of the conditional alone is a reference when both operands are lvalues of the same type, which made these
// return a reference to their own (by-value) parameters.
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

#endif // PS2_COMPAT_H
