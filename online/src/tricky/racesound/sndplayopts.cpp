// Copied from SSX Tricky's decomp (sound/sndplayopts.cpp): changed only to run in SSX Online (// ONLINE:).
#include "sndplayopts.h"

namespace ssx::online::tricky::sound {
cSndPlayOpts::cSndPlayOpts(eSOUNDDEF_MODE mode)
    : cSoundSys(mode)
{
    mInst = -1;
    mCurrent = new SNDPLAYOPTS[MAX_OPTS_LEVELS];
    mPosStatic = new bool[MAX_OPTS_LEVELS];
    mBaseVol = new int[MAX_OPTS_LEVELS];
    mVolControl = new float*[MAX_OPTS_LEVELS];
    mPtr = new void*[MAX_OPTS_LEVELS];
    mViewport = new int[MAX_OPTS_LEVELS];
    mVanish = new float[MAX_OPTS_LEVELS];
    mRadius = new float[MAX_OPTS_LEVELS];
    mDelay = new cDelayOpts[MAX_OPTS_LEVELS];
    mExternalVol = new bool[MAX_OPTS_LEVELS];
    mCloseOnEnd = new bool[MAX_OPTS_LEVELS];
    OPTS_Open();
    OPTS_LibDefault();
    OPTS_SetDefault();
    OPTS_Close();
}

cSndPlayOpts::~cSndPlayOpts()
{
    if (mCurrent) {
        delete[] mCurrent;
    }
    if (mPosStatic) {
        delete[] mPosStatic;
    }
    if (mBaseVol) {
        delete[] mBaseVol;
    }
    if (mVolControl) {
        delete[] mVolControl;
    }
    if (mPtr) {
        delete[] mPtr;
    }
    if (mViewport) {
        delete[] mViewport;
    }
    if (mVanish) {
        delete[] mVanish;
    }
    if (mRadius) {
        delete[] mRadius;
    }
    if (mDelay) {
        delete[] mDelay;
    }
    if (mExternalVol) {
        delete[] mExternalVol;
    }
    if (mCloseOnEnd) {
        delete[] mCloseOnEnd;
    }
}

void cSndPlayOpts::OPTS_Radius(float radius, float vanish)
{
    mRadius[mInst] = radius;
    if (vanish < 0.0f) {
        mVanish[mInst] = radius;
    } else {
        mVanish[mInst] = vanish;
    }
}

// The rest, up to the type info, are the copies of the header's inline functions.

} // namespace ssx::online::tricky::sound
