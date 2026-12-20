// Copied from SSX 3 (the decomp's src/ai/control/naturalaircontrol.cpp).
#include "common.h"
#include "outside.h"
#include "eamath.h"
#include "ai/control/naturalaircontrol.h"
#include "ai/rideranim.h"
#include "animation/animsequencer.h"

namespace ssx::online::ssx3::game {

// Remembers how far and which way the stick was held on take-off, and eases the prewind away.
void cNaturalAirControl::gainFocus(eControlState prev)
{
    float lean = EA::Math::fAbs(Lean.Value);
    LimitMag = lean < Crouch.Value ? Crouch.Value : lean;
    LimitAng = EA::Math::fATan2(Crouch.Value, Lean.Value);
    IsPunchHeld = true;
    IsGrabHeld = true;
    InitGrabHeld = -1;
    PrewindSpin.RateSlide(0.0f, TICK_DT * 2.0f);
    PrewindFlip.RateSlide(0.0f, TICK_DT * 2.0f);
}

// How fast the lean, crouch and brake follow the stick in natural air (PSP names): three sixtieths, which
// rounds one bit above 0.05f.
#define kNaturalAirLeanRate (3.0f * TICK_DT)
#define kNaturalAirCrouchRate (3.0f * TICK_DT)
#define kNaturalAirBrakeRate (3.0f * TICK_DT)

// In the air with no trick going: leans and crouches with the stick while it stays near where it was when the
// air began (within 90 degrees and not let go), and moves on to the spin control once everything is level.
void cNaturalAirControl::update(const tNaturalAirCmd& cmd)
{
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (IsPunchHeld) {
        IsPunchHeld = cmd.AttackLeft || cmd.AttackRight;
        if (checkForPunch(cmd.AttackLeft, cmd.AttackRight)) {
            return;
        }
    } else {
        checkForPunch(false, false);
    }
    float desTurn = cmd.getCruiseTurn();
    float desCrouch = cmd.getCruiseCrouch();
    if (cmd.Handplant) {
        if (checkHandplantCollisions(desCrouch > 0.5f)) {
            return;
        }
        desCrouch = 1.0f;
    }
    if (checkRailBoardCollisions()) {
        return;
    }
    setupBoostWarp(false, false);
    if (IsGrabHeld && InitGrabHeld == -1) {
        InitGrabHeld = cmd.GrabID;
    }
    if (cmd.GrabID != InitGrabHeld || cmd.GrabID == -1) {
        IsGrabHeld = false;
    }
    if (!IsGrabHeld && InitGrabHeld != -1) {
        LimitMag = -1.0f;
    }
    float desMag = desCrouch <= EA::Math::fAbs(desTurn) ? EA::Math::fAbs(desTurn) : desCrouch;
    float desAng = EA::Math::fATan2(desCrouch, desTurn);
    if (LimitMag < 0.0f || desMag <= (ps2_max((LimitMag - 0.5f), 0.0f)) ||
        EA::Math::fAbs(minradian(desAng - LimitAng)) > deg2rad(90.0f)) {
        desTurn = 0.0f;
        desCrouch = 0.0f;
        LimitMag = -1.0f;
    }
    Lean.RateSlide(desTurn, kNaturalAirLeanRate);
    AnimLean.RateSlide(Lean.Value, kNaturalAirLeanRate);
    Crouch.RateSlide(desCrouch, kNaturalAirCrouchRate);
    Brake.RateSlide(0.0f, kNaturalAirBrakeRate);
    tAIAnimID curID = RiderAnim->getCurrentAnimID(kSEQR_Body);
    if (Crouch.Value == 0.0f && Brake.Value == 0.0f && Lean.Value == 0.0f && !IsGrabHeld) {
        if (curID != kAID_AirCycle && RiderAnim->getCurrentAnimCategory(kSEQR_Body) != kANCAT_IntoAir) {
            RiderAnim->play(kAID_AirCycle, false, -1.0f);
        }
        setControlState(CS_Spin);
    } else if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) != kANCAT_IntoAir) {
        tAIAnimID desID = kAID_CruiseAirCrouch;
        if (Crouch.Value <= (1.0f - EA::Math::fAbs(Lean.Value)) * 0.5f) {
            desID = kAID_CruiseAirFwd;
        }
        if (desID != curID) {
            RiderAnim->play(desID, false, -1.0f);
        }
    }
}

void cNaturalAirControl::loseFocus(eControlState next)
{
    if (next != CS_Cruise) {
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Block ||
            RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch) {
            RiderAnim->blendOutAll(kSEQR_GraftCycle, 0.1f);
            RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(1.0f);
        }
    }
}

} // namespace ssx::online::ssx3::game
