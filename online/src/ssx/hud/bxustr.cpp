// Copied from SSX (2000)'s decomp (util/bxustr.cpp): changed only to run in SSX Online (// ONLINE:).
#include "hudworld.h"

namespace ssx::online::ssx1::hud {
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


} // namespace ssx::online::ssx1::hud
