// Copied from SSX 3 (the decomp's src/ai/control/gatecontrol.h).
#ifndef AI_CONTROL_GATECONTROL_H
#define AI_CONTROL_GATECONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// A gate command from the controller (PSP names).
struct tGateCmd {
    float getAnticipate() const { return Anticipate * (1.0f / 31.0f); }

    /* 0x0 */ unsigned int Count : 12;
    /* 0x0 */ int Anticipate : 6;
};

// The gate control's saved state (PSP layout). Size 0x14.
class cGateControlState {
public:
    void loseFocus(eControlState next) {} // empty on the PS2: no out-of-line copy
    float getGateAnticipate() const { return GateAnticipate; }
    // PSP names.
    enum eGateState {
        kGS_GateRock = 0,
        kGS_GateLaunch = 1,
        kGS_Sit = 2,
        kGS_GetupFromSit = 3,
    };

    /* 0x00 */ eGateState GateState;
    /* 0x04 */ float HeldAtExtremeSec;
    /* 0x08 */ float CurThrustMin;
    /* 0x0C */ float CurThrustMax;
    /* 0x10 */ float GateAnticipate;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state (0x14). Size 0x20 on the PS2 (without cRider).
class cGateControl : public cGateControlState, virtual public cRider {
public:
    // PSP ctor body (0x0040E69C); retail inlines it into the cRiderHandler ctor.
    cGateControl() { GateState = kGS_GateRock; }
    void gainFocus(eControlState prev);
    void update(const tGateCmd& cmd);
    void doGateRock(const tGateCmd& cmd);
    void doGateLaunch(const tGateCmd& cmd);
    void doGetupFromSit(const tGateCmd& cmd);
    bool isLaunchAllowed();
    bool isForceLaunch();
    void doSit(const tGateCmd& cmd);
    void setGateRock() { GateState = kGS_GateRock; }
    void setIsSitting() { GateState = kGS_Sit; } // PSP name
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_GATECONTROL_H */
