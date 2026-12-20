// Copied from SSX 3 (the decomp's src/ai/control/boardpresscontrol.h).
#ifndef AI_CONTROL_BOARDPRESSCONTROL_H
#define AI_CONTROL_BOARDPRESSCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"
#include "ai/rideranim.h"

namespace ssx::online::ssx3::game {

// A board press command from the controller (PSP names).
struct tBoardPressCmd {
    /* 0x0 */ unsigned int Count : 12;
    /* 0x0 */ unsigned int Reset : 1;
    /* 0x0 */ unsigned int BoostPressed : 1;
    /* 0x0 */ unsigned int BoostHeld : 1;
    /* 0x0 */ unsigned int JumpHeld : 1;
    /* 0x0 */ unsigned int JumpPressed : 1;
    /* 0x0 */ unsigned int OllieHeld : 1;
    /* 0x0 */ int CruiseTurn : 6;
    /* 0x0 */ int RailBalance : 6;
    /* 0x4 */ int BoardPress : 6;
    /* 0x4 */ int BoardPivot : 6;

    // The stick values, -1 to 1.
    float getBoardPress() const { return BoardPress * (1.0f / 31.0f); }
    float getBoardPivot() const { return BoardPivot * (1.0f / 31.0f); }
    float getCruiseTurn() const { return CruiseTurn * (1.0f / 31.0f); }
    float getRailBalance() const { return RailBalance * (1.0f / 31.0f); }
    void setCruiseTurn(float value) { CruiseTurn = static_cast<int>(value * 31.0f); }
    void setRailBalance(float value) { RailBalance = static_cast<int>(value * 31.0f); }
    void setBoardPress(float value) { BoardPress = static_cast<int>(value * 31.0f); }
};

class cReplayFramePtr;

// Not mapped yet; sized so that cBoardPressControl is 0x20 bytes on the PS2.
class cBoardPressControlState {
public:
    // PSP names.
    enum eBoardPressState {
        kBP_Into = 0,
        kBP_Balance = 1,
        kBP_IntoAir = 2,
        kBP_Exit = 3,
    };

    /* 0x00 */ int State; // eBoardPressState
    /* 0x04 */ float BalanceSec;
    /* 0x08 */ float OffBalanceSec;
    /* 0x0C */ float PressTimer;
    /* 0x10 */ bool IsOllieHeld;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state. Size 0x20 on the PS2 (without cRider).
class cBoardPressControl : public cBoardPressControlState, virtual public cRider {
public:
    void gainFocus(eControlState prev);
    void loseFocus(eControlState next);
    void update(const tBoardPressCmd& cmd);
    void changeFakieBoardPress();
    bool checkAirMotion();
    void handleIntoState(const tBoardPressCmd& cmd);
    void handleBalanceState(const tBoardPressCmd& cmd);
    void handleIntoAirState(const tBoardPressCmd& cmd);
    void handleExitState(const tBoardPressCmd& cmd);
    bool checkForFakie();
    bool checkForOllie(const tBoardPressCmd& cmd);
    bool checkForPivot(const tBoardPressCmd& cmd);
    bool checkForWipeout(const tBoardPressCmd& cmd);
    bool checkForExit(const tBoardPressCmd& cmd);
    void forceExit();
    void autoCompletePivot();
    void blendOutOfPivot();
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_BOARDPRESSCONTROL_H */
