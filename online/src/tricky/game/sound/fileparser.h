// Copied from SSX Tricky's decomp (sound/fileparser.h): changed only to run in SSX Online (// ONLINE:).
#ifndef SOUND_FILEPARSER_H
#define SOUND_FILEPARSER_H

#include "common.h"

namespace ssx::online::tricky::game {

// A reader for the sound .INF files (SSX 3's PSP name; cMusicSys reads data/config/music.inf with it). Tricky's has a
// 0x800-byte key buffer where the PSP's has 0x804. Its methods are in sound/fileparser.cpp
// (SSX 3's file).
class FileParser {
public:
    FileParser(const char* text, int size); // ONLINE: text has to outlive it and end in a 0
    bool FindSection(const char* Section);
    char* GetName();
    char* FindNextSection();
    bool FindPartialSection(const char* name);
    bool SkipSectionNames();
    bool IsEOF();
    bool AssignString(const char* ID, char* Dest, size_t size); // ONLINE: with the room there is
    bool AssignFloat(const char* key, float* out);
    bool AssignInt(const char* ID, int* Dest);
    int ExpectToken(const char* Token);
    char* GetString();
    int GetInt();
    float GetFloat();
    char GetChar();
    bool SkipSpace();
    bool SkipComment();
    int FindEOL();
    void keep(int& i, char c) // ONLINE: what is longer than mKey is cut off
    {
        if (i < static_cast<int>(sizeof(mKey)) - 1) {
            mKey[i++] = c;
        }
    }
    void rewind() { mCursor = mStart; } // back to the start of the file (SSX 3's name)

    /* 0x000 */ int mSize; // the file's length
    /* 0x004 */ const char* mStart;
    /* 0x008 */ const char* mCursor;
    /* 0x00C */ char mKey[0x800]; // the current key
};

} // namespace ssx::online::tricky::game

#endif /* SOUND_FILEPARSER_H */
