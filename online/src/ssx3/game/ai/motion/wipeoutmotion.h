// Copied from SSX 3 (the decomp's src/ai/motion/wipeoutmotion.h).
#ifndef AI_MOTION_WIPEOUTMOTION_H
#define AI_MOTION_WIPEOUTMOTION_H

#include "common.h"
#include "vector.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

class cRiderSphereTree;
struct tPose;

// The wipeout's saved state (PSP names, 4-byte bool). Size 0x40.
class cWipeoutMotionState {
public:
    // PSP names.
    enum eWMotionState {
        kWMS_Ground = 0,
        kWMS_Air = 1,
    };

    /* 0x00 */ int WipeoutMotionState; // eWMotionState in the PSP build
    /* 0x04 */ bool ForceNaturalAir;
    /* 0x10 */ t4Vector BoardVelocity;
    /* 0x20 */ t4Vector BoardAngVelocity;
    /* 0x30 */ t4Vector RiderAngVelocity;
};

// The rider motion used during a wipeout. Size 0x70 on the PS2 (without cRider); its cRider pointer is at 0x40.
class cWipeoutMotion : public cWipeoutMotionState, virtual public cRider {
public:
    cWipeoutMotion();
    ~cWipeoutMotion();
    float intersectGround(tIntersectInfo& info, const t4Vector& axis); // PSP name
    int getWipeoutMotionState() const { return WipeoutMotionState; }
    void gainFocus(eMotionState prev);
    void loseFocus(eMotionState next);
    void step();
    void resolve();
    void throwRider(const t4Vector& velocity, const t4Vector& angVelocity);
    // Throws the board off (where the PSP has throwItem); see docs/unnamed_symbols.md.
    void throwItem(const t4Vector& velocity, const t4Vector& angVelocity, const tPose& orientation);
    const t4Vector& getRiderAngVel() { return RiderAngVelocity; }
    void stepItemMotion(); // see docs/unnamed_symbols.md
    void resolveItemMotion(); // descriptive name
    void updateBoardSphereTree(); // name by its PSP place (docs/unnamed_symbols.md has its callers)
    void stepAirMotion();
    void resolveAirMotion();
    void stepGroundMotion();
    void resolveGroundMotion();

    /* 0x44 */ cRiderSphereTree* BoardSphereTree;
    /* 0x48 */ char Unknown48[0x8];
    /* 0x50 */ tBoundBox BoardIntersectBox; // PSP name
};

} // namespace ssx::online::ssx3::game

#endif /* AI_MOTION_WIPEOUTMOTION_H */
