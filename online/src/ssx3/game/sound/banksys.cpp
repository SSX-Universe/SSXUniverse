// Copied from SSX 3 (the decomp's src/sound/banksys.cpp).
#include "sound/ssxaudio.h"

namespace ssx::online::ssx3::game {

// The monitor callback of a delayed 2D sound: plays patch mData2 of bank mData1 at volume mData3 under the volume
// control in mPtr (PSP name). The last call is the PSP's cBankSys::SFX_End.
int cSSXAudio::Play2DCallback(cMonitorInstance* instance)
{
    SFX_Begin(instance->mData1, instance->mData2);
    OPTS_VolControl(static_cast<float*>(instance->mPtr));
    OPTS_Vol(instance->mData3);
    SFX_End();
    return 1;
}

// The monitor callback of a delayed 2D sound with a pitch: like Play2DCallback (patch mData2 of bank mData1 at volume
// mData3 under the volume control in mPtr), with mData4 as the pitch multiplier (PSP name).
int cSSXAudio::Play2DCallbackWithPitchMult(cMonitorInstance* instance)
{
    SFX_Begin(instance->mData1, instance->mData2);
    OPTS_VolControl(static_cast<float*>(instance->mPtr));
    OPTS_Vol(instance->mData3);
    OPTS_PitchMult(instance->mData4);
    SFX_End();
    return 1;
}

// Plays the current play-options level's patch from its bank and closes the level (the PSP's cBankSys::SFX_End; see
// docs/unnamed_symbols.md): scales the volume, starts the sound, and unless it failed with close-on-end set, gives it
// a bank monitor and posts its echoes (Play2DCallback). Returns the sound handle, or -1.
int cSSXAudio::SFX_End()
{
    int baseVol = OPTS_GetVol();
    if (OPTS_GetPos()) {
        OPTS_Vol(0);
    } else if (OPTS_GetVolControl()) {
        OPTS_ScaleVol(*OPTS_GetVolControl());
    }
    int inst = mInst;
    int handle = SoundWorld->Library->SNDBANK_play(mBank[inst], mPatch[inst], OPTS_Current());
    if (handle >= 0 || !OPTS_GetCloseOnEnd()) {
        cBankMonitorInstance* monitor = BANKMONITOR_Create(handle, baseVol, MONITOR_BANK);
        if (monitor) {
            monitor->SetBank(mBank[inst], mPatch[inst]);
        }
        cDelayOpts* delay = OPTS_GetDelay();
        if (delay->mCount > 0) {
            int delayTime = 0;
            int vol = baseVol * delay->mLevel / 100;
            while (delay->mCount > 0) {
                delay->mCount--;
                delayTime += delay->mTime;
                vol = vol * delay->mFeedback / 100;
                if (vol > 0x7F) {
                    vol = 0x7F;
                }
                if (vol < 0) {
                    vol = 0;
                }
                if (vol == 0) {
                    break;
                }
                MONITOR_Create(delayTime,
                               kCB_Play2DCallback,
                               OPTS_GetVolControl(), mBank[inst], mPatch[inst], vol, 0);
            }
        }
    }
    OPTS_Close();
    return handle;
}

// ---- sound/controller.cpp

// Updates every bank monitor instance; time stands still for them while the monitor is paused.
void cSSXAudio::BANKMONITOR_Update(float dt)
{
    if (cBankMonitor::mPaused) {
        dt = 0.0f;
    }
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        mBankMonitorInstance[i].Update(this, dt);
    }
}

void cMonitorInstance::Update(cSSXAudio* controller)
{
    if (mEnabled == 0) {
        return;
    }
    mCountdown -= 10;
    if (mCountdown < 5) {
        if (controller->Call(mCallback, this) != 0) {
            Reset();
        } else {
            mCountdown += mCountReset;
        }
    }
}

// Unless monitoring is paused, runs the monitor's own update and then every callback slot on this controller.
void cSSXAudio::MONITOR_Update()
{
    if (!MONITOR_Paused()) {
        cMonitor::MONITOR_Update();
        for (int i = 0; i < static_cast<int>(mMonitorInstance.size()); i++) {
            mMonitorInstance[i].Update(this);
        }
    }
}

} // namespace ssx::online::ssx3::game
