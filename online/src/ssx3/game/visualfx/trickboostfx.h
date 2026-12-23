// Copied from SSX 3 (the decomp's src/visualfx/trickboostfx.h).
#ifndef VISUALFX_TRICKBOOSTFX_H
#define VISUALFX_TRICKBOOSTFX_H

#include "common.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

// The blur trails of a trick boost (PSP name; the PSP's cRiderHandler holds two as members, the PS2 derives
// from one). Only mPositionBuffer of the PSP's members is mapped to the PS2 so far.
// One of cRiderHandler's bases on the PS2. It derives from cRider virtually; its pointer to the shared cRider is
// at 0x0 (its in-charge ctor __13cTrickBoostFXi builds the cRider at 0x110). 0x110 bytes without cRider.
class cTrickBoostFX : virtual public cRider {
public:
    // PSP names.
    cTrickBoostFX();
    ~cTrickBoostFX();
    // PSP names, by their place after the destructor and their callers (cRiderHandler::resetRiderFX,
    // updateRiderFX, renderRiderFX). The PSP versions take the rider; the PS2 uses its cRider base.
    void reset();
    void update();
    void render();
    /* 0x004 */ int mAttachedLeftSparkleID; // PSP 0x0 (the PS2 shifts everything by the 4-byte cRider pointer)
    /* 0x008 */ int mAttachedRightSparkleID; // PSP 0x4
    /* 0x00C */ int mNumActiveBlurBuffers; // PSP 0x8
    /* 0x010 */ int mCurrentBlurBuffer; // PSP 0xC
    /* 0x014 */ char Unknown14[0xC];
    // The nested empty array ctor loop in the ctor (3 x 4). The PSP's mPositionBuffer is [4][3]; the name is
    // carried over, the other PSP members below aren't mapped yet.
    /* 0x020 */ t4Vector mPositionBuffer[3][4];
    /* 0x0E0 */ t4Vector mConnectVertLeft;
    /* 0x0F0 */ t4Vector mConnectVertRight;
    /* 0x100 */ char Unknown100[0x10]; // PSP mVOffset is at 0xF0 there
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_TRICKBOOSTFX_H */
