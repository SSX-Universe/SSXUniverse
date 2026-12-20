// Copied from SSX 3 (the decomp's src/visualfx/boardsparkfx.h).
#ifndef VISUALFX_BOARDSPARKFX_H
#define VISUALFX_BOARDSPARKFX_H

#include "common.h"
#include "ai/rider.h"
#include "outside.h"

namespace ssx::online::ssx3::game {
class cReplayFramePtr;

class cDynamicColourEmitter;
struct tParticleData;
struct tParticleEmitter;

// The sparks off a board's edge on rails and rock (PSP name and member names). The PS2 keeps the flash
// positions and sizes in plain arrays where the PSP has tSpriteBasic, and its flags are 4 bytes. Members no
// decompiled code uses are unknown.
// One of cRiderHandler's bases on the PS2. It derives from cRider virtually; its pointer to the shared cRider is
// at 0x0 (its in-charge ctor __13cBoardSparkFXi builds the cRider at 0xB0). 0xB0 bytes without cRider.
class cBoardSparkFX : virtual public cRider {
public:
    cBoardSparkFX();
    virtual ~cBoardSparkFX();
    void reset();
    // July 17 names (.gnu.linkonce.t); nothing calls them in retail.
    void update();
    void render();

    /* 0x04 */ char Unknown04[0xC];
    /* 0x10 */ t4Vector mFlashBasePosition;
    /* 0x20 */ cDynamicColourEmitter* mEmitter;
    /* 0x24 */ tParticleData* mEmitterData;
    /* 0x28 */ tParticleEmitter* mSparkEmitter;
    /* 0x2C */ char Unknown2C[0x4];
    /* 0x30 */ t4Vector mFlashPositions[3]; // the PSP has three 0x30-byte tSpriteBasic here
    /* 0x60 */ float mFlashSizes[3];
    /* 0x6C */ int mSetupEmitters; // 4 bytes on the PS2 (a bool on the PSP)
    /* 0x70 */ int mRenderSparks; // 4 bytes each on the PS2 (bools on the PSP)
    /* 0x74 */ int mRenderSparkFlash;
    /* 0x78 */ int mRenderChunks;
    /* 0xA4 */ char UnknownA4[0xC];
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_BOARDSPARKFX_H */
