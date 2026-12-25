// Copied from SSX Tricky's decomp (sound/bankmonitor.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_BANKMONITOR_H
#define TRICKY_SOUND_SOUND_BANKMONITOR_H

#include "monitor.h"

namespace ssx::online::tricky::sound {
class cController;
class cBankMonitorInstance;
class cBankMonitor;
class cStreamInstance;

// What a monitored instance plays (SSX 3's names).
enum eMonitorType {
    MONITOR_NONE = 0,
    MONITOR_BANK = 1,
    MONITOR_MIDI = 2,
    MONITOR_STREAM = 3,
};

// One sound a bank monitor is tracking. Size 0xB0. The names are SSX 3's.
class cBankMonitorInstance {
public:
    cBankMonitorInstance();
    ~cBankMonitorInstance();
    void Reset();
    bool DonePlaying(); // whether the sound is over, asked of the library that plays this kind of sound
    bool IsFree();
    float DistSq(const t4vect& a, const t4vect& b);
    int Dist2Vol(int Vol, float Dist, float Vanish);
    float Doppler(float Delta, float Time);
    void PosUpdate(int Azimuth, int Elevation);
    void VolUpdate(int Vol);
    void StopSound();
    void RestartSound(cBankMonitor* Monitor);
    bool CheckActive(cBankMonitor* Monitor, float Dist);
    void InvalidateDoppler() { mLastDist = -1.0f; }
    void Pause();
    void Resume();
    void SetStream(cStreamInstance* stream, const char* name, int offset);
    void SetMIDI(char* midiData, int bank);
    void PitchUpdate(int Pitch);
    void Fade(float Duration, int Level, bool ResetMonitor);
    // Descriptive name: Sets the pitch bend of the sound.
    void SetPitchBend(int bend) 
    {
        SNDSYS_entercritical();
        SNDpitchbend(mHandle, bend);
        SNDSYS_leavecritical();
    }
    // Runs the instance's callback, then repositions the sound (the controller is the bank monitor).
    void Update(cController* Monitor, float Time);
    void Update3D(cBankMonitor* Monitor, float Time);
    void UpdateVol(int Vol) { mBaseVol = Vol; }
    // Whether the callback is the one this instance calls.
    int Calls(tSndPlayCallback Callback) { return Callback == mCallback; }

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
    void SetVolMultiplier(float multiplier) { mVolMultiplier = multiplier; }
    void SetExternalVol(bool external) { mExternalVol = external; }
    void SetActive(bool active) { mActive = active; }
    // Keeps a copy of the position, for a sound that stays where it started.
    void SetStatic()
    {
        mConstPos = *mPosition;
        mPosition = &mConstPos;
    }
    void SetCloseOnEnd(bool closeOnEnd)
    {
        if (!mCloseStateLocked) {
            mCloseOnEnd = closeOnEnd;
        }
    }
    void SetBank(int Bank, int Patch);
    void SetLastDistance(cBankMonitor* Monitor);

    eMonitorType mMonitorType;
    int mHandle;
    bool mActive;
    // What to start again, by the kind of sound.
    union {
        int mRestartBank;
        char* mRestartData; // a MIDI file, by SetMIDI
        cStreamInstance* mStream;
    };
    union {
        int mRestartPatch;
        char mRestartName[0x40]; // a stream's file name, by SetStream
    };
    int mRestartOffset; // descriptive name; the offset the stream was queued with, by SetStream
    int mFading;
    bool mCloseStateLocked;
    float mLastDist;
    float* mVolControl;
    int mBaseVol;
    const t4vect* mPosition;
    t4vect mConstPos;
    void* mPtr; // the user pointer the play options gave (OPTS_Ptr)
    int mViewport;
    float mVanish;
    float mRadius;
    float mVolMultiplier;
    bool mExternalVol;
    bool mCloseOnEnd;
    tSndPlayCallback mCallback;
    int mLastPitch;
    int mLastVolume;
    int mLastAzimuth;
};

// Descriptive name: how many sounds can be followed at a time.
enum { NUM_BANK_MONITORS = 64 };

// Monitors the sounds played from banks.
class cBankMonitor : public cMonitor {
public:
    cBankMonitor(eSOUNDDEF_MODE audioMode);
    ~cBankMonitor();

    // Vtable slots 5 and 6 (slot 4 is cMonitor::MONITOR_Update).
    virtual void BANKMONITOR_DestroyAll();
    virtual void BANKMONITOR_DestroyAll(tSndPlayCallback Callback); // destroys the instances that call callback
    virtual void BANKMONITOR_Update(float Time) = 0; // slot 7, overridden by cController (SSX 3's name)
    // Slot 8, overridden by cBXAudio (SSX 3's name): sets the options' azimuth and elevation, returns the distance
    // squared.
    virtual float Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts) = 0;

    int FindFreeInstance(int SkipCount);
    // Tracks a sound with the current play options (SSX 3's name); 0 if no instance is free, after stopping the sound.
    cBankMonitorInstance* BANKMONITOR_Create(int Handle, int Vol, eMonitorType Type);
    void BANKMONITOR_Pause();
    void BANKMONITOR_Resume();
    void BANKMONITOR_Destroy(int Index);
    void BANKMONITOR_FadeOut(int handle, float fadeTime, eMonitorType type);
    cBankMonitorInstance* BANKMONITOR_GetHandle(int Handle, eMonitorType type);
    void BANKMONITOR_StopHandle(int Handle, float FadeTime, eMonitorType type);
    int BANKMONITOR_Active(); // how many instances are sounding
    int BANKMONITOR_Used();   // how many instances are not free
    void BANKMONITOR_CameraChange(); // clears the instances' last distances
    bool BANKMONITOR_PositionalEnabled();
    bool BANKMONITOR_DopplerEnabled();
    void BANKMONITOR_SetPositional(bool Enable);
    void BANKMONITOR_SetDoppler(bool Enable);
    int BANKMONITOR_Paused();
    cBankMonitorInstance* BANKMONITOR_GetInstance(int Index);

    volatile int mReEntry;
    bool mDopplerEnable;
    bool mPositionalEnable;
    int mPaused;
    cBankMonitorInstance* mBankMonitorInstance;
};

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_BANKMONITOR_H */
