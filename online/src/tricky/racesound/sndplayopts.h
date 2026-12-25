// Copied from SSX Tricky's decomp (sound/sndplayopts.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_SNDPLAYOPTS_H
#define TRICKY_SOUND_SOUND_SNDPLAYOPTS_H

#include "soundsys.h"

namespace ssx::online::tricky::sound {
// The members written in the class have out-of-line copies in sound/sndplayopts, in the reverse of the declaration
// order.

class cController;
class cBankMonitorInstance;
// Called for each monitored sound bank instance (SSX 3's type).
typedef void (cController::*tSndPlayCallback)(cBankMonitorInstance*, float);

// The delay effect's settings, one per level (SSX 3's cDelayOpts). Size 0x10.
struct cDelayOpts {
    int mTime;
    int mCount;
    int mFeedback;
    int mLevel;
};

#define SNDOPTS_MIN(a, b) ((a) < (b) ? (a) : (b))
#define SNDOPTS_MAX(a, b) ((a) >= (b) ? (a) : (b))
#define SNDOPTS_FMAX(a, b) ((a) < (b) ? (b) : (a))

// Descriptive name: how many times OPTS_Open can be called before an OPTS_Close.
enum { MAX_OPTS_LEVELS = 4 };

// A stack of play options (SSX 3's cSndPlayOpts, without mCloseOnEnd and the two-player members). Tricky's sound
// classes derive from each other in a plain chain.
class cSndPlayOpts : public cSoundSys {
public:
    cSndPlayOpts(eSOUNDDEF_MODE mode);
    ~cSndPlayOpts();
    // The members from here to OPTS_CloseOnEnd work on the current level (SSX 3's names and order).
    int OPTS_Instance() { return mInst; }
    SNDPLAYOPTS* OPTS_Current() { return &mCurrent[mInst]; }
    const void* OPTS_GetPos() { return mPosition[mInst]; }
    bool OPTS_GetStaticPos() { return mPosStatic[mInst]; }
    int OPTS_GetVol() { return mBaseVol[mInst]; }
    float* OPTS_GetVolControl() { return mVolControl[mInst]; }
    tSndPlayCallback OPTS_GetCallback() { return mCallback[mInst]; }
    unsigned short OPTS_GetAzimuth() { return mCurrent[mInst].azimuth; }
    short OPTS_GetElevation() { return mCurrent[mInst].elevation; }
    cDelayOpts* OPTS_GetDelay() { return &mDelay[mInst]; }
    void* OPTS_GetPtr() { return mPtr[mInst]; }
    int OPTS_GetViewport() { return mViewport[mInst]; }
    float OPTS_GetVanish() { return mVanish[mInst]; }
    float OPTS_GetRadius() { return mRadius[mInst]; }
    bool OPTS_GetExternalVol() { return mExternalVol[mInst]; }
    bool OPTS_GetCloseOnEnd() { return mCloseOnEnd[mInst]; }
    void OPTS_LibDefault() { SNDplaysetdef(&mCurrent[mInst]); } // the sound library's defaults for the current level
    void OPTS_SetDefault() { mDefault = mCurrent[mInst]; } // makes the current level the defaults
    void OPTS_Reset() // gives the current level the defaults
    {
        mCurrent[mInst] = mDefault;
        mPosition[mInst] = 0;
        mPosStatic[mInst] = false;
        mBaseVol[mInst] = mCurrent[mInst].vol;
        mVolControl[mInst] = 0;
        mCallback[mInst] = 0;
        mPtr[mInst] = 0;
        mViewport[mInst] = 0;
        mVanish[mInst] = 0.0f;
        mRadius[mInst] = 0.0f;
        mDelay[mInst].mCount = 0;
        mDelay[mInst].mTime = 100;
        mDelay[mInst].mFeedback = 90;
        mDelay[mInst].mLevel = 50;
        mExternalVol[mInst] = false;
        mCloseOnEnd[mInst] = true;
    }
    void OPTS_Open() // pushes a level with the defaults
    {
        mInst++;
        OPTS_Reset();
    }
    void OPTS_Close() { mInst--; } // pops a level
    void OPTS_Key(signed char key) { mCurrent[mInst].keynum = key; }
    void OPTS_Velocity(signed char velocity) { mCurrent[mInst].velocity = velocity; }
    void OPTS_Vol(int vol)
    {
        mBaseVol[mInst] = vol;
        mCurrent[mInst].vol = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst], 127), 0);
    }
    void OPTS_ScaleVol(float scale)
    {
        mBaseVol[mInst] = static_cast<int>(SNDOPTS_FMAX(SNDOPTS_MIN(mBaseVol[mInst] * scale, 127.0f), 0.0f));
        mCurrent[mInst].vol = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst], 127), 0);
    }
    void OPTS_ScaleVol(int scale)
    {
        mBaseVol[mInst] = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst] * scale / 127, 127), 0);
        mCurrent[mInst].vol = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst], 127), 0);
    }
    void OPTS_Bend(signed char bend) { mCurrent[mInst].bend = bend; }
    void OPTS_DelayCount(int count) { mDelay[mInst].mCount = count; }
    void OPTS_DelayTime(int time) { mDelay[mInst].mTime = time; }
    void OPTS_DelayFeedback(int feedback) { mDelay[mInst].mFeedback = feedback; }
    void OPTS_DelayLevel(int level) { mDelay[mInst].mLevel = level; }
    void OPTS_Azimuth(unsigned short azimuth) { mCurrent[mInst].azimuth = azimuth; }
    void OPTS_Elevation(short elevation) { mCurrent[mInst].elevation = elevation; }
    void OPTS_Position(const void* pos) { mPosition[mInst] = pos; }
    void OPTS_StaticPos() { mPosStatic[mInst] = true; }
    void OPTS_Viewport(int viewport) { mViewport[mInst] = viewport; }
    void OPTS_Ptr(void* ptr) { mPtr[mInst] = ptr; }
    void OPTS_VolControl(float* control) { mVolControl[mInst] = control; }
    void OPTS_Callback(tSndPlayCallback callback) { mCallback[mInst] = callback; }
    void OPTS_ExternalVol(bool external) { mExternalVol[mInst] = external; }
    void OPTS_CloseOnEnd(bool close) { mCloseOnEnd[mInst] = close; }
    // Sets mRadius, and mVanish to vanish or, when that is negative, to radius (descriptive name, from SSX 3).
    void OPTS_Radius(float radius, float vanish);

    SNDPLAYOPTS mDefault;
    volatile int mInst; // the current level
    SNDPLAYOPTS* mCurrent;
    const void* mPosition[MAX_OPTS_LEVELS];
    bool* mPosStatic;
    int* mBaseVol;
    float** mVolControl;
    tSndPlayCallback mCallback[MAX_OPTS_LEVELS];
    void** mPtr;
    int* mViewport;
    float* mVanish;
    float* mRadius;
    cDelayOpts* mDelay;
    bool* mExternalVol;
    bool* mCloseOnEnd;
};

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_SNDPLAYOPTS_H */
