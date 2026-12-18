// The EE C library functions the game calls by their unnamed addresses (game/include/ps2libc.h), as native
// C library calls.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/arena.h"
#include "ps2libc.h"

extern "C" {

// malloc / free.
void* func_004188C0(int size) { return port::arena_alloc((size_t)size); }
void func_00418910(void* block) { port::arena_free(block); }

// SDK start-up calls made by the PS2 boot code (bx/ps2main.cpp), which the port's boot sequence replaces.
void func_00409940(void) {}
void func_003FF4A8(int arg) { (void)arg; }

// bsearch.
void* bsearch(const void* key, const void* base, size_t count, size_t size,
                    int (*compare)(const void* a, const void* b))
{
    return bsearch(key, base, count, size, compare);
}

// ecvt: `digits` significant digits of value, the decimal point's position and the sign. Like newlib's, zero
// gives "000..." with the point after the first digit. The buffer is static, as ecvt's is.
char* func_00418D48(double value, int digits, int* point, int* sign)
{
    static char out[64];
    if (digits < 1) digits = 1;
    if (digits > 40) digits = 40;
    *sign = signbit(value) ? 1 : 0;
    double v = fabs(value);
    if (v == 0.0 || !isfinite(v)) {
        memset(out, isfinite(v) ? '0' : '9', (size_t)digits);
        out[digits] = 0;
        *point = 1;
        return out;
    }
    // "d.ddddde+XX" holds the rounded digits and the exponent.
    char buf[96];
    snprintf(buf, sizeof(buf), "%.*e", digits - 1, v);
    int n = 0;
    const char* p = buf;
    for (; *p && *p != 'e'; p++) {
        if (*p >= '0' && *p <= '9') out[n++] = *p;
    }
    out[n] = 0;
    *point = (*p == 'e' ? atoi(p + 1) : 0) + 1;
    return out;
}

} // extern "C"
