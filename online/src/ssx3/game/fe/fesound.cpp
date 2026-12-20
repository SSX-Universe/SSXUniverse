// Copied from SSX 3 (the decomp's src/fe/fesound.cpp).
#include "fe/hudworld.h"
#include "fe/fesound.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

cOVSound::cOVSound()
{
    mDummyVar = 0;
}

// Plays a menu sound through cSSXAudio (cSSXAudio::MenuSound). ONLINE: by way of ../../hud.cpp.
void cOVSound::playSound(int sound)
{
    switch (sound) {
    case 1:
        HUDWorld->MenuSounds.push_back(keMenuSoundType_IGLeftRight);
        break;
    case 2:
        HUDWorld->MenuSounds.push_back(keMenuSoundType_IGUpDown);
        break;
    case 3:
        HUDWorld->MenuSounds.push_back(keMenuSoundType_IGBack);
        break;
    case 4:
        HUDWorld->MenuSounds.push_back(keMenuSoundType_IGError);
        break;
    case 5:
        HUDWorld->MenuSounds.push_back(keMenuSoundType_IGForward);
        break;
    case 6:
        HUDWorld->MenuSounds.push_back(keMenuSoundType_IGForward);
        break;
    }
}

} // namespace ssx::online::ssx3::game
