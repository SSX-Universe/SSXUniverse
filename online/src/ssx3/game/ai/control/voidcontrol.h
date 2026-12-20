// Copied from SSX 3 (the decomp's src/ai/control/voidcontrol.h).
#ifndef AI_CONTROL_VOIDCONTROL_H
#define AI_CONTROL_VOIDCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

struct tVoidCmd;

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state. Size 0x10 on the PS2 (without cRider).
class cVoidControl : virtual public cRider {
public:
    void update(const tVoidCmd& cmd) {} // empty on the PS2: no out-of-line copy
    void gainFocus(eControlState prev) {} // empty on the PS2: no out-of-line copy
    void loseFocus(eControlState next) {} // empty on the PS2: no out-of-line copy
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_VOIDCONTROL_H */
