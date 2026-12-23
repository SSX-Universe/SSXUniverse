// Copied from SSX 3 (the decomp's src/visualfx/boltonfxinterface.h).
#ifndef VISUALFX_BOLTONFXINTERFACE_H
#define VISUALFX_BOLTONFXINTERFACE_H

#include "common.h"

namespace ssx::online::ssx3::game {

class cAttachedEmitterFX;
class cRider;
class cFERider;

// One running bolt-on effect (no source name). Size 0xC.
struct tBoltOnSlot {
    tBoltOnSlot();

    /* 0x0 */ int mEmitterSlot; // cAttachedEmitterFX's slot, or -1
    /* 0x4 */ int Unknown4;     // the second argument of cAttachedEmitterFX::addEmitter
    /* 0x8 */ int mType;        // its first argument
};

// The effects on a rider's bolt-on parts. The name is the retail allocation tag; only what decompiled code uses
// is declared. Size 0xC8.
class cBoltOnFXInterface {
public:
    cBoltOnFXInterface(cRider* rider, cAttachedEmitterFX* emitters);
    cBoltOnFXInterface(cFERider* rider, cAttachedEmitterFX* emitters);
    void BoltOnsHaveBeenUpdated(); // sets Unknown00
    void resetSlots();                       // marks every slot free
    int findSlot(int type, int unknown);   // the slot running that effect, else starts it
    int addSlot(int type, int unknown);   // starts the effect in a free slot; returns the slot, or 0
    // Starts the effects of the rider's fitted bolt-ons and stops the rest (updateBoltOnFX calls it
    // while Unknown00 is set).
    void assignCharBolts();

    /* 0x00 */ int Unknown00; // set to 1
    /* 0x04 */ cRider* mRider;
    /* 0x08 */ cFERider* mFERider;
    /* 0x0C */ cAttachedEmitterFX* mAttachedEmitterFX; // July 17 name ("mAttachedEmitterFX!=NULL", read at 0xC there)
    /* 0x10 */ tBoltOnSlot mSlots[15];
    /* 0xC4 */ // vtable pointer
    virtual ~cBoltOnFXInterface();
};

inline void cBoltOnFXInterface::BoltOnsHaveBeenUpdated()
{
    Unknown00 = 1;
}

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_BOLTONFXINTERFACE_H */
