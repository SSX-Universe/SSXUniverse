// Copied from SSX (2000)'s decomp (sound/soundsys.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#pragma once

#include "soundworld.h"

namespace ssx::online::ssx1::sound {
// The speaker mode the sound system runs in (SSX 3's PSP enum).
enum eSOUNDDEF_MODE {
    keSOUNDDEF_MODE_MONO = 0,
    keSOUNDDEF_MODE_STEREO = 1,
    keSOUNDDEF_MODE_DOLBYSURROUND = 2,
    keSOUNDDEF_MODE_Num = 3,
};

// The result of cSoundSys::SetMode (SSX 3's PSP enum).
enum eSOUNDMANAGER_SETMODE {
    keSOUNDMANAGER_SETMODE_FAIL = 0,
    keSOUNDMANAGER_SETMODE_RESTART = 1,
    keSOUNDMANAGER_SETMODE_SUCCESS = 2,
};

// The base of every sound system class. In this game it holds 0x32000 bytes of data and the vtable pointer
// sits after them, at 0x32000 (checked in sound/monitor; Tricky has one pointer and the vtable pointer at 0x4).
// The vtable has three slots here, the destructor and two that are pure in cMonitor's vtable (0x002BCF68):
// Tricky's SetMode has no slot. There is no cSoundManager in this game: the constructor starts the sound
// library itself, on the 0x32000 bytes the object begins with.
class cSoundSys {
public:

    cSoundSys();
    virtual ~cSoundSys();
    // The assertion handler: sound/musicsys calls it with the test's result, its text
    // ("FILE_size(filename) <= MAXMPFSIZE"), the source file and the line. (Unnamed.)
    virtual void SndAssert(int passed, const char* test, const char* file, int line) = 0;
    virtual unsigned int SndRand() = 0;

    /* 0x32000 */ // vtable pointer
};

// The one cSoundSys (set by its constructor).
extern cSoundSys* SoundSys;

} // namespace ssx::online::ssx1::sound
