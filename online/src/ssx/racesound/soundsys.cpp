// Copied from SSX (2000)'s decomp (sound/soundsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "soundsys.h"

namespace ssx::online::ssx1::sound {
// ONLINE: the sound library is there already (../../ea/sound).
cSoundSys::cSoundSys()
{
    SoundSys = this;
}

// Shuts the sound library down.
cSoundSys::~cSoundSys()
{
    SoundSys = 0;
}

} // namespace ssx::online::ssx1::sound
