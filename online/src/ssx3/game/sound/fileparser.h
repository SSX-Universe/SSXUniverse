// Copied from SSX 3 (the decomp's src/sound/fileparser.h).
#ifndef SOUND_FILEPARSER_H
#define SOUND_FILEPARSER_H

#include "common.h"

namespace ssx::online::ssx3::game {

// A reader for the sound .INF files (PSP name; CROWD.INF, the speech and mix files). The size is only an
// upper bound from cCrowdSys::CROWD_Init's frame.
class FileParser {
public:
    FileParser(const char* name, int memFlags); // loads the whole file
    ~FileParser();
    bool FindSection(const char* section);        // finds a section
    char* GetName();                          // the next key
    char* FindNextSection();                          // the next section's name, or 0
    bool FindPartialSection(const char* name);           // finds a section whose name starts, or is the start of, name (PS2 only)
    bool SkipSectionNames();                           // skips empty sections; IsEOF after them (unnamed)
    bool IsEOF();                           // at the end of the section
    // Each reads the current key's value after an "=" when the key is the one asked for (PSP names; the
    // float pair is PS2 only, named after the others).
    bool AssignString(const char* key, char* out);
    bool AssignFloat(const char* key, float* out);
    bool AssignInt(const char* key, int* out);
    int ExpectToken(const char* token);  // nonzero when the token isn't next (PSP name)
    char* GetString();                   // PSP name: a quoted string, into mKey
    int GetInt();                        // PSP name
    float GetFloat();
    char GetChar();                       // PSP name
    bool SkipSpace();                     // PSP name
    bool SkipComment();                   // PSP name
    int FindEOL();                        // PSP name: nonzero at the end of the file
    void rewind() { mCursor = mStart; }

    /* 0x000 */ int mSize; // the file's length (descriptive names)
    /* 0x004 */ char* mStart;
    /* 0x008 */ char* mCursor;
    /* 0x00C */ char mKey[0x804]; // the current key (descriptive name)
};

} // namespace ssx::online::ssx3::game

#endif /* SOUND_FILEPARSER_H */
