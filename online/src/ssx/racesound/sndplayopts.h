// Copied from SSX (2000)'s decomp (sound/sndplayopts.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp's header (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24) and
// rewritten for this game from sound/sndplayopts (0x207840-0x208620): the layout, the members and their order
// are this game's.
#pragma once

#include "soundsys.h"

namespace ssx::online::ssx1::sound {
// The inline functions have out-of-line copies in sound/sndplayopts (#pragma implementation in the .cpp), in the reverse
// of the declaration order.

class cController;
class cBankMonitorInstance;
// Called for each monitored sound bank instance (the SSX 3 decomp's type).
typedef void (cController::*tSndPlayCallback)(cBankMonitorInstance*, float);

// The delay effect's settings, one per level (SSX 3's cDelayOpts). Size 0x10.
struct cDelayOpts {
    /* 0x0 */ int mTime;
    /* 0x4 */ int mCount;
    /* 0x8 */ int mFeedback;
    /* 0xC */ int mLevel;
};

// A stack of play options, four levels deep. In this game the levels' arrays are part of the object (Tricky
// allocates each), which runs from 0x32004, after cSoundSys's vtable pointer, to 0x32160. There is no
// mExternalVol and no mCloseOnEnd, the radius and the vanish distance have a setter each, and three more
// setters work on two bytes of SNDPLAYOPTS that Tricky's class leaves alone. The names are Tricky's and SSX 3's.
class cSndPlayOpts : public cSoundSys {
public:
    cSndPlayOpts();
    ~cSndPlayOpts();
    // Every member from here on is inline and works on the current level.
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
    void OPTS_LibDefault(); // the sound library's defaults for the current level
    void OPTS_SetDefault(); // makes the current level the defaults
    void OPTS_Reset();      // gives the current level the defaults
    void OPTS_Open();       // pushes a level with the defaults
    void OPTS_Close();      // pops a level
    void OPTS_Key(signed char key);
    void OPTS_Velocity(signed char velocity);
    void OPTS_Vol(int vol);
    void OPTS_ScaleVol(float scale);
    void OPTS_ScaleVol(int scale);
    void OPTS_Bend(signed char bend);
    void OPTS_DelayCount(int count);
    void OPTS_DelayTime(int time);
    void OPTS_DelayFeedback(int feedback);
    void OPTS_DelayLevel(int level);
    // Three setters Tricky's class does not have (unnamed): use3dpos = 0, pan = value, use3dpos = 1.
    void func_00207C20();
    void func_00207BF8(signed char value);
    void func_00207BD0();
    void OPTS_Azimuth(unsigned short azimuth);
    void OPTS_Elevation(short elevation);
    void OPTS_Position(const void* pos);
    void OPTS_Vanish(float vanish); // descriptive name (the setter of what OPTS_GetVanish reads)
    void OPTS_Radius(float radius);
    void OPTS_StaticPos();
    void OPTS_Viewport(int viewport);
    void OPTS_Ptr(void* ptr);
    void OPTS_VolControl(float* control);
    void OPTS_Callback(tSndPlayCallback callback);

    /* 0x32004 */ SNDPLAYOPTS mDefault;
    /* 0x3201C */ volatile int mInst; // the current level
    /* 0x32020 */ SNDPLAYOPTS mCurrent[4];
    /* 0x32080 */ const void* mPosition[4];
    /* 0x32090 */ bool mPosStatic[4]; // bool is four bytes with this compiler
    /* 0x320A0 */ int mBaseVol[4];
    /* 0x320B0 */ float* mVolControl[4];
    /* 0x320C0 */ tSndPlayCallback mCallback[4];
    /* 0x320E0 */ void* mPtr[4];
    /* 0x320F0 */ int mViewport[4];
    /* 0x32100 */ float mVanish[4];
    /* 0x32110 */ float mRadius[4];
    /* 0x32120 */ cDelayOpts mDelay[4]; // ends at 0x32160
};

// The sound library's call that fills in its default play options.

inline void cSndPlayOpts::OPTS_LibDefault()
{
    SNDplaysetdef(&mCurrent[mInst]);
}

inline void cSndPlayOpts::OPTS_SetDefault()
{
    mDefault = mCurrent[mInst];
}

inline void cSndPlayOpts::OPTS_Close()
{
    mInst--;
}

inline void cSndPlayOpts::OPTS_Reset()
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
}

#define SNDOPTS_MIN(a, b) ((a) < (b) ? (a) : (b))
#define SNDOPTS_MAX(a, b) ((a) >= (b) ? (a) : (b))
#define SNDOPTS_FMAX(a, b) ((a) < (b) ? (b) : (a))

inline void cSndPlayOpts::OPTS_Position(const void* pos)
{
    mPosition[mInst] = pos;
}

inline void cSndPlayOpts::OPTS_Vol(int vol)
{
    mBaseVol[mInst] = vol;
    mCurrent[mInst].vol = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst], 127), 0);
}

inline void cSndPlayOpts::OPTS_VolControl(float* control)
{
    mVolControl[mInst] = control;
}

inline void cSndPlayOpts::OPTS_ScaleVol(float scale)
{
    mBaseVol[mInst] = static_cast<int>(SNDOPTS_FMAX(SNDOPTS_MIN(mBaseVol[mInst] * scale, 127.0f), 0.0f));
    mCurrent[mInst].vol = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst], 127), 0);
}

inline void cSndPlayOpts::OPTS_ScaleVol(int scale)
{
    mBaseVol[mInst] = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst] * scale / 127, 127), 0);
    mCurrent[mInst].vol = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst], 127), 0);
}

inline void cSndPlayOpts::OPTS_Bend(signed char bend)
{
    mCurrent[mInst].bend = bend;
}

inline void cSndPlayOpts::OPTS_Key(signed char key)
{
    mCurrent[mInst].keynum = key;
}

inline void cSndPlayOpts::OPTS_Velocity(signed char velocity)
{
    mCurrent[mInst].velocity = velocity;
}

inline void cSndPlayOpts::OPTS_DelayLevel(int level)
{
    mDelay[mInst].mLevel = level;
}

inline void cSndPlayOpts::func_00207C20()
{
    mCurrent[mInst].azimuth = 0; // ONLINE: the library has no word for it
}

inline void cSndPlayOpts::func_00207BF8(signed char value)
{
    mCurrent[mInst].azimuth = value << 8; // ONLINE
}

inline void cSndPlayOpts::func_00207BD0()
{
}

inline void cSndPlayOpts::OPTS_Azimuth(unsigned short azimuth)
{
    mCurrent[mInst].azimuth = azimuth;
}

inline void cSndPlayOpts::OPTS_Elevation(short elevation)
{
    mCurrent[mInst].elevation = elevation;
}

inline void cSndPlayOpts::OPTS_DelayCount(int count)
{
    mDelay[mInst].mCount = count;
}

inline void cSndPlayOpts::OPTS_DelayTime(int time)
{
    mDelay[mInst].mTime = time;
}

inline void cSndPlayOpts::OPTS_DelayFeedback(int feedback)
{
    mDelay[mInst].mFeedback = feedback;
}

inline void cSndPlayOpts::OPTS_Vanish(float vanish)
{
    mVanish[mInst] = vanish;
}

inline void cSndPlayOpts::OPTS_Radius(float radius)
{
    mRadius[mInst] = radius;
}

inline void cSndPlayOpts::OPTS_StaticPos()
{
    mPosStatic[mInst] = true;
}

inline void cSndPlayOpts::OPTS_Ptr(void* ptr)
{
    mPtr[mInst] = ptr;
}

inline void cSndPlayOpts::OPTS_Callback(tSndPlayCallback callback)
{
    mCallback[mInst] = callback;
}

inline void cSndPlayOpts::OPTS_Viewport(int viewport)
{
    mViewport[mInst] = viewport;
}

inline void cSndPlayOpts::OPTS_Open()
{
    if (mInst < 3) { // ONLINE
        mInst++;
    }
    OPTS_Reset();
}

} // namespace ssx::online::ssx1::sound
