// Copied from SSX Tricky's decomp (sound/soundsys.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_SOUNDSYS_H
#define TRICKY_SOUND_SOUND_SOUNDSYS_H

#include "soundworld.h"

namespace ssx::online::tricky::sound {
// The speaker mode the sound system runs in (SSX 3's PSP enum).
enum eSOUNDDEF_MODE {
    keSOUNDDEF_MODE_MONO = 0,
    keSOUNDDEF_MODE_STEREO = 1,
    keSOUNDDEF_MODE_DOLBYSURROUND = 2,
    keSOUNDDEF_MODE_DTS = 3, // descriptive name: four channels as DTS; SSX 3's enum ends before it
};

// Descriptive names, for the sound library: the pitch a sound was recorded at, as a multiplier with 12 bits after the
// point, and the middle of the bend.
enum { SOUND_PITCH_NORMAL = 0x1000, SOUND_BEND_NONE = 64 };

// The result of cSoundSys::SetMode (SSX 3's PSP enum).
enum eSOUNDMANAGER_SETMODE {
    keSOUNDMANAGER_SETMODE_FAIL = 0,
    keSOUNDMANAGER_SETMODE_RESTART = 1,
    keSOUNDMANAGER_SETMODE_SUCCESS = 2,
};


// The base of every sound system class, inherited virtually. The vtable pointer sits at 0x4, after pManager.
class cSoundSys {
public:
    cSoundSys(eSOUNDDEF_MODE mode);
    virtual ~cSoundSys();
    virtual eSOUNDMANAGER_SETMODE SetMode(eSOUNDDEF_MODE mode);
    virtual void Unknown_2() = 0;
    virtual unsigned int SndRand() = 0;

    // vtable pointer
};

// The one cSoundSys (set by its constructor).
extern cSoundSys* SoundSys;

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_SOUNDSYS_H */
