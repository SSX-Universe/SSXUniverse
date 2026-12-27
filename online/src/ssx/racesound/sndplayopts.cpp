// Copied from SSX (2000)'s decomp (sound/sndplayopts.cpp): changed only to run in SSX Online (// ONLINE:).
#include "sndplayopts.h"

namespace ssx::online::ssx1::sound {
// Takes the sound library's defaults as the class's own.
cSndPlayOpts::cSndPlayOpts()
    : cSoundSys(), mInst(-1)
{
    OPTS_Open();
    OPTS_LibDefault();
    OPTS_SetDefault();
    OPTS_Close();
}

cSndPlayOpts::~cSndPlayOpts()
{
}

// The rest of the unit is the out-of-line copies of the header's inline members.

} // namespace ssx::online::ssx1::sound
