// Copied from SSX Tricky's decomp (util/bxustr.cpp): changed only to run in SSX Online (// ONLINE:).
#include "hudworld.h"

namespace ssx::online::tricky::hud {
int textLength(const unsigned short* string)
{
    int length = 0;

    while (*string++) {
        length++;
    }
    return length;
}

unsigned short* copyText(unsigned short* dest, const unsigned short* src)
{
    unsigned short* result = dest;

    while (*src) {
        *dest++ = *src++;
    }
    *dest = 0;
    return result;
}

unsigned short* widenText(unsigned short* dest, const char* src)
{
    unsigned short* start = dest;
    while (*src != 0) {
        *dest++ = *src++;
    }
    *dest = 0;
    return start;
}

char* narrowText(char* dest, const unsigned short* src)
{
    char* start = dest;
    while (*src != 0) {
        *dest++ = *src++;
    }
    *dest = 0;
    return start;
}

unsigned short* copyTextPart(unsigned short* dest, const unsigned short* src, int size)
{
    unsigned short* start = dest;
    while (*src && size > 0) {
        *dest++ = *src++;
        size--;
    }
    *dest = 0;
    return start;
}

// Descriptive name: copies at most so many characters of an 8-bit text into 16-bit ones.
unsigned short* widenTextPart(unsigned short* dest, const char* src, int size)
{
    unsigned short* result = dest;
    while (*src && size > 0) {
        *dest++ = *src++;
        size--;
    }
    *dest = 0;
    return result;
}

char* narrowTextPart(char* dest, const unsigned short* src, int size)
{
    char* result = dest;
    while (*src && size > 0) {
        *dest++ = *src++;
        size--;
    }
    *dest = 0;
    return result;
}

void appendText(unsigned short* dest, const unsigned short* src)
{
    while (*dest) {
        dest++;
    }
    copyText(dest, src);
}

void formatText(unsigned short* dest, const unsigned short* format, ...)
{
    va_list args;
    va_start(args, format);
    USTR_vsprintf(dest, format, args);
    va_end(args);
}

// Like formatText, with an 8-bit format.
void usprintf(unsigned short* dest, const char* format, ...)
{
    unsigned short wideFormat[1024];
    unsigned short* out = wideFormat;
    const char* text = format;
    int length = strlen(text);
    for (int i = 0; i < length; i++) {
        *out++ = *text++;
    }
    *out = 0;

    va_list args;
    va_start(args, format);
    USTR_vsprintf(dest, wideFormat, args);
    va_end(args);
}


} // namespace ssx::online::tricky::hud
