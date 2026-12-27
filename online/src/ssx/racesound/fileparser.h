// Copied from SSX (2000)'s decomp (sound/fileparser.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#pragma once

#include "soundworld.h"

namespace ssx::online::ssx1::sound {
// A reader for the sound .INF files (SSX 3's PSP name; cMusicSys reads data/config/music.inf with it). Tricky's has a
// 0x800-byte key buffer where the PSP's has 0x804. Its methods are in sound/fileparser.cpp
// (SSX 3's file).
// This game (SSX 2000) has no SkipComment: SkipSpace holds the comment test.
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
    bool AssignString(const char* ID, char* Dest, int Size); // ONLINE: with the room there is
    template <int Room> bool AssignString(const char* ID, char (&Dest)[Room]) { return AssignString(ID, Dest, Room); }
    bool AssignFloat(const char* key, float* out);
    bool AssignInt(const char* ID, int* Dest);
    int ExpectToken(const char* Token);
    char* GetString();
    int GetInt();
    float GetFloat();
    char GetChar();
    bool SkipSpace();
    int FindEOL();
    void rewind() { mCursor = mStart; } // back to the start of the file (SSX 3's name)

    /* 0x000 */ int mSize; // the file's length
    /* 0x004 */ char* mStart;
    /* 0x008 */ char* mCursor;
    /* 0x00C */ char mKey[0x800]; // the current key
};

} // namespace ssx::online::ssx1::sound
