// The EE C library functions Tricky's code calls by their library or address names (the game's string.h, stdio.h,
// gamesock_libc.h, cdvd_internal.h), as native C library calls. After SSX 3's port (games/ssx3/port/sce/libc.cpp).
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/arena.h"
#include "../core/log.h"

extern "C" {

// The C library's heap, on the arena.
void* libc__malloc(unsigned int size) { return port::arena_alloc(size); }
void libc__free(void* data) { port::arena_free(data); }
void* libc__realloc(void* data, unsigned int size) { return port::arena_realloc(data, size); }

char* libc__strcat(char* dest, const char* src) { return strcat(dest, src); }
int libc__strcmp(const char* a, const char* b) { return strcmp(a, b); }
char* libc__strcpy_newlib_(char* dest, const char* src) { return strcpy(dest, src); }
int stricmp_(const char* a, const char* b) { return _stricmp(a, b); }
int func_002FD260(const char* text) { return (int)strlen(text); }                                     // strlen
char* func_002FD7F0(const char* haystack, const char* needle) { return (char*)strstr(haystack, needle); } // strstr
char* func_002FCE78(const char* text, int ch) { return (char*)strchr(text, ch); }                       // strchr
double func_002FA210(const char* text) { return atof(text); }                                           // atof

void* func_002FA258(const void* key, const void* base, unsigned int count, unsigned int size,
                    int (*compare)(const void* a, const void* b))
{
    return bsearch(key, base, count, size, compare); // bsearch
}

void func_002FB5C8(void* base, unsigned int count, unsigned int size, int (*compare)(const void* a, const void* b))
{
    qsort(base, count, size, compare); // qsort
}

// fcvt: the digits of value rounded to `decimals` places after the point, without the point; *point is where it goes
// and *sign whether value is negative. The buffer is static, as fcvt's is.
char* func_002FA330(double value, int decimals, int* point, int* sign)
{
    static char out[400];
    if (decimals < 0) decimals = 0;
    if (decimals > 60) decimals = 60;
    *sign = signbit(value) ? 1 : 0;
    double v = fabs(value);
    char buf[400];
    if (!isfinite(v)) v = 0.0;
    snprintf(buf, sizeof(buf), "%.*f", decimals, v);
    int n = 0;
    int before = 0;
    bool seen_point = false;
    bool leading = true;
    for (const char* p = buf; *p; p++) {
        if (*p == '.') {
            seen_point = true;
            continue;
        }
        if (leading && *p == '0' && !seen_point) continue; // fcvt leaves out leading zeros before the point
        leading = false;
        out[n++] = *p;
        if (!seen_point) before++;
    }
    out[n] = 0;
    *point = before;
    return out;
}

void libc____assert_fail(const char* file, int line, const char* expression)
{
    PORT_LOGE("assertion failed: %s (%s:%d)", expression ? expression : "", file ? file : "", line);
    abort();
}

// The C library's exit: the game only ends this way when it gives up.
[[noreturn]] void func_002F5450(int status)
{
    PORT_LOGE("the game exited (%d)", status);
    abort();
}

} // extern "C"

// strncmp, under the names of two copies in the executable.
int func_002FD478(const char* a, const char* b, int length) { return strncmp(a, b, (size_t)length); }
int func_002FD398(const char* a, const char* b, int length) { return strncmp(a, b, (size_t)length); }
