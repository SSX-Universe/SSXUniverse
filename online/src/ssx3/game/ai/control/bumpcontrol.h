// Copied from SSX 3 (the decomp's src/ai/control/bumpcontrol.h).
#ifndef AI_CONTROL_BUMPCONTROL_H
#define AI_CONTROL_BUMPCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

// The commands a bumped rider takes (PSP layout).
struct tBumpCmd {
    float getCruiseTurn() const { return CruiseTurn * (1.0f / 31.0f); }
    float getRailBalance() const { return RailBalance * (1.0f / 31.0f); }

    unsigned int Count : 12;
    unsigned int Reset : 1;
    unsigned int BoostPressed : 1;
    unsigned int BoostHeld : 1;
    int CruiseTurn : 6;
    int RailBalance : 6;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state. Size 0x10 on the PS2 (without cRider).
class cBumpControl : virtual public cRider {
public:
    void update(const tBumpCmd& cmd);
    void gainFocus(eControlState prev) {} // empty on the PS2: no out-of-line copy
    void loseFocus(eControlState next) {} // empty on the PS2: no out-of-line copy
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_BUMPCONTROL_H */
