// Copied from SSX 3 (the decomp's src/ai/control/prewindcontrol.h).
#ifndef AI_CONTROL_PREWINDCONTROL_H
#define AI_CONTROL_PREWINDCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"
#include "ai/rideranim.h"

namespace ssx::online::ssx3::game {

// The prewind command (PSP layout).
struct tPrewindCmd {
    /* 0x0 */ unsigned int Count : 12;
    /* 0x0 */ unsigned int Reset : 1;
    /* 0x0 */ unsigned int JumpHeld : 1;
    /* 0x0 */ unsigned int BoostHeld : 1;
    /* 0x0 */ int PrewindSpin : 6;
    /* 0x0 */ int PrewindFlip : 6;
    /* 0x4 */ int PrewindTurn : 6;
    /* 0x4 */ int RailBalance : 6;

    // The stick values, -1 to 1 (PSP inlines).
    void setPrewindSpin(float value) { PrewindSpin = static_cast<int>(value * 31.0f); }
    void setPrewindFlip(float value) { PrewindFlip = static_cast<int>(value * 31.0f); }
    void setPrewindTurn(float value) { PrewindTurn = static_cast<int>(value * 31.0f); }
    float getPrewindSpin() const { return PrewindSpin * (1.0f / 31.0f); }
    float getPrewindFlip() const { return PrewindFlip * (1.0f / 31.0f); }
    float getPrewindTurn() const { return PrewindTurn * (1.0f / 31.0f); }
    float getRailBalance() const { return RailBalance * (1.0f / 31.0f); }
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state. Size 0x10 on the PS2 (without cRider).
class cPrewindControl : virtual public cRider {
public:
    void update(const tPrewindCmd& cmd);
    void gainFocus(eControlState prev);
    // Picks the prewind animation from the table (the PSP setupPrewind takes no argument).
    void setupPrewind(const tAIAnimID* animTable);
    void loseFocus(eControlState next);
    float getFlipSpinInputAng(bool& noInput) const;
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_PREWINDCONTROL_H */
