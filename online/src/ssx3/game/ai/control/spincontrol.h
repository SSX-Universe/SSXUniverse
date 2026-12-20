// Copied from SSX 3 (the decomp's src/ai/control/spincontrol.h).
#ifndef AI_CONTROL_SPINCONTROL_H
#define AI_CONTROL_SPINCONTROL_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

struct tPose;
class cReplayFramePtr;

// The in-air trick command (PSP layout).
struct tSpinCmd {
    /* 0x0 */ unsigned int Count : 12;
    /* 0x0 */ unsigned int Reset : 1;
    /* 0x0 */ unsigned int Handplant : 1;
    /* 0x0 */ unsigned int Tweak : 1;
    /* 0x0 */ unsigned int LateSpin : 1;
    /* 0x0 */ int GrabID : 8;
    /* 0x0 */ int SpinAdjust : 6;
    /* 0x4 */ int FlipAdjust : 6;
    /* 0x4 */ int AirAdjRotFB : 6;
    /* 0x4 */ int AirAdjRotLR : 6;
    /* 0x4 */ int BoardPress : 2;

    // The stick values, -1 to 1 (PSP inlines).
    void setSpinAdjust(float value) { SpinAdjust = static_cast<int>(value * 31.0f); }
    void setFlipAdjust(float value) { FlipAdjust = static_cast<int>(value * 31.0f); }
    void setAirAdjRotLR(float value) { AirAdjRotLR = static_cast<int>(value * 31.0f); }
};

// The spin control tuning (PSP names; the PS2 sets them in a static initialiser).
extern float kSpinOutOfAng;
extern float kIntoSpinAbortAng;
extern const float kMaxAdjSpinAng; // read as unchanging: retail hoists the loads
extern const float kMaxAdjFlipAng;
extern float kMaxPressFlipAng;
extern float kSpinNoDecayThresh;
extern float kFlipNoDecayThresh;
extern float kAirAdjFwdMaxAng;

// The spin control's saved state (PSP names). The PS2 has no CurrentUberVar (PSP 0x0C): gainFocus sets
// CurrentGrab to -1 at 0x08 and MaxSpinAngVel/MaxFlipAngVel at 0x38/0x3C. Size 0x58.
class cSpinControlState {
public:
    // PSP names.
    enum eAirAdjState {
        kAS_AirAdj = 0,
        kAS_Spin = 1,
        kAS_LateSpin = 2,
        kAS_None = 3,
    };

    // PSP names.
    enum eSpinState {
        kSS_Into = 0,
        kSS_Cycle = 1,
        kSS_OutOf = 2,
        kSS_None = 3,
    };

    // Where the current grab is (PSP names).
    enum eGrabState {
        kGS_Start = 0,
        kGS_Locked = 1,
        kGS_Hold = 2,
        kGS_TweakLocked = 3,
        kGS_TweakHold = 4,
        kGS_Over = 5,
    };

    /* 0x00 */ int AirAdjState; // eAirAdjState in the PSP build
    /* 0x04 */ int GrabState; // eGrabState in the PSP build
    /* 0x08 */ int CurrentGrab;
    /* 0x0C */ int SpinState; // eSpinState in the PSP build
    /* 0x10 */ float DesFlip;
    /* 0x14 */ float DesSpin;
    /* 0x18 */ float CurFlip;
    /* 0x1C */ float CurSpin;
    /* 0x20 */ float TrickSpin;
    /* 0x24 */ float TrickFlip;
    /* 0x28 */ float AirAdjSpin;
    /* 0x2C */ float AirAdjFlip;
    /* 0x30 */ float TotalSpinAng;
    /* 0x34 */ float TotalFlipAng;
    /* 0x38 */ float MaxSpinAngVel;
    /* 0x3C */ float MaxFlipAngVel;
    /* 0x40 */ float FlipAxisWeight;
    /* 0x44 */ bool IsPartialLateSpin;
    /* 0x48 */ float DesSpinInputSec;
    /* 0x4C */ float DesFlipInputSec;
    /* 0x50 */ float FlipSpinInputAng; // kNoInputAng (1e30) when there is no input
    /* 0x54 */ float NullFlipSpinInputSec;
};

// One of cRiderHandler's control states (PSP name). Like every motion and control class it derives from cRider
// virtually; its pointer to the shared cRider comes after its own state (0x58). Size 0x60 on the PS2 (without cRider).
class cSpinControl : public cSpinControlState, virtual public cRider {
public:
    void update(const tSpinCmd& cmd);
    void gainFocus(eControlState prev);
    void loseFocus(eControlState next);
    void applyFlipSpinAngle(tPose& pose);
    float calcFlipAxisWeight() const;
    bool isGrabPlaying(int grab, bool unknown);
    void predictSpinSec(float& unknown1, float& unknown2); // two times, through references
    void predictFlipSec(float& unknown1, float& unknown2);
    void initDesSpin(float flipInput, float spinInput);
    bool checkChangeFakieAir();
    bool isGrabHeld() const;
    bool isTweakHeld() const;
    bool isUberHeld() const;
    float getFlipSpinAng(bool& noInput) const;
    float getFlipSpinInputAng(bool& noInput) const;
    float getInvertScale() const;
    float getOffAxisScale() const;
};

} // namespace ssx::online::ssx3::game

#endif /* AI_CONTROL_SPINCONTROL_H */
