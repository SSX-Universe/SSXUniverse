// Copied from SSX Tricky's decomp (sound/fileparser.cpp): changed only to run in SSX Online (// ONLINE:).
#include "fileparser.h"

namespace ssx::online::tricky::sound {
FileParser::FileParser(const char* Filename, int MemType)
{
    mSize = FILE_size(Filename);
    mStart = new char[mSize + 1]; // ONLINE: one that isn't there is empty
    mStart[0] = 0;
    if (mSize) {
        FILE_loadat(Filename, mStart, mSize);
    }
    mStart[mSize] = 0;
    mCursor = mStart;
}

FileParser::~FileParser()
{
    delete[] mStart;
}

char FileParser::GetChar()
{
    return *mCursor ? *mCursor++ : 0; // ONLINE: never past the end
}

// Skips spaces, line ends and comments; true at the end of the file or at a "[" (a section).
bool FileParser::SkipSpace()
{
    while (*mCursor) {
        if (SkipComment() == true) {
            return true;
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

// Skips a "#" or ";" comment to the end of its line; true at the end of the file.
bool FileParser::SkipComment()
{
    char c = *mCursor;
    if (c != 0) {
        if (c == '#' || c == ';') {
            if (FindEOL()) {
                return true;
            }
        }
        return false;
    }
    return true;
}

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
        SkipComment();
        if (GetChar() == '[') {
            int i = 0;
            while (*mCursor && *mCursor != ']') {
                char c = GetChar(); // ONLINE: no more than there is room for, here and below
                if (i < static_cast<int>(sizeof(mKey)) - 1) {
                    mKey[i++] = c;
                }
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

bool FileParser::FindPartialSection(const char* name)
{
    char* section;
    while (*mCursor && (section = FindNextSection()) != 0) {
        if (strstr(name, section) == name || strstr(section, name) == section) {
            return true;
        }
    }
    return false;
}

char* FileParser::GetString()
{
    int i = 0;
    SkipSpace();
    ExpectToken("\"");
    while (*mCursor && *mCursor != '"') {
        char c = GetChar();
        if (i < static_cast<int>(sizeof(mKey)) - 1) {
            mKey[i++] = c;
        }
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
        char c = GetChar();
        if (i < static_cast<int>(sizeof(mKey)) - 1) {
            mKey[i++] = c;
        }
    }
    mKey[i] = 0;
    return mKey;
}

float FileParser::GetFloat()
{
    float value = 0.0f;
    SkipSpace();
    GetName();
    sscanf(mKey, "%f", &value);
    return value;
}

int FileParser::GetInt()
{
    int value = 0;
    SkipSpace();
    GetName();
    sscanf(mKey, "%d", &value);
    return value;
}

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
        snprintf(Dest, static_cast<size_t>(Size), "%s", value);
        return true;
    }
    return false;
}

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

} // namespace ssx::online::tricky::sound
