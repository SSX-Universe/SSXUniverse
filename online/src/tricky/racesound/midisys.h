// Copied from SSX Tricky's decomp (sound/midisys.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_MIDISYS_H
#define TRICKY_SOUND_SOUND_MIDISYS_H

#include "banksys.h"

namespace ssx::online::tricky::sound {
// What a level of play options plays with MIDI_Play (descriptive).
struct tMidiBank {
    int mBank;
    void* mData;
};

// The MIDI bank system (sound/midisys.cpp in SSX 3's July 17 build). Only the members used by decompiled code are
// declared.
class cMidiSys : public cBankSys {
public:
    cMidiSys(int MaxBanks, eSOUNDDEF_MODE audioMode);
    ~cMidiSys();
    void MIDI_Open(int bank, char* midiData); // sets up a MIDI file to play on the bank (SSX 3's name)
    // A monitor callback: plays the sequence in the instance (bank in mData1, data in mData2) again at the volume in
    // mData3, SSX 3's cMidiSys::EchoCallback.
    // Descriptive name: Plays the delayed echo of a MIDI sound.
    int EchoCallback(cMonitorInstance* instance);
    int MIDI_Play(); // plays it with the current play options (descriptive name, as in SSX 3)

    tMidiBank* mMidiBank; // one per level of play options ("MIDIBANKS" is its allocation tag)
};

// The MIDI system, set by its constructor and cleared by its destructor.
// Descriptive name: SSX 3 (descriptive): gpMidiSys at 0x004A3744.
extern cMidiSys* gpMidiSys;

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_MIDISYS_H */
