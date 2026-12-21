// Copied from SSX 3 (the decomp's src/sound/midisys.cpp).
#include "sound/ssxaudio.h"

namespace ssx::online::ssx3::game {

// Opens a level of play options for a MIDI sound and records its bank and data in that level's 8-byte MIDIBANKS
// entry (cMidiSys::Unknown10: the bank, then the data).
void cSSXAudio::MIDI_Open(int bank, char* data)
{
    OPTS_Open();
    mMidiBanks[mInst].bank = bank;
    mMidiBanks[mInst].data = data;
}

// The current level's 8-byte MIDIBANKS entry (cMidiSys::Unknown10, filled by MIDI_Open): the bank, then the data.
static inline int& midiBank(cSSXAudio* sys, int inst)
{
    return sys->mMidiBanks[inst].bank;
}

static inline char*& midiData(cSSXAudio* sys, int inst)
{
    return sys->mMidiBanks[inst].data;
}

// Plays the MIDI sequence of the current play-options level (cMidiSys_PlayMidi in the DevvyDont decomp; name kept
// func_): scales its volume, starts it when its bank is loaded and it has no radius, gives it a MIDI monitor, posts
// its echoes (EchoCallback) and closes the level. Returns the sound handle, or -1.
int cSSXAudio::MIDI_Play()
{
    int baseVol = OPTS_GetVol();
    if (OPTS_GetPos()) {
        OPTS_Vol(0);
    } else if (OPTS_GetVolControl()) {
        OPTS_ScaleVol(*OPTS_GetVolControl());
    }
    int inst = mInst;
    int handle = -1;
    int bank = midiBank(this, inst); // ONLINE: the library knows banks by their numbers
    if (OPTS_GetRadius() == 0.0f && bank >= 0) {
        char* data = midiData(this, inst);
        handle = SNDMIDI_play(OPTS_Current(), data, bank, -1);
    }
    cBankMonitorInstance* monitor = BANKMONITOR_Create(handle, baseVol, MONITOR_MIDI);
    if (monitor) {
        monitor->SetMIDI(midiData(this, inst), bank);
    }
    // ONLINE: no echoes: the game sets none on MIDI (nothing calls OPTS_Delay).
    OPTS_Close();
    return handle;
}

} // namespace ssx::online::ssx3::game
