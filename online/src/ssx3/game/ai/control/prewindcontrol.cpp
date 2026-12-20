// Copied from SSX 3 (the decomp's src/ai/control/prewindcontrol.cpp).
#include "common.h"
#include "eamath.h"
#include "ai/control/prewindcontrol.h"
#include "outside.h"
#include "confman/cmphysics.h"

namespace ssx::online::ssx3::game {

// The prewind clips setupPrewind picks from (PSP names and shape, tAIAnimID[9][5]): a row for the centred stick
// and one for each of eight directions, a clip per rail slide mode in each row.
tAIAnimID kAnimPrewindTable[9][kRSM_Num] = {
    { kAID_PrewindJump, kAID_PrewindJump, kAID_PrewindJump, kAID_RSFSPrewindJump, kAID_RSBSPrewindJump },
    { kAID_PrewindSpinFS, kAID_RSPrewindSpinFS, kAID_RSPrewindSpinFS, kAID_RSFSPrewindSpinFS, kAID_RSBSPrewindSpinFS },
    { kAID_PrewindRodeoFS, kAID_PrewindRodeoFS, kAID_PrewindRodeoFS, kAID_RSFSPrewindSpinFS, kAID_RSBSPrewindSpinFS },
    { kAID_PrewindFlipBwd, kAID_RSPrewindFlipBwd, kAID_RSPrewindFlipBwd, kAID_RSFSPrewindFlipBwd, kAID_RSBSPrewindFlipFwd },
    { kAID_PrewindRodeoBS, kAID_PrewindRodeoBS, kAID_PrewindRodeoBS, kAID_RSFSPrewindSpinBS, kAID_RSBSPrewindSpinBS },
    { kAID_PrewindMistyFS, kAID_PrewindMistyFS, kAID_PrewindMistyFS, kAID_RSFSPrewindSpinFS, kAID_RSBSPrewindSpinFS },
    { kAID_PrewindFlipFwd, kAID_RSPrewindFlipFwd, kAID_RSPrewindFlipFwd, kAID_RSFSPrewindFlipFwd, kAID_RSBSPrewindFlipBwd },
    { kAID_PrewindMistyBS, kAID_PrewindMistyBS, kAID_PrewindMistyBS, kAID_RSFSPrewindSpinBS, kAID_RSBSPrewindSpinBS },
    { kAID_PrewindSpinBS, kAID_RSPrewindSpinBS, kAID_RSPrewindSpinBS, kAID_RSFSPrewindSpinBS, kAID_RSBSPrewindSpinBS },
};
// The clips for the jump off the prewind, in the same layout.
tAIAnimID kAnimIntoAirTable[9][kRSM_Num] = {
    { kAID_IntoAir, kAID_IntoAir, kAID_IntoAir, kAID_RSFSIntoAir, kAID_RSBSIntoAir },
    { kAID_IntoSpinFS, kAID_IntoSpinFS, kAID_IntoSpinFS, kAID_RSFSIntoSpinFS, kAID_RSBSIntoSpinFS },
    { kAID_IntoRodeoFS, kAID_IntoRodeoFS, kAID_IntoRodeoFS, kAID_RSFSIntoSpinFS, kAID_RSBSIntoSpinFS },
    { kAID_IntoFlipBwd, kAID_IntoFlipBwd, kAID_IntoFlipBwd, kAID_RSFSIntoFlipBwd, kAID_RSBSIntoFlipFwd },
    { kAID_IntoRodeoBS, kAID_IntoRodeoBS, kAID_IntoRodeoBS, kAID_RSFSIntoSpinBS, kAID_RSBSIntoSpinBS },
    { kAID_IntoMistyFS, kAID_IntoMistyFS, kAID_IntoMistyFS, kAID_RSFSIntoSpinFS, kAID_RSBSIntoSpinFS },
    { kAID_IntoFlipFwd, kAID_IntoFlipFwd, kAID_IntoFlipFwd, kAID_RSFSIntoFlipFwd, kAID_RSBSIntoFlipBwd },
    { kAID_IntoMistyBS, kAID_IntoMistyBS, kAID_IntoMistyBS, kAID_RSFSIntoSpinBS, kAID_RSBSIntoSpinBS },
    { kAID_IntoSpinBS, kAID_IntoSpinBS, kAID_IntoSpinBS, kAID_RSFSIntoSpinBS, kAID_RSBSIntoSpinBS },
};

void cPrewindControl::gainFocus(eControlState prev)
{
    cRider* rider = this;
    rider->AnimLean.Terminus = 0.0f;
    rider->AnimLean.Rate = tickStep(1.0f / 30.0f);
    setupPrewind(kAnimPrewindTable[0]);
}

void cPrewindControl::loseFocus(eControlState next)
{
}

// Winds up for a spin while jump is held, following the stick, and launches into the air when it is let go.
void cPrewindControl::update(const tPrewindCmd& cmd)
{
    if (checkForFinishLine()) {
        return;
    }
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (checkRailBoardCollisions()) {
        return;
    }
    if (!cmd.JumpHeld) {
        snapAxisIncrement(PrewindFlip.Value, PrewindSpin.Value, deg2rad(45.0f), 0.2f);
        if (RailslideMode == kRSM_FS || RailslideMode == kRSM_BS) {
            RiderAnim->setHeadingOffset(0.0f);
        }
        setupPrewind(kAnimIntoAirTable[0]);
        RailslideMode = kRSM_None;
        verifyRailslideModeDEBUG();
        if (getMotionState() != MS_Air) {
            applyJumpPop(Crouch.Value);
            setMotionState(MS_Air);
            gSSXAudio->Lift(this);
        }
        setupLean(0.0f);
        setupCrouchBrake(0.0f, 0.0f);
        setControlState(CS_Spin);
        return;
    }
    setupBoostWarp(cmd.BoostHeld, false);
    setupCrouchBrake(1.0f, 0.0f);
    float turn = bracket(-0.5f, cmd.getPrewindTurn(), 0.5f);
    float balance = bracket(-0.5f, cmd.getRailBalance(), 0.5f);
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Land) {
        if (RailslideMode == kRSM_None) {
            setupLean(turn);
        } else {
            setupRailBalance(balance);
        }
        PrewindSpin.RateSlide(0.0f, tickStep(0.0833337903f));
        PrewindFlip.RateSlide(0.0f, tickStep(0.0833337903f));
        return;
    }
    if (RiderAnim->getCurrentAnimID(kSEQR_Body) == kAID_ChangeFakie) {
        setupLean(0.0f);
        PrewindSpin.RateSlide(0.0f, tickStep(0.0833337903f));
        PrewindFlip.RateSlide(0.0f, tickStep(0.0833337903f));
        return;
    }
    if (RailslideMode == kRSM_None && SpinAngVel == 0.0f && isChangeFakieGround()) {
        RiderAnim->play(kAID_ChangeFakie, false, -1.0f);
        return;
    }
    float rate = RailslideMode == kRSM_None ? cfm_sav::Physics_Jump_kPrewindRate : cfm_sav::Physics_Jump_kPrewindRateRail;
    float spin = cmd.getPrewindSpin();
    float flip = cmd.getPrewindFlip();
    if (spin < -0.2f) {
        spin = -1.0f;
    } else if (0.2f < spin) {
        spin = 1.0f;
    } else {
        spin = 0.0f;
    }
    if (flip < -0.2f) {
        flip = -1.0f;
    } else if (0.2f < flip) {
        flip = 1.0f;
    } else {
        flip = 0.0f;
    }
    PrewindSpin.RateSlide(spin, rate * EA::Math::fAbs(spin - PrewindSpin.Value) * TICK_DT);
    PrewindFlip.RateSlide(flip, rate * EA::Math::fAbs(flip - PrewindFlip.Value) * TICK_DT);
    if (RailslideMode == kRSM_None) {
        setupLean(turn);
    } else {
        setupRailBalance(balance);
    }
    setupPrewind(kAnimPrewindTable[0]);
}

// Plays the prewind clip for the stick direction (PSP playFromTable): the table has a row of five clips, one per
// rail slide mode, for the centred stick and for each of eight directions.
void cPrewindControl::setupPrewind(const tAIAnimID* animTable)
{
    float spin = PrewindSpin.Value;
    float flip = PrewindFlip.Value;
    float mag = EA::Math::fAbs(flip) < EA::Math::fAbs(spin) ? EA::Math::fAbs(spin) : EA::Math::fAbs(flip);
    float angle;
    if (IsRidingFakie) {
        angle = EA::Math::fATan2(-flip, -spin);
    } else {
        angle = EA::Math::fATan2(-flip, spin);
    }
    tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID anim;
    if (mag == 0.0f) {
        anim = animTable[RailslideMode];
    } else if (deg2rad(157.5f) < EA::Math::fAbs(angle)) {
        anim = animTable[5 + RailslideMode];
    } else if (deg2rad(112.5f) < angle) {
        anim = animTable[10 + RailslideMode];
    } else if (deg2rad(67.5f) < angle) {
        anim = animTable[15 + RailslideMode];
    } else if (deg2rad(22.5f) < angle) {
        anim = animTable[20 + RailslideMode];
    } else if (angle < deg2rad(-112.5f)) {
        anim = animTable[25 + RailslideMode];
    } else if (angle < deg2rad(-67.5f)) {
        anim = animTable[30 + RailslideMode];
    } else if (angle < deg2rad(-22.5f)) {
        anim = animTable[35 + RailslideMode];
    } else {
        anim = animTable[40 + RailslideMode];
    }
    if (anim != current) {
        RiderAnim->play(anim, false, -1.0f);
    }
}

// The direction of the prewind stick; inputs under a tenth count as centred.
float cPrewindControl::getFlipSpinInputAng(bool& noInput) const
{
    float flip = PrewindFlip.Value;
    float spin = PrewindSpin.Value;
    if (EA::Math::fAbs(flip) < 0.1f) {
        flip = 0.0f;
    }
    if (EA::Math::fAbs(spin) < 0.1f) {
        spin = 0.0f;
    }
    noInput = flip == 0.0f && spin == 0.0f;
    return noInput ? 0.0f : EA::Math::fATan2(flip, spin);
}

} // namespace ssx::online::ssx3::game
