// Copied from SSX 3 (the decomp's src/sound/sndplayopts.cpp).
#include "sound/sndplayopts.h"

namespace ssx::online::ssx3::game {

// Fills the default options from the sound library's defaults.
cSndPlayOpts::cSndPlayOpts()
{
    mInst = -1;
    OPTS_Open();
    OPTS_LibDefault();
    OPTS_SetDefault();
    OPTS_Close();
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

} // namespace ssx::online::ssx3::game
