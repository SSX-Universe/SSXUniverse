// Force-included into every game translation unit (see CMakeLists.txt).
//
// The decomp was written for the PS2's EE: ILP32 pointers, 64-bit `long`, 128-bit quadwords. On the
// Quest (AArch64, LP64) `long` and the quadword types keep their sizes, but pointers grow to 8 bytes.
//
// The port keeps the game's 32-bit pointer assumptions working by putting everything the game owns
// in the low 2 GB of the address space: the launcher reserves that range and loads the game library
// into it (android_dlopen_ext with ANDROID_DLEXT_RESERVED_ADDRESS), and the game heap, thread stacks
// and file buffers are carved from the rest of it (port/core/arena.cpp). So a game pointer always
// fits in an int, and the casts below are lossless. Structures read straight from disc files that
// hold pointers use ps2::ptr32<T> (port/include/ps2/ptr32.h) to keep their 4-byte layout.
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

#ifdef __cplusplus
#include "ps2/ptr32.h"
#include <type_traits>

// Replacement for reinterpret_cast<int>(pointer) and friends: an integer from a pointer (or a
// no-op on an integer). Lossless because every game address is below 2 GB.
template <class T, class P>
static inline T ps2_ptr_cast(P p)
{
    return (T)(uintptr_t)p;
}
template <class T, class U>
static inline T ps2_ptr_cast(ps2::ptr32<U> p)
{
    return (T)p.addr;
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

// C-style spelling for .c units and macros.
#define PS2_PTR2INT(p) ((int)(intptr_t)(p))
#define PS2_PTR2UINT(p) ((unsigned int)(uintptr_t)(p))

#endif // PS2_COMPAT_H
