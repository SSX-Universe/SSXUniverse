// Copied from SSX 3 (the decomp's src/ai/control/finishlinecontrol.h).
#ifndef AI_CONTROL_FINISHLINECONTROL_H
#define AI_CONTROL_FINISHLINECONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// The finish line command (PSP layout). Size 0x4.
struct tFinishLineCmd {
    unsigned int Count : 12;
    int CruiseTurn : 6;
};

// The finish line control's saved state (PSP name). Size 0x4.
class cFinishLineControlState {
public:
    void loseFocus(eControlState next) {} // empty on the PS2: no out-of-line copy
    // PSP names.
    enum eFinishState {
        kFINISH_Brake = 0,
        kFINISH_IntoStance = 1,
        kFINISH_Reaction = 2,
        kFINISH_Done = 3,
    };

    /* 0x00 */ eFinishState FinishState;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state (0x4). Size 0x10 on the PS2 (without cRider).
class cFinishLineControl : public cFinishLineControlState, virtual public cRider {
public:
    void update(const tFinishLineCmd& cmd);
    void gainFocus(eControlState prev);
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_FINISHLINECONTROL_H */
