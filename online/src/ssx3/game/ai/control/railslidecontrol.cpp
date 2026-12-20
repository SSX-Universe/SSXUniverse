// Copied from SSX 3 (the decomp's src/ai/control/railslidecontrol.cpp).
#include "common.h"
#include "outside.h"
#include "ai/control/railslidecontrol.h"
#include "animation/animsequencer.h"
#include "ai/riderhandler.h"
#include "ai/rideranim.h"
#include "ai/ridermetrix.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

void cRailslideControl::gainFocus(eControlState prev)
{
    RSpinAngle = 0.0f;
    JumpHeldSec = 0.0f;
    PrevGrindHeld = -1;
    cRider* rider = this;
    rider->AnimLean.Rate = 4.0f * TICK_DT;
    rider->AnimLean.Terminus = 0.0f;
}

void cRailslideControl::update(const tRailslideCmd& cmd)
{
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (checkAirMotion(cmd)) {
        return;
    }
    if (checkForPrewind(cmd.JumpHeld, cmd.JumpPressed)) {
        return;
    }
    if (checkForUberGrind(cmd.UberGrindID)) {
        return;
    }
    setupBoostWarp(cmd.BoostHeld, cmd.BoostPressed);
    setupRailBalance(cmd.getRailBalance());
    setupCrouchBrake(0.0f, 0.0f);
    checkForReaction();
    checkForProximityAction();

    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_RailSpin) {
        // Mid spin: only a finished spin can be followed by another.
        if (!RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(0)) {
            return;
        }
        if (checkForBoardPress(cmd.getBoardPress())) {
            return;
        }
        float spin = cmd.getRailSpin();
        if (spin != 0.0f) {
            chooseRailSpin(spin < 0.0f);
        }
        return;
    }

    if (checkForBoardPress(cmd.getBoardPress())) {
        return;
    }
    float spin = cmd.getRailSpin();
    if (cmd.getBoardPress() != 0.0f && spin == 0.0f) {
        spin = cmd.getBoardPress();
    }
    if (spin != 0.0f) {
        AnimRailBalance.RateSlide(0.0f, 4.0f * TICK_DT);
        chooseRailSpin(spin < 0.0f);
        return;
    }
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Land) {
        AnimRailBalance.RateSlide(0.0f, 4.0f * TICK_DT);
        return;
    }
    AnimRailBalance.RateSlide(bracket(-1.0f, RiderHandler->RailOffCenter * 1.2f, 1.0f), 4.0f * TICK_DT);
    tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID anim;
    if (RailslideMode == kRSM_BS) {
        anim = kAID_RSBSBalance;
    } else if (RailslideMode == kRSM_FS) {
        anim = kAID_RSFSBalance;
    } else {
        anim = kAID_RSBalance;
    }
    if (current != anim) {
        RiderAnim->play(anim, false, -1.0f);
    }
}

void cRailslideControl::loseFocus(eControlState next)
{
    cRider* rider = this;
    rider->AnimRailBalance.Terminus = 0.0f;
    rider->AnimRailBalance.Rate = 4.0f * TICK_DT;
}

// A quarter turn on the rail: each stance moves to the next one around (riding, front side, fakie, back side),
// facing the board's new heading. Turning into or out of fakie flips the animation and the balance.
void cRailslideControl::chooseRailSpin(bool unknown)
{
    if (unknown) {
        RSpinAngle -= deg2rad(90.0f);
        switch (RailslideMode) {
        case kRSM_Riding:
            RiderAnim->setHeadingOffset(-EA::Math::kPi / 2.0f);
            RiderAnim->play(kAID_RSReg2FS, false, -1.0f);
            RailslideMode = kRSM_FS;
            break;
        case kRSM_Fakie:
            IsRidingFakie = false;
            RiderAnim->setIsFlipped(false);
            AnimRailBalance.Value = -AnimRailBalance.Value;
            AnimRailBalance.Terminus = -AnimRailBalance.Terminus;
            RiderAnim->setHeadingOffset(EA::Math::kPi / 2.0f);
            RiderAnim->play(kAID_RSFakie2BS, false, -1.0f);
            RailslideMode = kRSM_BS;
            break;
        case kRSM_FS:
            IsRidingFakie = true;
            RiderAnim->setIsFlipped(true);
            AnimRailBalance.Value = -AnimRailBalance.Value;
            AnimRailBalance.Terminus = -AnimRailBalance.Terminus;
            RiderAnim->setHeadingOffset(EA::Math::kPi);
            RiderAnim->play(kAID_RSFS2Reg, false, -1.0f);
            RailslideMode = kRSM_Fakie;
            break;
        case kRSM_BS:
            RiderAnim->setHeadingOffset(0.0f);
            RiderAnim->play(kAID_RSBS2Reg, false, -1.0f);
            RailslideMode = kRSM_Riding;
            break;
        }
    } else {
        RSpinAngle += deg2rad(90.0f);
        switch (RailslideMode) {
        case kRSM_Riding:
            RiderAnim->setHeadingOffset(EA::Math::kPi / 2.0f);
            RiderAnim->play(kAID_RSReg2BS, false, -1.0f);
            RailslideMode = kRSM_BS;
            break;
        case kRSM_Fakie:
            IsRidingFakie = false;
            RiderAnim->setIsFlipped(false);
            AnimRailBalance.Value = -AnimRailBalance.Value;
            AnimRailBalance.Terminus = -AnimRailBalance.Terminus;
            RiderAnim->setHeadingOffset(-EA::Math::kPi / 2.0f);
            RiderAnim->play(kAID_RSFakie2FS, false, -1.0f);
            RailslideMode = kRSM_FS;
            break;
        case kRSM_FS:
            RiderAnim->setHeadingOffset(0.0f);
            RiderAnim->play(kAID_RSFS2Reg, false, -1.0f);
            RailslideMode = kRSM_Riding;
            break;
        case kRSM_BS:
            IsRidingFakie = true;
            RiderAnim->setIsFlipped(true);
            AnimRailBalance.Value = -AnimRailBalance.Value;
            AnimRailBalance.Terminus = -AnimRailBalance.Terminus;
            RiderAnim->setHeadingOffset(EA::Math::kPi);
            RiderAnim->play(kAID_RSBS2Reg, false, -1.0f);
            RailslideMode = kRSM_Fakie;
            break;
        }
    }
    flagEventBoostPowerUp(RiderMetrix->evRailSpin(RSpinAngle, RailslideMode), 1);
    verifyRailslideModeDEBUG();
}

bool cRailslideControl::checkForUberGrind(int grind)
{
    if (grind != -1) {
        if (UberStateSec > 0.0f && isUberRailAllowed()) {
            RiderHandler->setCurrentGrind(grind);
            setControlState(CS_UberGrind);
            return true;
        }
        if (grind != PrevGrindHeld) {
            cAudioInterface::bxAudio()->UberRailDeny(this);
        }
    }
    PrevGrindHeld = grind;
    return false;
}

void cRailslideControl::playGainFocusAnim(bool isFirst)
{
    if (RailslideMode == kRSM_BS) {
        if (isFirst) {
            RiderAnim->play(kAID_RSBSLandNormal, false, -1.0f);
        } else {
            RiderAnim->play(kAID_RSBSBalance, false, -1.0f);
        }
    } else if (RailslideMode == kRSM_FS) {
        if (isFirst) {
            RiderAnim->play(kAID_RSFSLandNormal, false, -1.0f);
        } else {
            RiderAnim->play(kAID_RSFSBalance, false, -1.0f);
        }
    } else {
        if (isFirst) {
            RiderAnim->play(kAID_RSLandNormal, false, -1.0f);
        } else {
            RiderAnim->play(kAID_RSBalance, false, -1.0f);
        }
    }
}

bool cRailslideControl::checkAirMotion(const tRailslideCmd& cmd)
{
    if (getMotionState() == MS_Air) {
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_RailSpin &&
            !RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(0)) {
            return false;
        }
        undoRailslideModeOrientation();
        if (cmd.getRailSpin() != 0.0f) {
            setControlState(CS_Spin);
        } else {
            setControlState(CS_NaturalAir);
        }
        return true;
    }
    return false;
}

} // namespace ssx::online::ssx3::game
