// Copied from SSX Tricky's decomp (sound/fileparser.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_FILEPARSER_H
#define TRICKY_SOUND_SOUND_FILEPARSER_H

#include "soundworld.h"

namespace ssx::online::tricky::sound {
// A reader for the sound .INF files (SSX 3's PSP name; cMusicSys reads data/config/music.inf with it). Tricky's has a
// 0x800-byte key buffer where the PSP's has 0x804. Its methods are in sound/fileparser.cpp
// (SSX 3's file).
class FileParser {
public:
    FileParser(const char* Filename, int MemType); // loads the whole file
    ~FileParser();
    bool FindSection(const char* Section);
    char* GetName();
    char* FindNextSection();
    bool FindPartialSection(const char* name);
    bool SkipSectionNames();
    bool IsEOF();
    bool AssignString(const char* ID, char* Dest, int Size); // ONLINE: writes no more than that
    template <int N> bool AssignString(const char* ID, char (&Dest)[N]) { return AssignString(ID, Dest, N); }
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
    void rewind() { mCursor = mStart; } // back to the start of the file (SSX 3's name)

    int mSize; // the file's length
    char* mStart;
    char* mCursor;
    char mKey[0x800]; // the current key
};

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_FILEPARSER_H */
