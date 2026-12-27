// Copied from SSX (2000)'s decomp (sound/bankmonitor.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp's header (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24) and
// rewritten for this game from sound/bankmonitor (0x1F4E40-0x1F6108): the layouts, the members and the
// signatures are this game's. The names are Tricky's and SSX 3's.
#pragma once

#include "monitor.h"

namespace ssx::online::ssx1::sound {
// SSX Tricky's names; only the values this game's code was seen to share.
enum  {
    NUM_BANK_MONITORS = 64,
};

class cController;
class cBankMonitorInstance;
class cBankMonitor;
class cStreamInstance;

// What a monitored instance plays (the SSX 3 decomp's names). This game has no MIDI kind: a stream is 2 here.
enum eMonitorType {
    MONITOR_NONE = 0,
    MONITOR_BANK = 1,
    MONITOR_STREAM = 2,
};

// One sound a bank monitor is tracking. Size 0xA0 (Tricky's is 0xB0): there is no external volume, no
// close-on-end, no volume multiplier and no record of the last pitch, volume and azimuth sent.
class cBankMonitorInstance {
public:
    cBankMonitorInstance();
    ~cBankMonitorInstance();
    void Reset();
    bool DonePlaying(); // whether the sound is over, asked of the library that plays this kind of sound
    bool IsFree();
    float DistSq(const t4vect& a, const t4vect& b);
    int Dist2Vol(int Vol, float DistSq, float Vanish);
    float Doppler(float Delta, float Time);
    void SetBank(int Bank, int Patch);
    void SetStream(cStreamInstance* stream, const char* name, int offset);
    void SetLastDistance(cBankMonitor* Monitor);
    void PosUpdate(int Azimuth, int Elevation);
    void PitchUpdate(int Pitch);
    void VolUpdate(int Vol);
    void StopSound();
    void RestartSound(cBankMonitor* Monitor);
    bool CheckActive(cBankMonitor* Monitor, float Dist);
    void Update3D(cBankMonitor* Monitor, float Time);
    void Pause();
    void Resume();
    void Fade(float Duration, int Level);
    // Runs the instance's callback, then repositions the sound (the controller is the bank monitor). Defined in
    // sound/controller.
    void Update(cController* Monitor, float Time);
    void SetPitchBend(int bend); // bends the pitch (unnamed; defined at the end of sound/bxaudio)
    void InvalidateDoppler() { mLastDist = -1.0f; }
    int Calls(tSndPlayCallback Callback) { return Callback == mCallback; }

    // The setters are inline in SSX 3's PSP build, and retail has no copy of them.
    void SetType(eMonitorType type) { mMonitorType = type; }
    void SetHandle(int handle) { mHandle = handle; }
    void SetVolControl(float* control) { mVolControl = control; }
    void SetBaseVol(int vol) { mBaseVol = vol; }
    void SetPosition(const t4vect* position) { mPosition = position; }
    void SetCallback(tSndPlayCallback callback) { mCallback = callback; }
    void SetPtr(void* ptr) { mPtr = ptr; }
    void SetViewport(int viewport) { mViewport = viewport; }
    void SetVanish(float vanish) { mVanish = vanish; }
    void SetRadius(float radius) { mRadius = radius; }
    void SetActive(bool active) { mActive = active; }
    // Keeps a copy of the position, for a sound that stays where it started.
    void SetStatic()
    {
        mConstPos = *mPosition;
        mPosition = &mConstPos;
    }

    /* 0x00 */ eMonitorType mMonitorType;
    /* 0x04 */ int mHandle;
    /* 0x08 */ bool mActive;
    // What to start again, by the kind of sound.
    union {
        /* 0x0C */ int mRestartBank;
        /* 0x0C */ cStreamInstance* mStream;
    };
    union {
        /* 0x10 */ int mRestartPatch;
        /* 0x10 */ char mRestartName[0x40]; // a stream's file name, by SetStream
    };
    /* 0x50 */ int mRestartOffset; // descriptive name; the offset the stream was queued with, by SetStream
    /* 0x54 */ int mFading;
    /* 0x58 */ char Unknown58[0x4]; // nothing uses it
    /* 0x5C */ float mLastDist;
    /* 0x60 */ float* mVolControl;
    /* 0x64 */ int mBaseVol;
    /* 0x68 */ const t4vect* mPosition;
    /* 0x70 */ t4vect mConstPos;
    /* 0x80 */ void* mPtr; // the user pointer the play options gave (OPTS_Ptr)
    /* 0x84 */ int mViewport;
    /* 0x88 */ float mVanish;
    /* 0x8C */ float mRadius;
    /* 0x90 */ tSndPlayCallback mCallback;
};

// Monitors the sounds played from banks. In this game the 64 instances are part of the object (Tricky allocates
// them), which runs from 0x329B0 to 0x351C0.
class cBankMonitor : public cMonitor {
public:
    cBankMonitor();
    ~cBankMonitor();

    // Slots 5 and 6 of this game's vtables, both pure here (0x002BC8C0). cController overrides the first and
    // cBXAudio the second. Tricky's two BANKMONITOR_DestroyAll are not virtual in this game.
    virtual void BANKMONITOR_Update(float Time) = 0; // (SSX 3's name)
    // Sets the options' azimuth and elevation, returns the distance squared (SSX 3's name).
    virtual float Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts) = 0;

    int FindFreeInstance(int SkipCount);
    // Tracks a sound with the current play options (SSX 3's name); 0 if no instance is free, after stopping the sound.
    cBankMonitorInstance* BANKMONITOR_Create(int Handle, int Vol, eMonitorType Type);
    void BANKMONITOR_Pause();
    void BANKMONITOR_Resume();
    void BANKMONITOR_FadeOut(int handle, float fadeTime);
    void BANKMONITOR_Destroy(int Index);
    void BANKMONITOR_DestroyAll();
    void BANKMONITOR_DestroyAll(tSndPlayCallback Callback); // destroys the instances that call callback
    cBankMonitorInstance* BANKMONITOR_GetHandle(int Handle); // the bank sound's instance, or 0
    void BANKMONITOR_StopHandle(int Handle);
    int BANKMONITOR_Active(); // how many instances are sounding
    int BANKMONITOR_Used();   // how many instances are not free
    void BANKMONITOR_CameraChange(); // clears the instances' last distances
    // Inline in SSX 3's header; retail has these copies at the file's end.
    bool BANKMONITOR_PositionalEnabled();
    bool BANKMONITOR_DopplerEnabled();
    void BANKMONITOR_SetPositional(bool Enable);
    void BANKMONITOR_SetDoppler(bool Enable);
    int BANKMONITOR_Paused();
    cBankMonitorInstance* BANKMONITOR_GetInstance(int Index);

    /* 0x329B0 */ volatile int mReEntry;
    /* 0x329B4 */ bool mDopplerEnable;
    /* 0x329B8 */ bool mPositionalEnable;
    /* 0x329BC */ int mPaused;
    /* 0x329C0 */ cBankMonitorInstance mBankMonitorInstance[64]; // ends at 0x351C0
};

extern float gSfxVolumeScale;

} // namespace ssx::online::ssx1::sound
