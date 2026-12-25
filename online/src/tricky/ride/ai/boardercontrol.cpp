// Copied from SSX Tricky's decomp (ai/boardercontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "main/riderstats.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// SSX 3's cRider::setupLean: goes towards the lean asked for, less below full speed and slower in deep snow.
void cBoarder::setupLean(float lean)
{
    if (BoostWarp == 0.0f) {
        lean = bracket(-0.90518558f, lean, 0.90518558f);
    }
    float fullSpeed = 1138.2727f;
    if (BoardKind != kBoard_Alpine) {
        fullSpeed = 1119.0095f;
        if (BoardKind == kBoard_BX) {
            fullSpeed = 1134.9739f;
        }
    }
    float speedScale = ~Velocity / fullSpeed;
    if (speedScale < 1.0f) {
        lean *= speedScale;
    }
    float rate = bracket(0.1f, EA::Math::fAbs(lean - Lean.X) * 7.0173593f, 8.0183487f);
    if (SurfaceType == eST_Snow_Powder || SurfaceType == eST_Snow_DeepPowder) {
        rate *= 0.59997261f;
    }
    Lean.RateSlide(lean, rate);
}

// Like SSX 3's cRider::setupRailBalance.
void cBoarder::setupRailBalance(float lean)
{
    Lean.RateSlide(lean, bracket(0.1f, EA::Math::fAbs(lean - Lean.X) * 7.0173593f, 8.0183487f));
}

// SSX 3's cRider::setupCrouchBrake: one of the two must be back at zero before the other moves.
void cBoarder::setupCrouchBrake(float crouch, float brake)
{
    if (crouch > 0.0f && Brake.X != 0.0f) {
        Brake.RateSlide(0.0f, 5.0353317f);
    } else if (brake != 0.0f && Crouch.X > 0.0f) {
        Crouch.RateSlide(0.0f, 5.0024881f);
    } else {
        moveCrouch(crouch);
        moveBrake(brake);
    }
}

void cBoarder::moveCrouch(float crouch)
{
    if (crouch > 0.0f && Brake.X != 0.0f) {
        crouch = 0.0f;
    }
    float distance = EA::Math::fAbs(crouch - Crouch.X);
    float rate = distance < 0.1f ? 0.1f : distance;
    Crouch.RateSlide(crouch, rate * 5.0024881f);
}

void cBoarder::moveBrake(float brake)
{
    if (BoostWarp == 0.0f && ControlState != CS_FinishLine) {
        brake = bracket(-1.0f, brake, 1.0f);
    }
    float target = brake;
    float lean = Lean.X;
    float leanTarget = Lean.Z;
    if (target != 0.0f && Crouch.X > 0.0f) {
        target = 0.0f;
    }
    // The brake is on the side the rider leans to.
    if ((leanTarget < 0.0f && target > 0.0f) || (leanTarget > 0.0f && target < 0.0f)) {
        target = -brake;
        if ((lean > 0.0f && leanTarget < 0.0f) || (lean < 0.0f && leanTarget > 0.0f)) {
            leanTarget = EA::Math::fAbs(Lean.Y * Brake.X / lean);
            Brake.RateSlide(target, leanTarget); // without effect: the one at the end takes its place
        }
    }
    // The further the brake has to go the faster it moves; the other way round when it lets go.
    float distance = EA::Math::fAbs(target - Brake.X);
    float rate = distance < 0.1f ? 0.1f : distance;
    if (target == 0.0f) {
        rate = 1.1f - rate;
    }
    Brake.RateSlide(target, rate * 5.0353317f);
}

void cBoarder::leavePrewind()
{
    endRailslide();
    switch (RiderAnim.getCurrentAnimID(kSEQR_Body)) {
    case kAID_J_TAKEOFF:
        AirCycle.set(1.0f - Crouch.X);
        // fall through
    case kAID_RSJ_BSTAKEOFF:
    case kAID_RSJ_FSTAKEOFF: {
        playJumpAnim();
        cSpinControlState& spin = *Handler;
        spin.SpinSpeed = 0.0f;
        spin.FlipSpeed = 0.0f;
        spin.IsLateSpin = false;
        setControlState(CS_Spin);
        break;
    }
    default: {
        float amount = scaleAbility(Entry->Stats[kAbility_Spin], 0.67417812f, 0.54491389f) * 11.5171995f;
        float turn = amount * PrewindSpin.X;
        float flip = amount * (2.0f / 3.0f) * PrewindFlip.X;
        if (BoardKind == kBoard_Alpine) {
            turn *= 2.0f / 3.0f;
        }
        if (IsRidingFakie) {
            flip = -flip;
        }
        cSpinControlState& spin = *Handler;
        spin.SpinSpeed = turn;
        spin.FlipSpeed = flip;
        spin.IsLateSpin = false;
        playPrewindAnim();
        setControlState(CS_Spin);
        break;
    }
    }
    PrewindSpin.clear();
    PrewindFlip.clear();
}

// Descriptive name: a takeoff's animation and the one in the air that follows it.
#define FOLLOW_TAKEOFF(takeoffAnim, airAnim)            \
    case takeoffAnim:                                   \
        RiderAnim.play(airAnim, 0, PLAY_FROM_START);    \
        break;

void cBoarder::playPrewindAnim()
{
    switch (RiderAnim.getCurrentAnimID(kSEQR_Body)) {
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFFLIPFWD, kAID_A_INTOFLIPFWD)
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFFLIPBWD, kAID_A_INTOFLIPBWD)
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFMISTYBS, kAID_A_INTOMISTYBS)
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFMISTYFS, kAID_A_INTOMISTYFS)
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFRODEOBS, kAID_A_INTORODEOBS)
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFRODEOFS, kAID_A_INTORODEOFS)
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFSPINBS, kAID_A_INTOSPINBS)
    FOLLOW_TAKEOFF(kAID_J_TAKEOFFSPINFS, kAID_A_INTOSPINFS)
    FOLLOW_TAKEOFF(kAID_RSJ_FS_TOFSROT, kAID_RSA_FS_INTOFSROT)
    FOLLOW_TAKEOFF(kAID_RSJ_FS_TOBSROT, kAID_RSA_FS_INTOBSROT)
    FOLLOW_TAKEOFF(kAID_RSJ_FS_TOFLIPFWD, kAID_RSA_FS_INTOFLIPFWD)
    FOLLOW_TAKEOFF(kAID_RSJ_FS_TOFLIPBWD, kAID_RSA_FS_INTOFLIPBWD)
    FOLLOW_TAKEOFF(kAID_RSJ_BS_TOFSROT, kAID_RSA_BS_INTOFSROT)
    FOLLOW_TAKEOFF(kAID_RSJ_BS_TOBSROT, kAID_RSA_BS_INTOBSROT)
    FOLLOW_TAKEOFF(kAID_RSJ_BS_TOFLIPFWD, kAID_RSA_BS_INTOFLIPFWD)
    FOLLOW_TAKEOFF(kAID_RSJ_BS_TOFLIPBWD, kAID_RSA_BS_INTOFLIPBWD)
    FOLLOW_TAKEOFF(kAID_RSJ_TOFSROT, kAID_A_INTOSPINFS)
    FOLLOW_TAKEOFF(kAID_RSJ_TOBSROT, kAID_A_INTOSPINBS)
    FOLLOW_TAKEOFF(kAID_RSJ_TOFLIPFWD, kAID_A_INTOFLIPFWD)
    FOLLOW_TAKEOFF(kAID_RSJ_TOFLIPBWD, kAID_A_INTOFLIPBWD)
    }
}

void cBoarder::playJumpAnim()
{
    switch (RailslideMode) {
    case kRSM_BS:
        RiderAnim.play(kAID_RSA_INTOBSAIR, 0, PLAY_FROM_START);
        break;
    case kRSM_FS:
        RiderAnim.play(kAID_RSA_INTOFSAIR, 0, PLAY_FROM_START);
        break;
    default:
        RiderAnim.play(kAID_J_AIRT2S, 0, PLAY_FROM_START);
        break;
    }
}

// Starts, holds or ends a grab and its tweak in the air: grab is the one the player holds, kIS_NoGrab for none. Returns whether
// the trick goes on.
bool cBoarder::updateTweak(bool isTweaking, int grab)
{
    // Put in the air by a reset: no trick until they go up again.
    if (TweakState == kTweak_Dropped) {
        if (!(Velocity.Vector.Z > 0.0f)) {
            return false;
        }
        TweakState = kTweak_None;
    }
    if (CurGrab != kIS_NoGrab) {
        // While a grab is held: mark 2 of its animation is the hand on the board, from where on it counts.
        if (RiderAnim.isCurrentAnimEventSet(2, kSEQR_Body)) {
            if (GrabHoldTicks == 0) { // PORT: the ticks are 60ths of a second (ps2/tick.h)
                RiderMetrix.evGrabHold(RiderAnim.getCurrentAnimID(kSEQR_Body));
                GrabHoldTicks = 1;
            } else {
                GrabHoldTicks += tickFrame60();
            }
            gpBXAudio->OnGrabHeld(this);
        }
        // An uber trick plays on until its mark 3, whatever the player does.
        if (TweakState == kTweak_Uber && RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Uber &&
            !RiderAnim.isCurrentAnimEventSet(3, kSEQR_Body)) {
            if (RiderAnim.isCurrentAnimEventJustSet(1, kSEQR_Body)) {
                float time = RiderAnim.getCurrentAnimDuration(kSEQR_Body);
                RiderMetrix.evReleaseGrab(RiderAnim.getCurrentAnimID(kSEQR_Body), time);
            }
            return true;
        }
        if (isTweaking == (TweakState != kTweak_None) && CurGrab == grab) {
            return true;
        }
        // The player holds something else: let go of the grab. Or they tweak it now: go on to the uber trick or the tweak.
        if (CurGrab != grab || TweakState != kTweak_None) {
            gpBXAudio->FadeRiderSound(this);
            if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak) {
                RiderAnim.stopKind(kANCAT_Tweak);
            } else if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab) {
                if (!RiderAnim.isCurrentAnimEventSet(2, kSEQR_Body)) {
                    if (!RiderAnim.isCurrentAnimEventSet(1, kSEQR_Body)) {
                        RiderAnim.play(kAID_J_AIRT2S, 0, PLAY_FROM_START);
                    } else {
                        RiderMetrix.evGrabHold(RiderAnim.getCurrentAnimID(kSEQR_Body));
                    }
                }
                RiderAnim.stopKind(kANCAT_Grab);
            }
            TweakState = kTweak_None;
            GrabHoldTicks = 0;
            CurGrab = kIS_NoGrab;
            RiderAnim.blendOutAll();
        } else if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab &&
                   RiderAnim.isCurrentAnimEventSet(2, kSEQR_Body)) {
            RiderAnim.setFrameRateFactor(scaleAbility(Entry->Stats[kAbility_GrabSpeed], 0.805783391f, 0.782120347f));
            int (*row)[kNumTrickCols] = kTrickInputs[Entry->TrickSet][Entry->BoardKind];
            for (int i = 0; i < kNumTrickRows; i++) {
                if (row[i][kTrickCol_Grab] == RiderAnim.getCurrentAnimID(kSEQR_Body)) {
                    if (UberStateSec > 0.0f && row[i][kTrickCol_Uber] != kAID_Invalid) {
                        RiderAnim.setFrameRateFactor(1.0f);
                        RiderAnim.play(row[i][kTrickCol_Uber], 0, PLAY_FROM_START);
                        RiderMetrix.setGrabPower(row[i][kTrickCol_Uber]);
                        TweakState = kTweak_Uber;
                    } else {
                        RiderAnim.play(row[i][kTrickCol_Tweak], 0, PLAY_FROM_START);
                        RiderMetrix.setGrabPower(row[i][kTrickCol_Tweak]);
                        TweakState = kTweak_Held;
                        gpBXAudio->Tweak(this);
                    }
                    break;
                }
            }
            RiderAnim.setFrameRateFactor(1.0f);
        }
    } else if (grab != kIS_NoGrab) {
        // A new grab, once the hand is free from the one before.
        int ready = 1;
        if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab ||
            RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak) {
            ready = 0;
            if (RiderAnim.isCurrentAnimEventSet(3, kSEQR_Body) || !RiderAnim.isCurrentAnimEventSet(1, kSEQR_Body)) {
                ready = 1;
            }
        } else if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Uber) {
            ready = RiderAnim.isCurrentAnimEventSet(3, kSEQR_Body);
        }
        if (ready) {
            RiderAnim.setFrameRateFactor(scaleAbility(Entry->Stats[kAbility_GrabSpeed], 0.805783391f, 0.782120347f));
            RiderAnim.blendOutAll();
            int (*row)[kNumTrickCols] = kTrickInputs[Entry->TrickSet][Entry->BoardKind];
            for (int i = 0; i < kNumTrickRows; i++) {
                if ((*row)[kTrickCol_Input] == grab) {
                    RiderAnim.play((*row)[kTrickCol_Grab], 0, PLAY_FROM_START);
                    break;
                }
                row++;
            }
            RiderAnim.setFrameRateFactor(1.0f);
            CurGrab = grab;
            TweakState = kTweak_None;
            GrabHoldTicks = 0;
            return true;
        }
    }
    // No grab any more, but its animation still runs: if the hand only now gets to the board, the grab is over at once.
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab ||
        RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak) {
        if (RiderAnim.isCurrentAnimEventJustSet(2, kSEQR_Body)) {
            RiderMetrix.evReleaseGrab(RiderAnim.getCurrentAnimID(kSEQR_Body), 0.0f);
        }
        return true;
    }
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Uber) {
        if (RiderAnim.isCurrentAnimEventJustSet(1, kSEQR_Body)) {
            float time = RiderAnim.getCurrentAnimDuration(kSEQR_Body);
            RiderMetrix.evReleaseGrab(RiderAnim.getCurrentAnimID(kSEQR_Body), time);
        }
        return true;
    }
    return false;
}

// Plays the animation that fits the direction (x, y).
void cBoarder::playPunchAnim(float x, float y)
{
    if (x == 0.0f && y == 0.0f) {
        return;
    }
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch) {
        return;
    }
    RiderAnim.setGraftingMask(upperBodyMask() | boneMask(kRiderJoint_Spine1) | boneMask(kRiderJoint_Spine2));
    float angle = EA::Math::fATan2(x, y);
    PunchAngle = angle;
    float size = EA::Math::fAbs(angle);
    if (size < EA::Math::kPi / 6.0f) {
        RiderAnim.play(kAID_R_COMBATFWD, 0, PLAY_FROM_START);
    } else if (size > EA::Math::kPi - EA::Math::kPi / 6.0f) {
        RiderAnim.play(kAID_R_COMBATBWD, 0, PLAY_FROM_START);
    } else if (angle > 0.0f) {
        RiderAnim.play(IsRidingFakie ? kAID_R_PUSHTS : kAID_R_ELBOWHS, 0, PLAY_FROM_START);
    } else {
        RiderAnim.play(IsRidingFakie ? kAID_R_ELBOWHS : kAID_R_PUSHTS, 0, PLAY_FROM_START);
    }
    RiderAnim.clearGraftingMask();
}

void cBoarder::playLandBobble()
{
    unsigned int mask = boneMask(kRiderJoint_Elbow1) | boneMask(kRiderJoint_Wrist1) | boneMask(kRiderJoint_Hand1) |
                        boneMask(kRiderJoint_Elbow0) | boneMask(kRiderJoint_Wrist0) | boneMask(kRiderJoint_Hand0);
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_None) {
        RiderAnim.setGraftingMask(mask);
        RiderAnim.play(kAID_A_LANDBOBBLE, 0, PLAY_FROM_START);
        RiderAnim.clearGraftingMask();
    }
}

void cBoarder::playBadReaction()
{
    if (BadReactionTick >= 0) {
        if (RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_None &&
            (RiderAnim.getCurrentAnimID(kSEQR_Body) == kAID_RL_BASECYCLEFAST ||
             RiderAnim.getCurrentAnimID(kSEQR_Body) == kAID_FL_FINISHCYCLE)) {
            if (cAppMan::TheAppMan->Game->AI->Tick - BadReactionTick < 6 * 60) {
                RiderAnim.setGraftingMask(upperBodyMask() | boneMask(kRiderJoint_Spine2));
                RiderAnim.play(kAID_RR_NEG, 0, PLAY_FROM_START);
                RiderAnim.clearGraftingMask();
            }
            if (ControlState != CS_FinishLine) {
                SayBadReaction(gpBXAudio, this);
            }
            BadReactionTick = -1;
        }
    }
}

void cBoarder::playGoodReaction()
{
    if (GoodReactionTick >= 0) {
        if (RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_None) {
            if (cAppMan::TheAppMan->Game->AI->Tick - GoodReactionTick < 6 * 60) {
                RiderAnim.setGraftingMask(upperBodyMask() | boneMask(kRiderJoint_Spine2));
                RiderAnim.play(kAID_RR_POS, 0, PLAY_FROM_START);
                RiderAnim.clearGraftingMask();
                SayGoodReaction(gpBXAudio, this, GoodReactionAmount);
            }
            GoodReactionTick = -1;
        }
    }
}

} // namespace ssx::online::tricky::ride
