// Copied from SSX 3 (the decomp's src/ai/control/ubergrindcontrol.h).
#ifndef AI_CONTROL_UBERGRINDCONTROL_H
#define AI_CONTROL_UBERGRINDCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// An uber grind command from the controller (PSP names).
struct tUberGrindCmd {
    float getRailBalance() const { return RailBalance * (1.0f / 31.0f); }

    /* 0x0 */ unsigned int Count : 12;
    /* 0x0 */ unsigned int Reset : 1;
    /* 0x0 */ unsigned int BoostPressed : 1;
    /* 0x0 */ unsigned int BoostHeld : 1;
    /* 0x0 */ int UberGrindID : 8;
    /* 0x0 */ int RailBalance : 6;
};

// The uber grind control's saved state (PSP names). Size 0x8.
class cUberGrindControlState {
public:
    // PSP names.
    enum eGrindState {
        kGS_Locked = 0,
        kGS_Hold = 1,
        kGS_Over = 2,
    };

    void loseFocus(eControlState next) {} // empty on the PS2: no out-of-line copy
    void setCurrentGrind(int grind) { CurrentGrind = grind; }
    int getCurrentGrind() const { return CurrentGrind; }

    /* 0x00 */ int GrindState; // eGrindState in the PSP build
    /* 0x04 */ int CurrentGrind;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state (0x8). Size 0x10 on the PS2 (without cRider).
class cUberGrindControl : public cUberGrindControlState, virtual public cRider {
public:
    void update(const tUberGrindCmd& cmd);
    void gainFocus(eControlState prev);
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_UBERGRINDCONTROL_H */
