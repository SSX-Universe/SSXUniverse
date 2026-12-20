// Copied from SSX 3 (the decomp's src/ai/control/finishlinecontrol.cpp).
#include "common.h"
#include "outside.h"
#include "ai/control/finishlinecontrol.h"
#include "ai/ridermetrix.h"
#include "ai/rideranim.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// A speed limit for going straight into the finish stance, read from the small-data area (an uninitialised
// global, so set at runtime like the PSP's cfm_sav tunables). See docs/unnamed_symbols.md.
extern float kFinishStopThreshCPS;

void cFinishLineControl::gainFocus(eControlState prev)
{
    RiderMetrix->evReset(true);
    if (~Velocity > kFinishStopThreshCPS || SpinAngVel != 0.0f || GroundNormal.z < 0.8f) {
        FinishState = kFINISH_Brake;
    } else {
        FinishState = kFINISH_IntoStance;
    }
}

void cFinishLineControl::update(const tFinishLineCmd& cmd)
{
    tAIAnimID anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
    AnimLean.RateSlide(Lean.Value, tickStep(1.0f / 30.0f));
    tAIAnimID oldAnim = anim;
    switch (FinishState) {
    case kFINISH_Brake:
        if (anim == kAID_ChangeFakie || (SpinAngVel == 0.0f && isChangeFakieGround())) {
            anim = kAID_ChangeFakie;
            setupCrouchBrake(0.0f, 0.0f);
        } else if (getMotionState() == MS_Ground) {
            setupLean(Lean.Value > 0.0f ? 0.1f : -0.1f);
            anim = kAID_CruiseBrake;
            setupBoostWarp(false, false);
            SpinAngVel = 0.0f;
            if (GroundNormal.z < 0.8f) {
                setupCrouchBrake(0.0f, 0.0f);
            } else {
                Velocity *= tickKeep(0.97f);
                if (EA::Math::fAbs(Brake.Value) == 1.0f || ~Velocity < kFinishStopThreshCPS) {
                    FinishState = kFINISH_IntoStance;
                } else {
                    setupCrouchBrake(0.0f, 1.0f);
                }
            }
        }
        break;
    case kFINISH_IntoStance:
        setupCrouchBrake(0.0f, 0.0f);
        setupLean(0.0f);
        Velocity *= tickKeep(0.93f);
        if (EA::Math::fAbs(Brake.Value) < 0.2f && Lean.Value == 0.0f) {
            FinishState = kFINISH_Reaction;
            anim = kAID_FinishCruiseToStand;
            if (ShouldCelebrateAtFinish == 1) {
                flagEventReaction(kREACT_Pos, 0.0f);
            } else {
                flagEventReaction(kREACT_Neg, 0.0f);
            }
        }
        break;
    case kFINISH_Reaction:
        Velocity = t4Vector::Zero;
        RiderAnim->FrameRateFactor = 0.75f;
        checkForReaction();
        RiderAnim->FrameRateFactor = 1.0f;
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_None) {
            PostFinishSec = ps2_max(PostFinishSec, 10.0f);
            FinishState = kFINISH_Done;
        }
        break;
    case kFINISH_Done:
        Velocity = t4Vector::Zero;
        break;
    }
    if (anim != oldAnim) {
        RiderAnim->play(anim, false, -1.0f);
    }
}

} // namespace ssx::online::ssx3::game
