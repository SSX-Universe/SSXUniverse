// Copied from SSX 3 (the decomp's src/ai/motion/railslidemotion.h).
#ifndef AI_MOTION_RAILSLIDEMOTION_H
#define AI_MOTION_RAILSLIDEMOTION_H

#include "common.h"
#include "vector.h"
#include "ai/rider.h"
#include "ai/riderstates.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// The rail slide saved state (PSP layout with a 4-byte bool). Size 0x50.
struct cRailslideMotionState {
    /* 0x00 */ t4Vector RailNorm;
    /* 0x10 */ float RailLeanAngle;
    /* 0x14 */ float RailTime;
    /* 0x18 */ float RailOffCenter;
    /* 0x1C */ float CrookedSlideAngle;
    /* 0x20 */ bool ForceNaturalAir;
    /* 0x24 */ tInvalidResourceID SplineID; // starts invalid (retail stores -1 before the ctor body sets it again)
    /* 0x30 */ t4Vector PrevPos;
    /* 0x40 */ float StuckSec;
};

// The rider motion used while sliding on a rail. Only the members used by decompiled code are declared.
class cRailslideMotion : public cRailslideMotionState, virtual public cRider {
public:
    // PSP ctor body (0x0040D7A0); retail inlines it into the cRiderHandler ctor.
    cRailslideMotion()
    {
        SplineID = tResourceID::Invalid();
        RailOffCenter = 0.0f;
        RailNorm = t4Vector::ZAxis;
    }
    void gainFocus(eMotionState prev);
    void loseFocus(eMotionState next);
    void step();
    void resolve();
    void checkTerrainCollisions();
    // The up direction on a rail running along railNorm, leaned by RailLeanAngle unless the rail is steep.
    t4Vector getRailUpNorm(const t4Vector& railNorm);
    // Sets CrookedSlideAngle, the angle between the rider's front and the rail, held within 45 degrees.
    void setCrookedAngle(const t4Vector& railNorm);
    float getOffCenter() const { return RailOffCenter; }
};

} // namespace ssx::online::ssx3::game

#endif /* AI_MOTION_RAILSLIDEMOTION_H */
