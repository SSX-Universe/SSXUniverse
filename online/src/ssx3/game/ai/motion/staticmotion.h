// Copied from SSX 3 (the decomp's src/ai/motion/staticmotion.h).
#ifndef AI_MOTION_STATICMOTION_H
#define AI_MOTION_STATICMOTION_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

// The rider motion used while the rider is held still. No state of its own; size 0x10 on the PS2 (without cRider).
class cStaticMotion : virtual public cRider {
public:
    void gainFocus(eMotionState prev) {} // empty on the PS2: no out-of-line copy
    void loseFocus(eMotionState next) {} // empty on the PS2: no out-of-line copy
    void step();
    void resolve();
};

} // namespace ssx::online::ssx3::game

#endif /* AI_MOTION_STATICMOTION_H */
