// Copied from SSX 3 (the decomp's src/ai/control/naturalaircontrol.h).
#ifndef AI_CONTROL_NATURALAIRCONTROL_H
#define AI_CONTROL_NATURALAIRCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// A natural air command from the controller (PSP layout).
struct tNaturalAirCmd {
    /* 0x0 */ unsigned int Count : 12;
    /* 0x0 */ unsigned int Reset : 1;
    /* 0x0 */ unsigned int Handplant : 1;
    /* 0x0 */ unsigned int AttackLeft : 1;
    /* 0x0 */ unsigned int AttackRight : 1;
    /* 0x0 */ int GrabID : 8;
    /* 0x0 */ int CruiseTurn : 6;
    /* 0x4 */ int CruiseCrouch : 6;

    float getCruiseTurn() const { return CruiseTurn * (1.0f / 31.0f); } // PSP names
    float getCruiseCrouch() const { return CruiseCrouch * (1.0f / 31.0f); }
    void setCruiseTurn(float value) { CruiseTurn = static_cast<int>(value * 31.0f); }
};

// The natural air control's saved state (PSP names, 4-byte bool). Size 0x14.
class cNaturalAirControlState {
public:
    /* 0x00 */ float LimitAng;
    /* 0x04 */ float LimitMag;
    /* 0x08 */ bool IsPunchHeld;
    /* 0x0C */ bool IsGrabHeld;
    /* 0x10 */ int InitGrabHeld;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state (0x14). Size 0x20 on the PS2 (without cRider).
class cNaturalAirControl : public cNaturalAirControlState, virtual public cRider {
public:
    void update(const tNaturalAirCmd& cmd);
    void gainFocus(eControlState prev);
    void loseFocus(eControlState next);
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_NATURALAIRCONTROL_H */
