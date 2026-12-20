// Copied from SSX 3 (the decomp's src/ai/control/railslidecontrol.h).
#ifndef AI_CONTROL_RAILSLIDECONTROL_H
#define AI_CONTROL_RAILSLIDECONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// Not mapped yet; sized so that cRailslideControl is 0x10 bytes on the PS2.
// A rail slide command from the controller (PSP names).
struct tRailslideCmd {
    float getRailBalance() const { return RailBalance * (1.0f / 31.0f); }
    float getRailSpin() const { return RailSpin * (1.0f / 31.0f); }
    float getBoardPress() const { return BoardPress * (1.0f / 31.0f); }

    /* 0x0 */ unsigned int Count : 12;
    /* 0x0 */ unsigned int Reset : 1;
    /* 0x0 */ unsigned int JumpPressed : 1;
    /* 0x0 */ unsigned int JumpHeld : 1;
    /* 0x0 */ unsigned int BoostPressed : 1;
    /* 0x0 */ unsigned int BoostHeld : 1;
    /* 0x0 */ int UberGrindID : 8;
    /* 0x0 */ int RailBalance : 6;
    /* 0x4 */ int RailSpin : 6;
    /* 0x4 */ int BoardPress : 6;
};

class cRailslideControlState {
public:
    /* 0x00 */ float RSpinAngle;
    /* 0x04 */ int PrevGrindHeld;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state. Size 0x10 on the PS2 (without cRider).
class cRailslideControl : public cRailslideControlState, virtual public cRider {
public:
    void update(const tRailslideCmd& cmd);
    void gainFocus(eControlState prev);
    void loseFocus(eControlState next);
    void chooseRailSpin(bool unknown);
    bool checkForUberGrind(int grind);
    bool checkAirMotion(const tRailslideCmd& cmd);
    void playGainFocusAnim(bool isFirst);
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_RAILSLIDECONTROL_H */
