// Copied from SSX (2000)'s decomp (sound/banksys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "controller.h"

namespace ssx::online::ssx1::sound {
cBankSys::cBankSys(int MaxBanks)
    : cBankManager(MaxBanks)
{
    gBankSys = this;
}

cBankSys::~cBankSys()
{
}

// Monitor callback: plays patch mData2 of bank mData1 at volume mData3, under the volume control mPtr. The delayed
// sounds and the echoes use it.
int cBankSys::Play2DCallback(cMonitorInstance* Inst)
{
    gBankSys->SFX_Begin(Inst->mData1, Inst->mData2);
    gBankSys->OPTS_VolControl(static_cast<float*>(Inst->mPtr));
    gBankSys->OPTS_Vol(Inst->mData3);
    gBankSys->SFX_End();
    return 1;
}

// Plays the sound that SFX_Begin opened, gives it a monitor instance and posts its echoes. A sound with a place
// starts silent: the monitor sets its volume. Returns the handle, or -1.
int cBankSys::SFX_End()
{
    int baseVol = OPTS_GetVol();
    if (OPTS_GetPos()) {
        OPTS_Vol(0);
    } else if (OPTS_GetVolControl()) {
        OPTS_ScaleVol(*OPTS_GetVolControl());
        OPTS_ScaleVol(gSfxVolumeScale);
    }
    int handle = -1;
    int inst = mInst;
    // A sound with a radius is started by its monitor instance once the listener is inside it.
    if (OPTS_GetRadius() == 0.0f) {
        int bankHandle = BANK_Handle(mBank[inst]);
        handle = SNDBANK_play(bankHandle, mPatch[inst], OPTS_Current());
    }
    cBankMonitorInstance* monitor = BANKMONITOR_Create(handle, baseVol, MONITOR_BANK);
    if (monitor) {
        int bankHandle = BANK_Handle(mBank[inst]);
        monitor->SetBank(bankHandle, mPatch[inst]);
    }
    cDelayOpts* delay = OPTS_GetDelay();
    int delayTime = 0;
    int vol = baseVol * delay->mLevel / 100;
    while (delay->mCount > 0) {
        delay->mCount--;
        delayTime += delay->mTime;
        MONITOR_Create(delayTime, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback), OPTS_GetVolControl(),
                       mBank[inst], mPatch[inst], vol, 0);
        vol = vol * delay->mFeedback / 100;
        vol = vol < 128 ? vol : 127;
        vol = vol > -1 ? vol : 0;
        if (vol == 0) {
            break;
        }
    }
    OPTS_Close();
    return handle;
}

// Plays a sound at a volume.
int cBankSys::SFX_Play2DVol(int Bank, int Patch, int Vol)
{
    SFX_Begin(Bank, Patch);
    OPTS_Vol(Vol);
    return SFX_End();
}

// Plays a sound with the options as they stand.
int cBankSys::SFX_Play2D(int Bank, int Patch)
{
    OPTS_Open();
    mBank[mInst] = Bank;
    mPatch[mInst] = Patch;
    return SFX_End();
}

// The copies of the header's inline functions.

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
cSoundSys* SoundSys = 0;

// The unit's small variables.
cBankSys* gBankSys;

} // namespace ssx::online::ssx1::sound
