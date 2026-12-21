// Copied from SSX 3 (the decomp's src/sound/bankmonitor.h).
#ifndef SOUND_BANKMONITOR_H
#define SOUND_BANKMONITOR_H

#include "sound/monitor.h"

namespace ssx::online::ssx3::game {

class cBankMonitor;

// What a monitored instance plays (PSP names).
enum eMonitorType {
    MONITOR_NONE = 0,
    MONITOR_BANK = 1,
    MONITOR_MIDI = 2,
};

// One sound a bank monitor is tracking.
class cBankMonitorInstance {
public:
    cBankMonitorInstance();
    void StopSound();
    void RestartSound(cBankMonitor* monitor);
    bool CheckActive(cBankMonitor* monitor, float dist);
    void SetBank(int Bank, int Patch);
    void SetMIDI(const char* song, int bank); // ONLINE: the song itself
    float DistSq(const t4Vector& a, const t4Vector& b);
    void Reset();
    // Whether callback is the one this instance calls.
    bool Calls(tSndPlayCallback callback) { return callback == mCallback; }
    bool DonePlaying();
    bool IsFree();
    void PitchUpdate(int Pitch);
    void* GetPtr() const { return mPtr; }     // PSP name (out of line there)
    void UpdateVol(int vol) { mBaseVol = vol; } // PSP name (out of line there)
    void VolUpdate(int Vol);
    void Pause();
    void Resume();
    int Dist2Vol(int Vol, float Dist, float Vanish);
    float Doppler(float delta, float time);
    void PosUpdate(int azimuth, int elevation);
    void SetLastDistance(cBankMonitor* monitor);
    void InvalidateDoppler() { mLastDist = -1.0f; }
    // The setters below are PSP inlines.
    void SetType(eMonitorType type) { mMonitorType = type; }
    void SetHandle(int handle) { mHandle = handle; }
    void SetVolControl(float* control) { mVolControl = control; }
    void SetBaseVol(int vol) { mBaseVol = vol; }
    void SetPosition(const t4Vector* position) { mPosition = position; }
    void SetCallback(tSndPlayCallback callback) { mCallback = callback; }
    void SetPtr(void* ptr) { mPtr = ptr; }
    void SetViewport(int viewport) { mViewport = viewport; }
    void SetVanish(float vanish) { mVanish = vanish; }
    void SetRadius(float radius) { mRadius = radius; }
    void SetVolMultiplier(float multiplier) { mVolMultiplier = multiplier; }
    void SetExternalVol(bool external) { mExternalVol = external; }
    void SetMapToMaxVol(int vol) { mMapToMaxVol = vol; }
    void SetTwoPlayerPan(bool pan) { mTwoPlayerPan = pan; }
    void SetTwoPlayerSide(int side) { mTwoPlayerSide = side; }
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
    void Fade(float time, int volume, bool stopAtEnd);
    void Update3D(cBankMonitor* monitor, float delta);
    void Update(cSSXAudio* controller, float delta);

    int mMonitorType; // eMonitorType
    int mHandle;
    bool mActive;
    int mRestartBank;
    int mRestartPatch;
    const char* mRestartSong = 0; // ONLINE: a MIDI song's, which the game kept in mRestartBank
    int mFading;
    bool mCloseStateLocked;
    float mLastDist;
    float* mVolControl;
    int mBaseVol;
    const t4Vector* mPosition;
    t4Vector mConstPos;
    void* mPtr;
    int mViewport;
    float mVanish;
    float mRadius;
    float mVolMultiplier;
    bool mExternalVol;
    int mMapToMaxVol;
    bool mCloseOnEnd;
    bool mTwoPlayerPan;
    int mTwoPlayerSide;
    tSndPlayCallback mCallback;
    int mLastPitch;
    int mLastVolume;
    int mLastAzimuth;
};

// Monitors the sounds played from banks.
class cBankMonitor : public cMonitor {
public:
    cBankMonitor();

    // Calc3DPos positions an instance's sound in opts and returns the squared distance to it.
    void BANKMONITOR_DestroyAll();
    void BANKMONITOR_DestroyAll(tSndPlayCallback callback); // destroys the instances that call callback
    void BANKMONITOR_DestroyAllWithPtr(void* ptr);           // cSSXAudio::StopRiderSound passes the rider
    virtual void BANKMONITOR_Update(float dt) = 0;
    virtual float Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts) = 0;

    void BANKMONITOR_Pause();
    void BANKMONITOR_Resume();
    void BANKMONITOR_CameraChange(); // clears the instances' last distances
    void BANKMONITOR_StopHandle(int handle, float fadeTime, eMonitorType type);
    int FindFreeInstance(int which);
    void BANKMONITOR_FadeOut(int handle, float fadeTime, eMonitorType type);
    void BANKMONITOR_Destroy(int index);
    void BANKMONITOR_StopBank(int bank, float fadeTime);
    int BANKMONITOR_Active();
    int BANKMONITOR_Used();
    cBankMonitorInstance* BANKMONITOR_GetHandle(int handle, eMonitorType type);
    // Takes a free instance for a sound the library has just started, set up from the current play options.
    cBankMonitorInstance* BANKMONITOR_Create(int handle, int vol, eMonitorType type);
    // PSP names; inline (out-of-line copies follow the cMonitor ones).
    cBankMonitorInstance* BANKMONITOR_GetInstance(int index) { return &mBankMonitorInstance[index]; }
    int BANKMONITOR_Paused() { return mPaused; }
    void BANKMONITOR_SetDoppler(bool enable) { mDopplerEnable = enable; }
    void BANKMONITOR_SetPositional(bool enable) { mPositionalEnable = enable; }
    bool BANKMONITOR_DopplerEnabled() { return mDopplerEnable; }
    bool BANKMONITOR_PositionalEnabled() { return mPositionalEnable; }

    int mReEntry;
    bool mDopplerEnable;
    bool mPositionalEnable;
    int mPaused = 0;
    std::deque<cBankMonitorInstance> mBankMonitorInstance; // ONLINE: as many as it takes
};

} // namespace ssx::online::ssx3::game

#endif /* SOUND_BANKMONITOR_H */
