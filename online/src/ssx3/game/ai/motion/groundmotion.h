// Copied from SSX 3 (the decomp's src/ai/motion/groundmotion.h).
#ifndef AI_MOTION_GROUNDMOTION_H
#define AI_MOTION_GROUNDMOTION_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// The ground motion's saved state (PSP names, 4-byte bool). Size 0x18.
class cGroundMotionState {
public:
    /* 0x00 */ float ChatterTime;
    /* 0x04 */ float PowderDepth1G;
    /* 0x08 */ float PowderDepth3G;
    /* 0x0C */ bool ForceNaturalAir;
    /* 0x10 */ int AITickOnGainFocus;
    /* 0x14 */ int AITickOnLoseFocus;
};

// The rider motion used on the ground. Derives from cRider virtually; its pointer to the shared cRider is at 0x18.
class cGroundMotion : public cGroundMotionState, virtual public cRider {
public:
    cGroundMotion();
    void gainFocus(eMotionState prev);
    void loseFocus(eMotionState next);
    void step();
    void resolve();
    bool setupGroundVectors(tIntersectInfo& info, float& depth);
    float getBoostForce(const tSurfData* surfData);
    float getSlipForce(const tSurfData* surfData, float arg1, float arg2);
    void checkWallCollisions();
    float getDigForce(const tSurfData* surfData, float edge, float speed, float lean);
    // The push of the snow at a depth (positive is above the surface). The last argument is unused.
    float getSnowForce(const tSurfData* surfData, float depth, float depthSpeed, float arg3);
    int getAITickOnGainFocus() { return AITickOnGainFocus; } // PSP name
    void notifyNaturalAir() { AITickOnLoseFocus = -1; } // PSP name
};

} // namespace ssx::online::ssx3::game

#endif /* AI_MOTION_GROUNDMOTION_H */
