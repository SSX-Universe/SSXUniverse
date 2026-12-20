// Copied from SSX 3 (the decomp's src/ai/control/wipeoutcontrol.h).
#ifndef AI_CONTROL_WIPEOUTCONTROL_H
#define AI_CONTROL_WIPEOUTCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"
#include "animation/animmodel.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

struct tWipeoutCmd { // ai/computer.h
    unsigned int Count : 12;
    unsigned int Reset : 1;
    unsigned int Recover : 1;
};

// Getting up after a wipeout: its saved state. Only the members used by decompiled code are declared.
class cWipeoutControlState {
public:
    // PSP names.
    enum eWRiderState {
        kRS_Launch = 0,
        kRS_Air = 1,
        kRS_Ground = 2,
        kRS_Recover = 3,
        kRS_Stuck = 4,
    };

    /* 0x00 */ eWRiderState RiderState;
    /* 0x10 */ tPose RiderPrevPose;
    /* 0x30 */ tPose BoardPrevPose; // the PSP build has two
    /* 0x50 */ float PrevFramePercent;
    /* 0x54 */ bool IsNewImpact;
    /* 0x60 */ t4Vector LatestImpact;
    /* 0x70 */ float RecoverPercent;
    /* 0x74 */ char Unknown74[0xC];
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state (0x80). Size 0x90 on the PS2 (without cRider).
class cWipeoutControl : public cWipeoutControlState, virtual public cRider {
public:
    cWipeoutControl() {}
    void update(const tWipeoutCmd& cmd);
    void gainFocus(eControlState prev);
    void loseFocus(eControlState next);
    void updateLaunch();
    void updateGround();
    void updateAir();
    void updateRecover();
    void updateStuck();
    void playWipeoutStuckAnim();
    void playWipeoutHitTransitionAnim();
    void playWipeoutAirAnim();
    void playWipeoutGroundAnim();
    void playWipeoutAirRecoverAnim();
    void playWipeoutGroundRecoverAnim();
    float chooseTumbleAnimRate();
    void playWipeoutGroundImpactAnim();
    bool canRecover() const { return RiderState != kRS_Recover; }
    // The board came off (PSP name; out of line there). Retail reads the flag at 0x150 as a word.
    bool isYardsale() const { return *reinterpret_cast<const int*>(&UseBoardOrientation) == 1; }
    // The wipeout hit something at this velocity (PSP name).
    void impact(const t4Vector& velocity)
    {
        IsNewImpact = true;
        LatestImpact = velocity;
    }
};

// The constructor is defined out of line in inline/wipeoutcontrol_142228: retail calls it from
// cRiderHandler::cRiderHandler, where an inline body here would be inlined.

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_WIPEOUTCONTROL_H */
