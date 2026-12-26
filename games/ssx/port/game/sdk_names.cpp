// The C library's functions as the decomp declares them (ps2/sdk_names.h): lengths and sizes are ints there, and compare
// functions return what the PS2's did (a difference's sign is all that is used).
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../core/arena.h"
#include "../core/log.h"
#include "ps2/ptr32.h"

extern "C" {

double port_tan(double x) { return tan(x); }
float port_tanf(float x) { return tanf(x); }
double port_sqrt(double x) { return sqrt(x); }
float port_logf(float x) { return logf(x); }

void* port_bsearch(const void* key, const void* base, int count, int size, int (*compare)(const void*, const void*))
{
    return count > 0 ? bsearch(key, base, (size_t)count, (size_t)size, compare) : nullptr;
}
void libc__qsort(void* base, unsigned int count, unsigned int size, int (*compare)(const void*, const void*));
void port_qsort(void* base, int count, int size, int (*compare)(const void*, const void*))
{
    if (count > 1) libc__qsort(base, (unsigned int)count, (unsigned int)size, compare);
}

void* port_malloc(int size) { return port::arena_alloc((size_t)size); }
void port_free(void* data) { port::arena_free(data); }
int port_memcmp(const void* a, const void* b, int size) { return memcmp(a, b, (size_t)size); }
void* port_memcpy(void* dest, const void* src, int size) { return memcpy(dest, src, (size_t)size); }

char* port_strchr(const char* text, int ch) { return (char*)strchr(text, ch); }
char* port_strstr(const char* text, const char* part) { return (char*)strstr(text, part); }
int port_strncmp(const char* a, const char* b, int length) { return strncmp(a, b, (size_t)length); }
int libc__strncasecmp(const char* a, const char* b, int length);
int port_strncasecmp(const char* a, const char* b, int length) { return libc__strncasecmp(a, b, length); }
char* port_strncpy(char* dest, const char* src, int count)
{
    int i = 0;
    for (; i < count && src[i]; i++) dest[i] = src[i];
    for (; i < count; i++) dest[i] = 0;
    return dest;
}
int port_vsprintf(char* dest, const char* format, va_list args) { return vsprintf(dest, format, args); }

// Only MEM_initall asks, which the port doesn't use (boot_native.cpp sets the memory up).
void* port_end_of_heap(void) { return nullptr; }

// out = a * b, matrices stored by columns (sceVu0MulMatrix). out may be either of them.
void port_mul_matrix(float* out, const float* a, const float* b)
{
    float m[16];
    for (int c = 0; c < 4; c++) {
        for (int r = 0; r < 4; r++) {
            m[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
        }
    }
    memcpy(out, m, sizeof m);
}

// The film player keeps its picture's address in an int.
int sceMpegGetPicture(void* mpeg, void* picture, int macroblocks);
int port_mpeg_picture(void* mpeg, int picture, int macroblocks)
{
    return sceMpegGetPicture(mpeg, ps2_decode((uint32_t)picture), macroblocks);
}

// A float as an unsigned int (g++'s helper).
unsigned int fptoui(float value) { return value > 0.0f ? (unsigned int)value : 0; }

} // extern "C"

int unpackRefPack(const unsigned char* source, char* dest, int unpack); // bx/appman.cpp
extern "C" int port_unpack_refpack(const void* data, void* dest, int flag)
{
    return unpackRefPack((const unsigned char*)data, (char*)dest, flag);
}

// The game's own printf, to the log.
void debug_printf(const char* format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    size_t end = strlen(text);
    while (end && text[end - 1] == '\n') text[--end] = 0;
    if (end) PORT_LOGI("%s", text);
}
