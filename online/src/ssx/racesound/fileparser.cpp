// Copied from SSX (2000)'s decomp (sound/fileparser.cpp): changed only to run in SSX Online (// ONLINE:).
#include "fileparser.h"

namespace ssx::online::ssx1::sound {
// ONLINE: as much of it as fits.
template <int Room> static void addToKey(char (&key)[Room], int& at, char c)
{
    if (at < Room - 1) {
        key[at++] = c;
    }
}

// Loads the file; a missing one reads as empty.
FileParser::FileParser(const char* Filename, int MemType)
{
    mStart = 0;
    mCursor = 0;
    mSize = FILE_size(Filename);
    if (mSize < 0) {
        mSize = 0;
    }
    mStart = new char[mSize + 1];
    if (mSize && FILE_loadat(Filename, mStart, mSize) != mSize) { // ONLINE: only a whole one
        mSize = 0;
    }
    mCursor = mStart;
    mStart[mSize] = 0;
}

FileParser::~FileParser()
{
    delete[] mStart;
}

// The next character.
char FileParser::GetChar()
{
    return *mCursor ? *mCursor++ : 0; // ONLINE: never past the end
}

// Skips spaces, line ends and comments ("#" or ";" to the end of the line); true at the end of the file or at a
// "[" (a section). Tricky's has the comment test in a function of its own (SkipComment).
bool FileParser::SkipSpace()
{
    while (*mCursor) {
        if (*mCursor == '#' || *mCursor == ';') {
            if (FindEOL()) {
                return true;
            }
        }
        char c = *mCursor;
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
            bool section = false;
            if (c == '[') {
                section = true;
            }
            return section;
        }
        GetChar();
    }
    return true;
}

// Skips the names that follow the first: one block of settings can belong to several sections. True if nothing comes
// after them.
bool FileParser::SkipSectionNames()
{
    SkipSpace();
    while (*mCursor == '[') {
        FindNextSection();
        SkipSpace();
    }
    return IsEOF();
}

// Moves to the end of the line; true if the file ended first.
int FileParser::FindEOL()
{
    while (*mCursor) {
        char c = *mCursor;
        if (c == '\r' || c == '\n') {
            return 0;
        }
        GetChar();
    }
    return 1;
}

// Moves past the next "[name]" and returns the name (in mKey), or 0.
char* FileParser::FindNextSection()
{
    while (*mCursor) {
        if (GetChar() == '[') {
            int i = 0;
            while (*mCursor && *mCursor != ']') {
                addToKey(mKey, i, GetChar());
            }
            if (!ExpectToken("]")) {
                mKey[i] = 0;
                return mKey;
            }
            break;
        }
    }
    return 0;
}

// Moves past the "[name]" of the section, from here on.
bool FileParser::FindSection(const char* Section)
{
    char* section;
    while (*mCursor && (section = FindNextSection()) != 0) {
        if (stricmp_(section, Section) == 0) {
            return true;
        }
    }
    return false;
}

// The same for a section whose name holds the given one, or is held by it.
bool FileParser::FindPartialSection(const char* name)
{
    char* section;
    while (*mCursor && (section = FindNextSection()) != 0) {
        if (strstr(name, section) || strstr(section, name)) {
            return true;
        }
    }
    return false;
}

// Reads a text in quotes into mKey.
char* FileParser::GetString()
{
    int i = 0;
    SkipSpace();
    ExpectToken("\"");
    while (*mCursor && *mCursor != '"') {
        addToKey(mKey, i, GetChar());
    }
    ExpectToken("\"");
    mKey[i] = 0;
    return mKey;
}

// Reads the next word (up to a space, tab or line end) into mKey.
char* FileParser::GetName()
{
    int i = 0;
    SkipSpace();
    while (*mCursor != 0 && *mCursor != ' ' && *mCursor != '\t' && *mCursor != '\n' && *mCursor != '\r') {
        addToKey(mKey, i, GetChar());
    }
    mKey[i] = 0;
    return mKey;
}

// Reads a number.
float FileParser::GetFloat()
{
    float value = 0.0f;
    SkipSpace();
    GetName();
    sscanf(mKey, "%f", &value);
    return value;
}

// Reads a whole number.
int FileParser::GetInt()
{
    int value = 0;
    SkipSpace();
    GetName();
    sscanf(mKey, "%d", &value);
    return value;
}

// Skips the given text; not 0 if something else is there.
int FileParser::ExpectToken(const char* Token)
{
    int i;
    SkipSpace();
    for (i = 0; *mCursor && Token[i]; i++) {
        if (GetChar() != Token[i]) {
            return 1;
        }
    }
    return Token[i];
}

// At the end of the file, or (after any space) of the section.
bool FileParser::IsEOF()
{
    if (mCursor - mStart >= mSize) {
        return true;
    }
    SkipSpace();
    char c = *mCursor;
    return c == 0 || c == '[';
}

// If the word just read is ID, reads = and a text into Dest. True if it did.
bool FileParser::AssignString(const char* ID, char* Dest, int Size)
{
    if (stricmp_(mKey, ID) != 0) {
        return false;
    }
    if (ExpectToken("=")) {
        return false;
    }
    char* value = GetString();
    if (value) {
        snprintf(Dest, Size, "%s", value);
        return true;
    }
    return false;
}

// The same as AssignString for a number.
bool FileParser::AssignFloat(const char* key, float* out)
{
    if (stricmp_(mKey, key) != 0) {
        return false;
    }
    if (ExpectToken("=")) {
        return false;
    }
    *out = GetFloat();
    return true;
}

// The same as AssignString for a whole number.
bool FileParser::AssignInt(const char* ID, int* Dest)
{
    if (stricmp_(mKey, ID) != 0) {
        return false;
    }
    if (ExpectToken("=") == 0) {
        *Dest = GetInt();
        return true;
    }
    return false;
}

} // namespace ssx::online::ssx1::sound
