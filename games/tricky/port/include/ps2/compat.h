// Force-included into every game translation unit of the SSX Tricky module (games/tricky/module/CMakeLists.txt).
//
// The decomp was written for the PS2's EE: ILP32 pointers, 64-bit `long`, 128-bit quadwords. Started as a cut-down
// copy of SSX 3's (games/ssx3/port/include/ps2/compat.h); SSX 3's 32-bit references come across only where Tricky's
// code turns out to need them.
#ifndef TRICKY_PS2_COMPAT_H
#define TRICKY_PS2_COMPAT_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

#define TRICKY_PORT 1

#ifdef _WIN32
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
// Sony's kernel call has the name of one of Windows' own (kernel32), which the linker would otherwise give the game.
#define CreateThread ps2_CreateThread
#endif

#ifdef __cplusplus
#include <type_traits>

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

#endif // TRICKY_PS2_COMPAT_H
