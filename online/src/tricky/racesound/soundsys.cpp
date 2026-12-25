// Copied from SSX Tricky's decomp (sound/soundsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "soundsys.h"

namespace ssx::online::tricky::sound {
cSoundSys::cSoundSys(eSOUNDDEF_MODE mode)
{
    SoundSys = this;
}

cSoundSys::~cSoundSys()
{
    SoundSys = 0;
}

eSOUNDMANAGER_SETMODE cSoundSys::SetMode(eSOUNDDEF_MODE mode)
{
    return keSOUNDMANAGER_SETMODE_SUCCESS; // ONLINE: always stereo
}


} // namespace ssx::online::tricky::sound
