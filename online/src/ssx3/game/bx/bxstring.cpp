// Copied from SSX 3 (the decomp's src/bx/bxstring.cpp).
// File name: the July 17 prototype files cBXString's copy-constructor asserts under
// d:/ssx/code/source/bx/bxstring.cpp (and the class header as ../source/bx/bxstring.h).
#include "common.h"
#include "bx/bxstring.h"
#include "outside.h"
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>

namespace ssx::online::ssx3::game {

// PORT: the empty string is compared by address. Retail's "" is the one pooled literal; natively it is
// EmptyString, which has a real header in front (see the definition at the end).
#define BXSTR_EMPTY EmptyString

cBXString::cBXString(const cBXString& other)
{
    if (other.getData()->NumRefs >= 0) {
        Str = other.Str;
        getData()->NumRefs++;
    } else {
        init();
        *this = other.Str;
    }
}

// Gives the string a new, unshared buffer that holds length characters.
void cBXString::allocBuffer(int length)
{
    if (length == 0) {
        init();
    } else {
        tStringData* data = reinterpret_cast<tStringData*>(
            new char[length + 1 + sizeof(tStringData)]);
        data->NumRefs = 1;
        data->data()[length] = '\0';
        data->DataLength = length;
        data->AllocLength = length;
        Str = data->data();
    }
}

// Drops this string's reference to its buffer and leaves it empty. Retail tests against the empty literal.
void cBXString::release()
{
    if (Str != BXSTR_EMPTY) {
        if (--getData()->NumRefs == 0) {
            delete[] (char*)getData();
        }
        init();
    }
}

// Gives the string its own copy of the characters if it shares them.
void cBXString::copyBeforeWrite()
{
    int old = ps2_ptr_cast<int>(Str);
    if (getNumRefsAt(old) > 1) {
        release();
        allocBuffer(getDataLengthAt(old));
        memcpy(Str, ps2_ptr_cast<const char*>(old), getDataLengthAt(old) + 1);
    }
}

// Gives the string a buffer of its own that holds at least length characters.
void cBXString::allocBeforeWrite(int length)
{
    if (getData()->NumRefs > 1 || getAllocLength() < length) {
        release();
        allocBuffer(length);
    }
}

// Makes dest a copy of copyLength characters from copyIndex, with room for extraLength more.
void cBXString::allocCopy(cBXString& dest, int copyLength, int copyIndex, int extraLength) const
{
    int length = copyLength + extraLength;
    if (length == 0) {
        dest.init();
    } else {
        dest.allocBuffer(length);
        memcpy(dest.Str, Str + copyIndex, copyLength);
    }
}

cBXString::~cBXString()
{
    if (Str != BXSTR_EMPTY) {
        if (--getData()->NumRefs <= 0) {
            delete[] reinterpret_cast<char*>(getData());
        }
    }
}

cBXString::cBXString(const char* str)
{
    init();
    int length = str ? strlen(str) : 0;
    if (length) {
        allocBuffer(length);
        memcpy(Str, str, length);
    }
}

// At most length characters of str.
cBXString::cBXString(const char* str, unsigned int length)
{
    init();
    if (!(length < strlen(str))) {
        length = strlen(str);
    }
    if (length) {
        allocBuffer(length);
        memcpy(Str, str, length);
    }
}

// Replaces the characters with the first length characters of str. Retail tests against the empty literal.
void cBXString::assignCopy(int length, const char* str)
{
    allocBeforeWrite(length);
    if (Str != BXSTR_EMPTY) {
        memcpy(Str, str, length);
        getData()->DataLength = length;
        Str[length] = '\0';
    }
}

// Shares the other buffer, or copies the characters when either buffer must not be shared. Retail tests
// against the empty literal.
const cBXString& cBXString::operator=(const cBXString& other)
{
    if (Str != other.Str) {
        if ((getData()->NumRefs < 0 && Str != BXSTR_EMPTY) || other.getData()->NumRefs < 0) {
            assignCopy(other.length(), other.Str);
        } else {
            release();
            Str = other.Str;
            getData()->NumRefs++;
        }
    }
    return *this;
}

const cBXString& cBXString::operator=(const char* str)
{
    assignCopy(str ? strlen(str) : 0, str);
    return *this;
}

// Builds a new buffer from length1 characters of str1 followed by length2 characters of str2.
void cBXString::concatCopy(int length1, const char* str1, int length2, const char* str2)
{
    int length = length1 + length2;
    if (length != 0) {
        allocBuffer(length);
        memcpy(Str, str1, length1);
        memcpy(Str + length1, str2, length2);
    }
}

cBXString operator+(const cBXString& string1, const cBXString& string2)
{
    cBXString result;
    result.concatCopy(string1.length(), string1, string2.length(), string2);
    return result;
}

// A null C string counts as empty.
cBXString operator+(const cBXString& string, const char* str)
{
    cBXString result;
    int length;
    const int& count = string.getData()->DataLength; // bound before strlen, as in retail
    if (str != 0) {
        length = strlen(str);
    } else {
        length = 0;
    }
    result.concatCopy(count, string, length, str);
    return result;
}

// A null C string counts as empty.
cBXString operator+(const char* str, const cBXString& string)
{
    cBXString result;
    int length;
    if (str != 0) {
        length = strlen(str);
    } else {
        length = 0;
    }
    result.concatCopy(length, str, string.length(), string);
    return result;
}

cBXString operator+(const cBXString& string, char ch)
{
    cBXString result;
    result.concatCopy(string.length(), string, 1, &ch);
    return result;
}

cBXString operator+(char ch, const cBXString& string)
{
    cBXString result;
    result.concatCopy(1, &ch, string.length(), string);
    return result;
}

// Appends count characters of str, moving to a new buffer when this one is shared or too small.
void cBXString::concatInPlace(int count, const char* str)
{
    tStringData* data = getData();
    if (data->NumRefs > 1 || data->DataLength + count > data->AllocLength) {
        cBXString old(*this);
        int oldStr = ps2_ptr_cast<int>(Str);
        release();
        concatCopy(getDataLengthAt(oldStr), ps2_ptr_cast<const char*>(oldStr), count, str);
    } else {
        memcpy(Str + reinterpret_cast<tStringData*>(Str)[-1].DataLength, str, count);
        reinterpret_cast<tStringData*>(Str)[-1].DataLength += count;
        Str[length()] = 0;
    }
}

//94.09%
//https://decomp.me/scratch/4rHwX
// Appends a C string; a null string appends nothing.
const cBXString& cBXString::operator+=(const char* str)
{
    int length;
    if (str != 0) {
        length = strlen(str);
    } else {
        length = 0;
    }
    concatInPlace(length, str);
    return *this;
}

const cBXString& cBXString::operator+=(char ch)
{
    concatInPlace(1, &ch);
    return *this;
}

const cBXString& cBXString::operator+=(const cBXString& string)
{
    concatInPlace(string.length(), string);
    return *this;
}

// A writable buffer for at least length characters that this string doesn't share.
char* cBXString::getBuffer(int length)
{
    if (getData()->NumRefs > 1 || getAllocLength() < length) {
        cBXString old(*this);
        int oldLength = old.length();
        release();
        allocBuffer(ps2_max(oldLength, length));
        memcpy(Str, old.Str, oldLength);
        getData()->DataLength = oldLength;
        Str[oldLength] = 0;
    }
    return Str;
}

// Sets the length after the characters were written directly; -1 measures them. Retail tests against the empty literal.
void cBXString::releaseBuffer(int length)
{
    copyBeforeWrite();
    if (length == -1)
    {
        length = strlen(Str);
    }
    if (Str != BXSTR_EMPTY)
    {
        getData()->DataLength = length;
        Str[length] = 0;
    }
}

char* cBXString::getBufferSetLength(int length)
{
    getBuffer(length);
    getData()->DataLength = length;
    Str[length] = 0;
    return Str;
}

// Shrinks the buffer to the string.
void cBXString::freeExtra()
{
    if (length() != getAllocLength()) {
        cBXString old(*this);
        int length = old.length();
        release();
        allocBuffer(length);
        memcpy(Str, old.Str, length);
    }
}

// A buffer that is never shared until unlockBuffer.
char* cBXString::lockBuffer()
{
    char* buffer = getBuffer(0);
    getData()->NumRefs = -1;
    return buffer;
}

void cBXString::unlockBuffer()
{
    if (Str != BXSTR_EMPTY) {
        getData()->NumRefs = 1;
    }
}

// Returns the offset of the first ch at or after start, or -1.
int cBXString::find(char ch, int start) const
{
    char* found = strchr(Str + start, ch);
    if (found == 0) {
        return -1;
    }
    return found - Str;
}
//94.17%
//https://decomp.me/scratch/p8aRA

// The index of the first character that is in chars, or -1.
int cBXString::findOneOf(const char* chars) const
{
    const char* found = strpbrk(Str, chars);
    return found ? found - Str : -1;
}

//100%
//https://decomp.me/scratch/ETxUq
int cBXString::reverseFind(char ch) const
{
    const char* found = strrchr(Str, ch);
    return found ? found - Str : -1;
}

int cBXString::find(const char* str, int start) const
{
    const char* found = strstr(Str + start, str);
    return found ? found - Str : -1;
}

void cBXString::makeUpper()
{
    copyBeforeWrite();
    char* ch = Str;
    int i = getData()->DataLength;
    while (--i >= 0) {
        *ch = toupper(*ch);
        ch++;
    }
}

void cBXString::makeLower()
{
    copyBeforeWrite();
    char* ch = Str;
    int i = getData()->DataLength;
    while (--i >= 0) {
        *ch = tolower(*ch);
        ch++;
    }
}

void cBXString::substitute(char oldCh, char newCh)
{
    copyBeforeWrite();
    char* ch = Str;
    int i = getData()->DataLength;
    while (--i >= 0) {
        if (*ch == oldCh) {
            *ch = newCh;
        }
        ch++;
    }
}

void cBXString::setAt(int index, char ch)
{
    copyBeforeWrite();
    Str[index] = ch;
}

// ch repeated repeat times.
cBXString::cBXString(char ch, int repeat)
{
    init();
    if (repeat > 0) {
        allocBuffer(repeat);
        memset(Str, ch, repeat);
    }
}

const cBXString& cBXString::operator=(char ch)
{
    assignCopy(1, &ch);
    return *this;
}

cBXString cBXString::mid(int first) const
{
    return mid(first, length() - first);
}

// count characters from first, clipped to the string.
cBXString cBXString::mid(int first, int count) const
{
    if (first < 0) {
        first = 0;
    }
    if (count < 0) {
        count = 0;
    }
    if (first + count > length()) {
        count = length() - first;
    }
    if (first > length()) {
        count = 0;
    }
    cBXString result;
    allocCopy(result, count, first, 0);
    return result;
}

// Returns the last count characters.
cBXString cBXString::right(int count) const
{
    if (count < 0) {
        count = 0;
    } else if (count > length()) {
        count = length();
    }
    cBXString result;
    allocCopy(result, count, length() - count, 0);
    return result;
}

// The first count characters (all of them if there are fewer).
cBXString cBXString::left(int count) const
{
    if (count < 0) {
        count = 0;
    } else if (count > length()) {
        count = length();
    }
    cBXString result;
    allocCopy(result, count, 0, 0);
    return result;
}

// The leading characters that are all in chars.
cBXString cBXString::spanIncluding(const char* chars) const
{
    return left(strspn(Str, chars));
}

// The leading characters that are all not in chars.
cBXString cBXString::spanExcluding(const char* chars) const
{
    return left(strcspn(Str, chars));
}

// vsprintf into the string: first estimates the formatted length from the format (the MFC CString::FormatV
// scheme), reserves that much, then formats in place.
void cBXString::vprintf(const char* format, va_list args)
{
    va_list argList;
    va_copy(argList, args); // PORT: not a plain copy everywhere
    int maxLen = 1;
    const char* fmt;
    for (fmt = format; *fmt != 0; fmt++) {
        if (*fmt != '%' || *++fmt == '%') {
            maxLen++;
            continue;
        }
        int width = 0;
        bool widthArg = false;
        for (; *fmt != 0; fmt++) {
            if (*fmt == '#') {
                maxLen += 2;
            } else if (*fmt == '*') {
                width = va_arg(argList, int);
                widthArg = true;
            } else if (*fmt == '-' || *fmt == '+' || *fmt == '0' || *fmt == ' ') {
            } else {
                break;
            }
        }
        if (!widthArg) {
            char* end;
            width = strtol(fmt, &end, 10);
            fmt = end;
        }
        int precision = 0;
        if (*fmt == '.') {
            fmt++;
            if (*fmt == '*') {
                precision = va_arg(argList, int);
                fmt++;
            } else {
                char* end;
                precision = strtol(fmt, &end, 10);
                fmt = end;
            }
        }
        switch (*fmt) {
        case 'h':
        case 'l':
        case 'F':
        case 'N':
        case 'L':
            fmt++;
            break;
        }
        int itemLen = 0;
        switch (*fmt) {
        case 'c':
        case 'C':
            itemLen = 2;
            va_arg(argList, int);
            break;
        case 's':
        case 'S':
            itemLen = strlen(va_arg(argList, const char*));
            itemLen = itemLen > 1 ? itemLen : 1;
            break;
        }
        if (itemLen != 0) {
            itemLen = itemLen > width ? itemLen : width;
            if (precision != 0) {
                itemLen = itemLen < precision ? itemLen : precision;
            }
        } else {
            switch (*fmt) {
            case 'e':
            case 'f':
            case 'g':
            case 'G':
                va_arg(argList, double);
                itemLen = 128;
                itemLen = itemLen > width + precision ? itemLen : width + precision;
                break;
            case 'd':
            case 'i':
            case 'u':
            case 'x':
            case 'X':
            case 'o':
                va_arg(argList, int);
                itemLen = 32;
                itemLen = itemLen > width + precision ? itemLen : width + precision;
                break;
            case 'p':
                va_arg(argList, void*);
                itemLen = 32;
                itemLen = itemLen > width + precision ? itemLen : width + precision;
                break;
            case 'n':
                va_arg(argList, int*);
                break;
            }
        }
        maxLen += itemLen;
    }
    getBuffer(maxLen);
    vsprintf(Str, format, args);
    releaseBuffer(-1);
}

void cBXString::printf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
}

// Removes trailing white space.
void cBXString::trimRight()
{
    copyBeforeWrite();
    char* ch = Str;
    char* last = 0;
    while (*ch != 0) {
        if (isspace(*ch)) {
            if (last == 0) {
                last = ch;
            }
        } else {
            last = 0;
        }
        ch++;
    }
    if (last != 0) {
        *last = 0;
        getData()->DataLength = last - Str;
    }
}

// Removes leading white space.
void cBXString::trimLeft()
{
    copyBeforeWrite();
    const char* ch = Str;
    while (isspace(*ch)) {
        ch++;
    }
    int length = getData()->DataLength - (ch - Str);
    memmove(Str, ch, length + 1);
    getData()->DataLength = length;
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
// PORT: retail's empty string is preceded by a string header (NumRefs -1, lengths 0) that the copy constructor
// and getBuffer read; a bare literal has whatever read-only bytes precede it. The empty buffer with its header.
static struct {
    tStringData header;
    char text[4];
} sEmptyStringData = {{-1, 0, 0}, {0, 0, 0, 0}};
const char* cBXString::EmptyString = sEmptyStringData.text;

} // namespace ssx::online::ssx3::game
