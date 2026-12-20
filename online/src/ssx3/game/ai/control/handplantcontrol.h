// Copied from SSX 3 (the decomp's src/ai/control/handplantcontrol.h).
#ifndef AI_CONTROL_HANDPLANTCONTROL_H
#define AI_CONTROL_HANDPLANTCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

struct tIntersectInfo;

// The handplant control's input for one frame (PSP layout). Size 0x4.
struct tHandplantCmd {
    // The balance input, -1 to 1 (PSP name; the PSP build divides by 31).
    float getHandplantBalance() const { return HandplantBalance * (1.0f / 31.0f); }

    unsigned int Count : 12;
    unsigned int Reset : 1;
    unsigned int Handplant : 1;
    int HandplantBalance : 6;
};

// The handplant control's saved state (PSP names, 4-byte bool). Size 0x14.
class cHandplantControlState {
public:
    // PSP names.
    enum eHandplantType {
        kHT_HS = 0, // heelside
        kHT_TS = 1, // toeside
        kHT_Num = 2,
    };

    /* 0x00 */ float EnterSec;
    /* 0x04 */ float CurBalance;
    /* 0x08 */ bool IsMissedHandplant;
    /* 0x0C */ bool IsRailSpline;
    /* 0x10 */ eHandplantType HandplantType;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state. Size 0x20 on the PS2 (without cRider).
class cHandplantControl : public cHandplantControlState, virtual public cRider {
public:
    void update(const tHandplantCmd& cmd);
    void gainFocus(eControlState prev);
    void loseFocus(eControlState next);
    void init(float enterSec, const tIntersectInfo& info, bool isToeside);
    void playHandplantAnim(eHandplantMode mode, cHandplantControlState::eHandplantType type);
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_HANDPLANTCONTROL_H */
