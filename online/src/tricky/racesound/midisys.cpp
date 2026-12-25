// Copied from SSX Tricky's decomp (sound/midisys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "controller.h"

namespace ssx::online::tricky::sound {
// ONLINE: what an echo plays, as a pointer has no room in a monitor's numbers.
static char* gEchoes[256];
static int gNextEcho = 0;
static int keepEcho(void* data)
{
    gNextEcho = (gNextEcho + 1) & 255;
    gEchoes[gNextEcho] = static_cast<char*>(data);
    return gNextEcho;
}

cMidiSys::cMidiSys(int MaxBanks, eSOUNDDEF_MODE audioMode)
    : cBankSys(MaxBanks, audioMode)
{
    SNDmidiinit();
    mMidiBank = new tMidiBank[MAX_OPTS_LEVELS];
    gpMidiSys = this;
}

cMidiSys::~cMidiSys()
{
    if (mMidiBank) {
        delete[] mMidiBank;
    }
    gpMidiSys = 0;
    SNDmidirestore();
}

void cMidiSys::MIDI_Open(int bank, char* midiData)
{
    OPTS_Open();
    mMidiBank[mInst].mBank = bank;
    mMidiBank[mInst].mData = midiData;
}

// Plays the level's MIDI file, tracks it, and queues its echoes.
int cMidiSys::MIDI_Play()
{
    int baseVol = OPTS_GetVol();
    if (OPTS_GetPos()) {
        OPTS_Vol(0);
    } else if (OPTS_GetVolControl()) {
        OPTS_ScaleVol(*OPTS_GetVolControl());
    }
    int inst = mInst;
    int handle = -1;
    int bank = BANK_Handle(mMidiBank[inst].mBank);
    if (OPTS_GetRadius() == 0.0f && bank >= 0) {
        char* midiData = static_cast<char*>(mMidiBank[inst].mData);
        SNDSYS_entercritical();
        handle = SNDMIDI_play(OPTS_Current(), midiData, bank, -1);
        SNDSYS_leavecritical();
    }
    cBankMonitorInstance* monitor = BANKMONITOR_Create(handle, baseVol, MONITOR_MIDI);
    if (monitor) {
        monitor->SetMIDI(static_cast<char*>(mMidiBank[inst].mData), bank);
    }
    cDelayOpts* delay = OPTS_GetDelay();
    if (delay->mCount > 0) {
        int delayTime = 0;
        int vol = baseVol * delay->mLevel / 100;
        while (delay->mCount > 0) {
            delay->mCount--;
            delayTime += delay->mTime;
            vol = vol * delay->mFeedback / 100;
            if (vol > 127) {
                vol = 127;
            }
            if (vol < 0) {
                vol = 0;
            }
            if (vol == 0) {
                break;
            }
            MONITOR_Create(delayTime, static_cast<tMonitorCallback>(&cMidiSys::EchoCallback), OPTS_GetVolControl(),
                           mMidiBank[inst].mBank, keepEcho(mMidiBank[inst].mData), vol, 0);
        }
    }
    OPTS_Close();
    return handle;
}

int cMidiSys::EchoCallback(cMonitorInstance* instance)
{
    gpMidiSys->MIDI_Open(instance->mData1, gEchoes[instance->mData2]);
    gpMidiSys->OPTS_VolControl(static_cast<float*>(instance->mPtr));
    gpMidiSys->OPTS_Vol(instance->mData3);
    gpMidiSys->MIDI_Play();
    return 1;
}

} // namespace ssx::online::tricky::sound
