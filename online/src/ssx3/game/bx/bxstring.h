// Copied from SSX 3 (the decomp's src/bx/bxstring.h).
#ifndef BX_BXSTRING_H
#define BX_BXSTRING_H

#include "common.h"
#include <stdarg.h>

namespace ssx::online::ssx3::game {

// The header kept in front of a string's characters. NumRefs below 0 marks a string that must not be shared.
// Names from the PSP build.
struct tStringData {
    /* 0x0 */ int NumRefs;
    /* 0x4 */ int DataLength;
    /* 0x8 */ int AllocLength;

    char* data() { return reinterpret_cast<char*>(this + 1); }
};

// Heap-allocated string class. Size 0x4. Only the parts used by decompiled code are declared so far.
// Strings are reference counted: the count lives in a header in front of Str (Str[-12]), and an empty
// string points at EmptyString.
class cBXString {
public:
    cBXString() { Str = const_cast<char*>(EmptyString); }
    cBXString(const cBXString& other);
    cBXString(const char* str);
    cBXString(const char* str, unsigned int length);
    cBXString(char ch, int repeat);
    ~cBXString();

    const cBXString& operator=(const cBXString& other);
    const cBXString& operator=(const char* str);
    const cBXString& operator=(char ch);
    void assignCopy(int length, const char* str);
    const cBXString& operator+=(const char* str);
    const cBXString& operator+=(char ch);
    const cBXString& operator+=(const cBXString& string);
    void concatInPlace(int length, const char* str);
    void concatCopy(int length1, const char* str1, int length2, const char* str2);
    int find(char ch, int start) const;
    int find(const char* str, int start) const;
    int reverseFind(char ch) const;
    int findOneOf(const char* chars) const;
    cBXString left(int count) const;
    cBXString mid(int first) const;
    cBXString mid(int first, int count) const;
    cBXString spanIncluding(const char* chars) const;
    cBXString spanExcluding(const char* chars) const;
    cBXString right(int count) const;
    void printf(const char* format, ...);
    void vprintf(const char* format, va_list args);

    operator const char*() const { return Str; }
    void init() { Str = const_cast<char*>(EmptyString); }
    tStringData* getData() const { return (tStringData*)Str - 1; }
    int length() const { return getData()->DataLength; }
    // Indexes instead of using getData(): only this form folds into one load.
    int getAllocLength() const { return reinterpret_cast<tStringData*>(Str)[-1].AllocLength; }
    // Header fields of the characters at address str. Only int arithmetic makes copyBeforeWrite match.
    static int getNumRefsAt(int str) { return *ps2_ptr_cast<int*>(str - 0xC); }
    static int getDataLengthAt(int str) { return *ps2_ptr_cast<int*>(str - 0x8); }
    void copyBeforeWrite();
    void makeUpper();
    void makeLower();
    void substitute(char oldCh, char newCh);
    void setAt(int index, char ch);
    void trimRight();
    void trimLeft();
    void allocBeforeWrite(int length);
    void release();
    void allocBuffer(int length);
    void allocCopy(cBXString& dest, int copyLength, int copyIndex, int extraLength) const;
    char* getBuffer(int length);
    void releaseBuffer(int length);
    // These four have no PSP symbols (unused there); the names are MFC CString's, which this class follows.
    char* getBufferSetLength(int length);
    void freeExtra();
    char* lockBuffer();
    void unlockBuffer();

    /* 0x0 */ char* Str;

    static const char* EmptyString;
};

cBXString operator+(const char* str, const cBXString& string);
cBXString operator+(const cBXString& string, const char* str);
cBXString operator+(const cBXString& string1, const cBXString& string2);
cBXString operator+(const cBXString& string, char ch);
cBXString operator+(char ch, const cBXString& string);

} // namespace ssx::online::ssx3::game

#endif /* BX_BXSTRING_H */
