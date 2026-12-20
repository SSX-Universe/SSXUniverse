// Copied from SSX 3 (the decomp's src/ai/motion/handplantmotion.h).
#ifndef AI_MOTION_HANDPLANTMOTION_H
#define AI_MOTION_HANDPLANTMOTION_H

#include "common.h"
#include "vector.h"
#include "ai/rider.h"
#include "ai/riderstates.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;
struct tIntersectInfo;

// The handplant's saved state (names from the PSP build). Size 0xA0; the PS2 bools are 4 bytes.
struct cHandplantMotionState {
    /* 0x00 */ t4Vector InitPos;
    /* 0x10 */ t4Vector ExitVel;
    /* 0x20 */ t4Vector SplineDir;
    /* 0x30 */ t4Vector SplinePos;
    /* 0x40 */ t4Vector ApproachDir;
    /* 0x50 */ t4Vector AirPredictorPos;
    /* 0x60 */ t4Vector AirPredictorVel;
    /* 0x70 */ t4Vector SnapRotationAxis;
    /* 0x80 */ float SnapRotationRate;
    /* 0x84 */ float EnterSec;
    /* 0x88 */ float ElapsedSec;
    /* 0x8C */ float InitTangentSpeed;
    /* 0x90 */ bool IsRailSpline;
    /* 0x94 */ bool IsToeside; // passed to cHandplantControl::init
    /* 0x98 */ char Unknown98[0x8];
};

// The rider motion used during a handplant.
class cHandplantMotion : public cHandplantMotionState, virtual public cRider {
public:
    cHandplantMotion() {}
    void gainFocus(eMotionState prev);
    void loseFocus(eMotionState next);
    void step();
    void resolve();
    bool calcExitVel();
    void init(float enterSec, const tIntersectInfo& info);
    bool isToeside() const { return IsToeside; } // PSP inline
};

// The constructor is defined out of line in inline/handplantmotion_141320: retail calls it from
// cRiderHandler::cRiderHandler, where an inline body here would be inlined.

} // namespace ssx::online::ssx3::game

#endif /* AI_MOTION_HANDPLANTMOTION_H */
