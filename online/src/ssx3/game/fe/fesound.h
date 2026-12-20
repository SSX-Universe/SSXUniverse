// Copied from SSX 3 (the decomp's src/fe/fesound.h).
#ifndef FE_FESOUND_H
#define FE_FESOUND_H

#include "fe/hudgraphics.h"
#include "ui/uisound.h"

namespace ssx::online::ssx3::game {

// The front-end (FE) and in-game (IG) menu sounds (PSP names).
enum eMenuSoundType {
    keMenuSoundType_FEForward = 0,
    keMenuSoundType_FEBack = 1,
    keMenuSoundType_FELeftRight = 2,
    keMenuSoundType_FEUpDown = 3,
    keMenuSoundType_FEError = 4,
    keMenuSoundType_FEScrollText = 5,
    keMenuSoundType_FESelectText = 6,
    keMenuSoundType_FEChallenge = 7,
    keMenuSoundType_FEMail = 8,
    keMenuSoundType_IGForward = 9,
    keMenuSoundType_IGBack = 10,
    keMenuSoundType_IGLeftRight = 11,
    keMenuSoundType_IGUpDown = 12,
    keMenuSoundType_IGError = 13,
    keMenuSoundType_IGOverlayPopup = 14,
    keMenuSoundType_SnowSwoosh = 15,
    keMenuSoundType_Num = 16
};

// The overlay UI sounds. Retail vtable _vt$8cOVSound.
class cOVSound : public cUISoundInterface {
public:
    cOVSound();
    virtual ~cOVSound();
    virtual void playSound(int sound);
    virtual void soundInitialize(); // PSP names (empty on the PS2)
    virtual void soundShutdown();

    // vtable pointer at 0x0
    /* 0x4 */ int mDummyVar;
};

inline cOVSound::~cOVSound() {}

inline void cOVSound::soundInitialize() {}

inline void cOVSound::soundShutdown() {}

} // namespace ssx::online::ssx3::game

#endif /* FE_FESOUND_H */
