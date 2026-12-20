// Copied from SSX 3 (the decomp's src/ai/control/cruisecontrol.cpp).
#include "common.h"
#include "replay/replaycache.h"
#include "ai/control/cruisecontrol.h"
#include "ai/rideranim.h"
#include "animation/animsequencer.h"
#include "outside.h"
#include "path/pathsys.h"
#include "bx/bxutil.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// How fast the animation sliders follow their targets (PSP name: cCruiseControl::kAnimSliderFollowRate).
#define kAnimSliderFollowRate tickStep(1.0f / 30.0f)

void cCruiseControl::gainFocus(eControlState prev)
{
    ProximityActionDelay = 0.0f;
    JumpHeldSec = 0.0f;
}

// Riding on the ground: hands over to the other controls when the commands or the surroundings call for it,
// applies the lean, crouch and brake, and picks the cruise animation for the speed, surface and stance.
void cCruiseControl::update(const tCruiseCmd& cmd)
{
    float desTurn = cmd.getCruiseTurn();
    float desCrouch = cmd.getCruiseCrouch();
    float desBrake = cmd.getCruiseBrake();
    if (Velocity * SlipDir < 0.0f) {
        desBrake = 0.0f;
    }
    if (checkForFinishLine()) {
        return;
    }
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (checkAirMotion()) {
        return;
    }
    if (cmd.Handplant) {
        if (checkHandplantCollisions(desCrouch > 0.5f)) {
            return;
        }
        desTurn = bracket(-0.5f, desTurn, 0.5f);
        desCrouch = 1.0f;
        desBrake = 0.0f;
    } else {
        if (checkRailBoardCollisions()) {
            return;
        }
    }
    if (checkForPrewind(cmd.JumpHeld, cmd.JumpPressed)) {
        return;
    }
    if (cmd.JumpHeld) {
        desCrouch = 1.0f;
        desBrake = 0.0f;
    }
    if (checkForBoardPress(cmd.getBoardPress())) {
        return;
    }
    if (checkForPunch(cmd.AttackLeft, cmd.AttackRight)) {
        desTurn = bracket(-0.5f, desTurn, 0.5f);
    }
    setupBoostWarp(cmd.BoostHeld, cmd.BoostPressed);
    setupLean(desTurn);
    setupCrouchBrake(desCrouch, desBrake);
    checkForReaction();
    checkForProximityAction();

    tAIAnimID curID = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID desID = curID;
    if (curID == kAID_GetGoing) {
        AnimLean.RateSlide(0.0f, kAnimSliderFollowRate);
        Brake.RateSlide(0.0f, kAnimSliderFollowRate);
        Crouch.RateSlide(0.0f, kAnimSliderFollowRate);
    } else if (curID == kAID_ChangeFakie || (SpinAngVel == 0.0f && isChangeFakieGround())) {
        desID = kAID_ChangeFakie;
        AnimLean.RateSlide(0.0f, kAnimSliderFollowRate);
        Brake.RateSlide(0.0f, kAnimSliderFollowRate);
    } else if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Land) {
        AnimLean.RateSlide(0.0f, kAnimSliderFollowRate);
    } else if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Bobble) {
        AnimLean.RateSlide(Lean.Value, kAnimSliderFollowRate);
        Brake.RateSlide(0.0f, kAnimSliderFollowRate);
    } else {
        float speed = ~Velocity;
        if (Brake.Value == 0.0f) {
            AnimLean.RateSlide(Lean.Value, kAnimSliderFollowRate);
            if (speed < kph2cps(30.0f) && (desCrouch > 0.0f || EA::Math::fAbs(desTurn) > 0.2f)) {
                desID = kAID_GetGoing;
            } else if (SurfaceType == eST_Ice_Surface) {
                if (Crouch.Value <= (1.0f - EA::Math::fAbs(Lean.Value)) * 0.5f) {
                    desID = kAID_CruiseIce;
                } else if (BoostWarp > 0.0f && EA::Math::fAbs(Lean.Value) < 0.3f) {
                    desID = kAID_CruiseFast;
                } else {
                    desID = kAID_CruiseCrouchIce;
                }
            } else if (EA::Math::fAbs(AnimLean.Value) > 0.6f && EA::Math::fAbs(DigDir.z) > 0.7f && (_AIrand() & 1) == 0) {
                float lean = AnimLean.Value;
                if (IsRidingFakie) {
                    lean = -lean;
                }
                if (lean < 0.0f) {
                    desID = kAID_CruiseBobbleHS;
                } else {
                    desID = kAID_CruiseBobbleTS;
                }
            } else if (Crouch.Value <= (1.0f - EA::Math::fAbs(Lean.Value)) * 0.5f) {
                desID = kAID_CruiseFwd;
            } else if (BoostWarp > 0.0f) {
                desID = kAID_CruiseFast;
            } else if (speed < kph2cps(60.0f) || (SurfaceType >= eST_Snow_Powder && SurfaceType <= eST_Snow_DeepPowder)) {
                desID = kAID_CruiseCrouchSlow;
            } else {
                desID = kAID_CruiseCrouch;
            }
        } else {
            AnimLean.RateSlide(0.0f, kAnimSliderFollowRate);
            float stopThreshSpeed;
            if (curID == kAID_CruiseBrakeStopTS || curID == kAID_CruiseBrakeStopHS) {
                stopThreshSpeed = kph2cps(35.0f);
            } else {
                stopThreshSpeed = kph2cps(25.0f);
            }
            if (stopThreshSpeed < speed || EA::Math::fAbs(Brake.Value) < 0.8f) {
                desID = kAID_CruiseBrake;
            } else if (Brake.Value > 0.0f) {
                desID = IsRidingFakie ? kAID_CruiseBrakeStopTS : kAID_CruiseBrakeStopHS;
            } else {
                desID = IsRidingFakie ? kAID_CruiseBrakeStopHS : kAID_CruiseBrakeStopTS;
            }
        }
    }
    if (desID != curID) {
        RiderAnim->play(desID, false, -1.0f);
    }
}

void cCruiseControl::loseFocus(eControlState next)
{
    if (next != CS_NaturalAir) {
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Block ||
            RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch) {
            RiderAnim->blendOutAll(kSEQR_GraftCycle, 0.1f);
            RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(1.0f);
        }
    }
}

bool cCruiseControl::checkAirMotion()
{
    if (getMotionState() == MS_Air) {
        setControlState(CS_NaturalAir);
        return true;
    }
    return false;
}

} // namespace ssx::online::ssx3::game
