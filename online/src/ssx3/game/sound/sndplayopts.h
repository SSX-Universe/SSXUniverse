// Copied from SSX 3 (the decomp's src/sound/sndplayopts.h).
#ifndef SOUND_SNDPLAYOPTS_H
#define SOUND_SNDPLAYOPTS_H

#include "sound/soundworld.h"

namespace ssx::online::ssx3::game {

struct cDelayOpts {
    int mTime;
    int mCount;
    int mFeedback;
    int mLevel;
};

// A stack of play options: OPTS_Open pushes a level, the setters change the current level (mInst) and
// OPTS_Close pops it.
class cSndPlayOpts {
public:
    cSndPlayOpts();
    int OPTS_Instance();
    SNDPLAYOPTS* OPTS_Current();
    const t4Vector* OPTS_GetPos();
    bool OPTS_GetStaticPos();
    int OPTS_GetVol();
    float* OPTS_GetVolControl();
    tSndPlayCallback OPTS_GetCallback();
    unsigned short OPTS_GetAzimuth();
    short OPTS_GetElevation();
    cDelayOpts* OPTS_GetDelay();
    void* OPTS_GetPtr();
    int OPTS_GetViewport();
    float OPTS_GetVanish();
    float OPTS_GetRadius();
    bool OPTS_GetExternalVol();
    int OPTS_GetMapToMaxVol();
    bool OPTS_GetCloseOnEnd();
    bool OPTS_GetTwoPlayerPan();
    int OPTS_GetTwoPlayerSide();
    void OPTS_LibDefault();
    void OPTS_SetDefault();
    void OPTS_Reset();
    void resetCurrent();
    void OPTS_Open();
    void OPTS_Close();
    void OPTS_Key(signed char key);
    void OPTS_Velocity(signed char velocity);
    void OPTS_Vol(int vol);
    void OPTS_ScaleVol(float scale);
    void OPTS_ScaleVol(int scale);
    void OPTS_Bend(signed char bend);
    void OPTS_PitchMult(unsigned short mult);
    void OPTS_DelayCount(int count);
    void OPTS_DelayTime(int time);
    void OPTS_DelayFeedback(int feedback);
    void OPTS_DelayLevel(int level);
    void OPTS_Azimuth(unsigned short azimuth);
    void OPTS_Elevation(short elevation);
    void OPTS_Position(const t4Vector* pos);
    void OPTS_StaticPos();
    void OPTS_Viewport(int viewport);
    void OPTS_LowPassCutOffFrequency(int frequency);
    void OPTS_Ptr(void* ptr);
    void OPTS_VolControl(float* control);
    void OPTS_Callback(tSndPlayCallback callback);
    void OPTS_ExternalVol(bool external);
    void OPTS_MapToMaxVol(int vol);
    void OPTS_CloseOnEnd(bool close);
    void OPTS_TwoPlayerPan(bool pan);
    void OPTS_TwoPlayerSide(int side);
    // Sets mRadius, and mVanish to vanish, or to radius when vanish is negative (unnamed; sound/sndplayopts).
    void OPTS_Radius(float radius, float vanish);

    SNDPLAYOPTS mDefault;
    int mInst;
    SNDPLAYOPTS mCurrent[4];
    const t4Vector* mPosition[4];
    bool mPosStatic[4];
    int mBaseVol[4];
    float* mVolControl[4];
    tSndPlayCallback mCallback[4];
    void* mPtr[4];
    int mViewport[4];
    float mVanish[4];
    float mRadius[4];
    cDelayOpts mDelay[4];
    bool mExternalVol[4];
    int mMapToMaxVol[4];
    bool mCloseOnEnd[4];
    bool mTwoPlayerPan[4];
    int mTwoPlayerSide[4];
};

// Inline, as in the July 17 prototype (a .gnu.linkonce section for every OPTS_ method); retail never
// calls one out of line. sound/sndplayopts emits the out-of-line copies.
#define SNDOPTS_MIN(a, b) ((a) < (b) ? (a) : (b))
#define SNDOPTS_MAX(a, b) ((a) >= (b) ? (a) : (b))

inline int cSndPlayOpts::OPTS_Instance()
{
    return mInst;
}

inline SNDPLAYOPTS* cSndPlayOpts::OPTS_Current()
{
    return &mCurrent[mInst];
}

inline const t4Vector* cSndPlayOpts::OPTS_GetPos()
{
    return mPosition[mInst];
}

inline bool cSndPlayOpts::OPTS_GetStaticPos()
{
    return mPosStatic[mInst];
}

inline int cSndPlayOpts::OPTS_GetVol()
{
    return mBaseVol[mInst];
}

inline float* cSndPlayOpts::OPTS_GetVolControl()
{
    return mVolControl[mInst];
}

inline tSndPlayCallback cSndPlayOpts::OPTS_GetCallback()
{
    return mCallback[mInst];
}

inline unsigned short cSndPlayOpts::OPTS_GetAzimuth()
{
    return mCurrent[mInst].azimuth;
}

inline short cSndPlayOpts::OPTS_GetElevation()
{
    return mCurrent[mInst].elevation;
}

inline cDelayOpts* cSndPlayOpts::OPTS_GetDelay()
{
    return &mDelay[mInst];
}

inline void* cSndPlayOpts::OPTS_GetPtr()
{
    return mPtr[mInst];
}

inline int cSndPlayOpts::OPTS_GetViewport()
{
    return mViewport[mInst];
}

inline float cSndPlayOpts::OPTS_GetVanish()
{
    return mVanish[mInst];
}

inline float cSndPlayOpts::OPTS_GetRadius()
{
    return mRadius[mInst];
}

inline bool cSndPlayOpts::OPTS_GetExternalVol()
{
    return mExternalVol[mInst];
}

inline int cSndPlayOpts::OPTS_GetMapToMaxVol()
{
    return mMapToMaxVol[mInst];
}

inline bool cSndPlayOpts::OPTS_GetCloseOnEnd()
{
    return mCloseOnEnd[mInst];
}

inline bool cSndPlayOpts::OPTS_GetTwoPlayerPan()
{
    return mTwoPlayerPan[mInst];
}

inline int cSndPlayOpts::OPTS_GetTwoPlayerSide()
{
    return mTwoPlayerSide[mInst];
}

inline void cSndPlayOpts::OPTS_LibDefault()
{
    SNDplaysetdef(&mCurrent[mInst]);
}

inline void cSndPlayOpts::OPTS_SetDefault()
{
    mDefault = mCurrent[mInst];
}

// Shared by OPTS_Reset and OPTS_Open.
inline void cSndPlayOpts::resetCurrent()
{
    mCurrent[mInst] = mDefault;
    mPosition[mInst] = 0;
    mPosStatic[mInst] = false;
    mBaseVol[mInst] = mCurrent[mInst].vol;
    mVolControl[mInst] = 0;
    mCallback[mInst] = kCB_None;
    mPtr[mInst] = 0;
    mViewport[mInst] = 0;
    mVanish[mInst] = 0.0f;
    mRadius[mInst] = 0.0f;
    mDelay[mInst].mCount = 0;
    mDelay[mInst].mTime = 100;
    mDelay[mInst].mFeedback = 90;
    mDelay[mInst].mLevel = 50;
    mExternalVol[mInst] = false;
    mTwoPlayerPan[mInst] = false;
    mTwoPlayerSide[mInst] = 0;
    mMapToMaxVol[mInst] = 127;
    mCloseOnEnd[mInst] = true;
}

inline void cSndPlayOpts::OPTS_Reset()
{
    resetCurrent();
}

inline void cSndPlayOpts::OPTS_Open()
{
    mInst++;
    resetCurrent();
}

inline void cSndPlayOpts::OPTS_Close()
{
    mInst--;
}

inline void cSndPlayOpts::OPTS_Key(signed char key)
{
    mCurrent[mInst].keynum = key;
}

inline void cSndPlayOpts::OPTS_Velocity(signed char velocity)
{
    mCurrent[mInst].velocity = velocity;
}

inline void cSndPlayOpts::OPTS_Vol(int vol)
{
    mBaseVol[mInst] = vol;
    mCurrent[mInst].vol = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst], 127), 0);
}

inline void cSndPlayOpts::OPTS_ScaleVol(float scale)
{
    mBaseVol[mInst] = SNDOPTS_MAX(SNDOPTS_MIN(mBaseVol[mInst] * scale, 127.0f), 0.0f);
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

inline void cSndPlayOpts::OPTS_PitchMult(unsigned short mult)
{
    mCurrent[mInst].pitchmult = mult;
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

inline void cSndPlayOpts::OPTS_DelayLevel(int level)
{
    mDelay[mInst].mLevel = level;
}

inline void cSndPlayOpts::OPTS_Azimuth(unsigned short azimuth)
{
    mCurrent[mInst].azimuth = azimuth;
}

inline void cSndPlayOpts::OPTS_Elevation(short elevation)
{
    mCurrent[mInst].elevation = elevation;
}

inline void cSndPlayOpts::OPTS_Position(const t4Vector* pos)
{
    mPosition[mInst] = pos;
}

inline void cSndPlayOpts::OPTS_StaticPos()
{
    mPosStatic[mInst] = true;
}

inline void cSndPlayOpts::OPTS_Viewport(int viewport)
{
    mViewport[mInst] = viewport;
}

inline void cSndPlayOpts::OPTS_LowPassCutOffFrequency(int frequency)
{
    mCurrent[mInst].lowpasscutoff = SNDOPTS_MAX(SNDOPTS_MIN(frequency, 0xFFFF), 0);
}

inline void cSndPlayOpts::OPTS_Ptr(void* ptr)
{
    mPtr[mInst] = ptr;
}

inline void cSndPlayOpts::OPTS_VolControl(float* control)
{
    mVolControl[mInst] = control;
}

inline void cSndPlayOpts::OPTS_Callback(tSndPlayCallback callback)
{
    mCallback[mInst] = callback;
}

inline void cSndPlayOpts::OPTS_ExternalVol(bool external)
{
    mExternalVol[mInst] = external;
}

inline void cSndPlayOpts::OPTS_MapToMaxVol(int vol)
{
    mMapToMaxVol[mInst] = vol;
}

inline void cSndPlayOpts::OPTS_CloseOnEnd(bool close)
{
    mCloseOnEnd[mInst] = close;
}

inline void cSndPlayOpts::OPTS_TwoPlayerPan(bool pan)
{
    mTwoPlayerPan[mInst] = pan;
}

inline void cSndPlayOpts::OPTS_TwoPlayerSide(int side)
{
    mTwoPlayerSide[mInst] = side;
}

} // namespace ssx::online::ssx3::game

#endif /* SOUND_SNDPLAYOPTS_H */
