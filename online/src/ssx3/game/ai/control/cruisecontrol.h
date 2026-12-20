// Copied from SSX 3 (the decomp's src/ai/control/cruisecontrol.h).
#ifndef AI_CONTROL_CRUISECONTROL_H
#define AI_CONTROL_CRUISECONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

struct tCruiseCmd;

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state. Size 0x10 on the PS2 (without cRider).
class cCruiseControl : virtual public cRider {
public:
    void update(const tCruiseCmd& cmd);
    void gainFocus(eControlState prev);
    void loseFocus(eControlState next);
    bool checkAirMotion(); // see docs/unnamed_symbols.md

    // On the PS2 the cRider pointer comes first (gainFocus loads it from 0x0); the PSP's cCruiseControlState
    // isn't a base here. What follows isn't mapped yet.
    /* 0x04 */ char Unknown04[0xC];
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_CRUISECONTROL_H */
