// Copied from SSX 3 (the decomp's src/sound/fileparser.cpp).
#include "sound/ssxaudio.h"
#include "sound/fileparser.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

FileParser::FileParser(const char* name, int)
{
    mStart = 0;
    mCursor = 0;
    size_t size = 0;
    const char* file = SoundWorld->Library->FILE_load(name, &size); // ONLINE: from the install, through the library
    mSize = file && size < 0x100000 ? static_cast<int>(size) : 0;
    mStart = new char[mSize + 1]; // ONLINE: an empty one without a file, so that reading it finds nothing
    if (mSize) {
        memcpy(mStart, file, mSize);
    }
    mCursor = mStart;
    mStart[mSize] = 0;
}

FileParser::~FileParser()
{
    delete[] mStart;
}

char FileParser::GetChar()
{
    return *mCursor++;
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
            while (*mCursor && *mCursor != ']' && i < static_cast<int>(sizeof(mKey)) - 1) { // ONLINE: within the file and the key
                mKey[i++] = GetChar();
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

bool FileParser::FindSection(const char* name)
{
    char* section;
    while (*mCursor && (section = FindNextSection()) != 0) {
        if (strcasecmp(section, name) == 0) {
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
    while (*mCursor && *mCursor != '"' && i < static_cast<int>(sizeof(mKey)) - 1) { // ONLINE: as above
        mKey[i++] = GetChar();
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
    while (*mCursor && *mCursor != ' ' && *mCursor != '\t' && *mCursor != '\n' && *mCursor != '\r' && i < static_cast<int>(sizeof(mKey)) - 1) { // ONLINE: as above
        mKey[i++] = GetChar();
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

int FileParser::ExpectToken(const char* token)
{
    int i = 0;
    SkipSpace();
    while (*mCursor && token[i]) {
        if (GetChar() != token[i]) {
            return 1;
        }
        i++;
    }
    return token[i];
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

bool FileParser::AssignString(const char* key, char* out)
{
    if (strcasecmp(mKey, key) != 0) {
        return false;
    }
    if (ExpectToken("=")) {
        return false;
    }
    char* value = GetString();
    if (value == 0) {
        return false;
    }
    snprintf(out, 0x200, "%s", value); // ONLINE: as long as the callers' 0x200 bytes
    return true;
}

bool FileParser::AssignFloat(const char* key, float* out)
{
    if (strcasecmp(mKey, key) != 0) {
        return false;
    }
    if (ExpectToken("=")) {
        return false;
    }
    *out = GetFloat();
    return true;
}

bool FileParser::AssignInt(const char* key, int* out)
{
    if (strcasecmp(mKey, key) != 0) {
        return false;
    }
    if (ExpectToken("=")) {
        return false;
    }
    *out = GetInt();
    return true;
}

} // namespace ssx::online::ssx3::game
