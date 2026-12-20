// Copied from SSX 3 (the decomp's src/ai/control/ubergrindcontrol.cpp).
#include "common.h"
#include "outside.h"
#include "ai/control/ubergrindcontrol.h"
#include "ai/rideranim.h"
#include "ai/ridermetrix.h"
#include "ai/riderhandler.h"
#include "animation/animsequencer.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// The animations of each uber grind (PSP names; the PSP build also has kSkiUberGrindAnim).
struct tBEUberGrindAnim {
    /* 0x00 */ tAIAnimID BSIntoAnim;
    /* 0x04 */ tAIAnimID FSIntoAnim;
    /* 0x08 */ tAIAnimID FakieIntoAnim;
    /* 0x0C */ tAIAnimID RegIntoAnim;
    /* 0x10 */ tAIAnimID CycleAnim;
    /* 0x14 */ tAIAnimID BalanceAnim;
    /* 0x18 */ tAIAnimID LandAnim;
    /* 0x1C */ tAIAnimID OutOfAnim;
    /* 0x20 */ eTrickNameUberGrind GrindName;
};

extern const tBEUberGrindAnim kUberGrindAnim[4];

// Starts the uber grind's way-in clip for how the rider is on the rail, scores the trick, then hands over to the
// grind proper.
void cUberGrindControl::gainFocus(eControlState prev)
{
    const tBEUberGrindAnim& anims = kUberGrindAnim[CurrentGrind];
    if (RailslideMode == kRSM_BS) {
        RiderAnim->setHeadingOffset(EA::Math::kPi * -0.5f);
        RiderAnim->play(anims.BSIntoAnim, false, -1.0f);
    } else if (RailslideMode == kRSM_FS) {
        RiderAnim->play(anims.FSIntoAnim, false, -1.0f);
    } else if (RailslideMode == kRSM_Fakie) {
        IsRidingFakie = false;
        RiderAnim->setIsFlipped(false);
        RiderAnim->setHeadingOffset(EA::Math::kPi * -0.5f);
        RiderAnim->play(anims.FakieIntoAnim, false, -1.0f);
    } else {
        RiderAnim->setHeadingOffset(EA::Math::kPi * -0.5f);
        RiderAnim->play(anims.RegIntoAnim, false, -1.0f);
    }
    flagEventBoostPowerUp(RiderMetrix->evUberGrindStart(anims.GrindName, RailslideMode), 1);
    RailslideMode = kRSM_FS;
    GrindState = kGS_Locked;
    verifyRailslideModeDEBUG();
    RiderAnim->blendOutAll(kSEQR_Graft, 0.33f);
    RiderAnim->blendOutAll(kSEQR_GraftCycle, 0.33f);
}

// Runs the uber grind: the way-in clip, then the cycle and balance clips while the rider holds the grind, then the
// way-out clip and the hand-back to the rail slide, the air or the ground.
void cUberGrindControl::update(const tUberGrindCmd& cmd)
{
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    const tBEUberGrindAnim& anims = kUberGrindAnim[CurrentGrind];
    if (checkRailBoardCollisions()) {
        if (GrindState == kGS_Hold) {
            RiderAnim->play(anims.LandAnim, false, -1.0f);
        }
        return;
    }
    setupBoostWarp(cmd.BoostHeld, cmd.BoostPressed);
    setupRailBalance(cmd.getRailBalance());
    setupCrouchBrake(0.0f, 0.0f);
    if (GrindState == kGS_Locked) {
        AnimRailBalance.RateSlide(0.0f, 3.5f * TICK_DT);
        if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
            RiderAnim->play(anims.CycleAnim, false, -1.0f);
            RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(1.0f);
            GrindState = kGS_Hold;
        }
    }
    if (GrindState == kGS_Hold) {
        if (cmd.UberGrindID != CurrentGrind || getMotionState() == MS_Ground) {
            RiderAnim->play(anims.OutOfAnim, false, -1.0f);
            RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(1.0f);
            GrindState = kGS_Over;
        } else if (RiderAnim->getCurrentAnimID(kSEQR_Body) != anims.LandAnim
                   || RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
            if (getMotionState() != MS_Railslide) {
                AnimRailBalance.RateSlide(0.0f, 3.5f * TICK_DT);
            } else {
                AnimRailBalance.RateSlide(RiderHandler->getOffCenter(), 3.5f * TICK_DT);
            }
            tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
            tAIAnimID anim = fabsf(AnimRailBalance.Value) < 0.1f ? anims.CycleAnim : anims.BalanceAnim;
            if (anim != current) {
                RiderAnim->play(anim, false, -1.0f);
            }
        }
    }
    if (GrindState == kGS_Over) {
        AnimRailBalance.RateSlide(0.0f, 3.5f * TICK_DT);
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) != kANCAT_UberGrind
            || RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)
            || RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(0)) {
            if (getMotionState() == MS_Railslide) {
                RiderHandler->playGainFocusAnim(false);
                setControlState(CS_Railslide);
            } else {
                undoRailslideModeOrientation();
                if (getMotionState() == MS_Air) {
                    setControlState(CS_Spin);
                } else {
                    setControlState(CS_Cruise);
                }
            }
            flagEventBoostPowerUp(RiderMetrix->evUberGrindEnd(RailslideMode), 1);
            if (UberState < eUS_SuperUberMax) {
                UberState = static_cast<eUberState>(UberState + 1);
                if (UberState == eUS_SuperUberMax) {
                    UberStateSec = 60.0f;
                }
            }
        }
    }
}

const tBEUberGrindAnim kUberGrindAnim[4] = {{kAID_RSBS2FSGrind1, kAID_RSFS2FSGrind1, kAID_RSFakie2FSGrind1, kAID_RSReg2FSGrind1, kAID_RSFSGrind1Cycle, kAID_RSFSGrind1Bal, kAID_RSFSGrind1Land, kAID_RSFSOutofGrind1, kTN_UBERGRIND_1}, {kAID_RSBS2FSGrind2, kAID_RSFS2FSGrind2, kAID_RSFakie2FSGrind2, kAID_RSReg2FSGrind2, kAID_RSFSGrind2Cycle, kAID_RSFSGrind2Bal, kAID_RSFSGrind2Land, kAID_RSFSOutofGrind2, kTN_UBERGRIND_2}, {kAID_RSBS2FSGrind3, kAID_RSFS2FSGrind3, kAID_RSFakie2FSGrind3, kAID_RSReg2FSGrind3, kAID_RSFSGrind3Cycle, kAID_RSFSGrind3Bal, kAID_RSFSGrind3Land, kAID_RSFSOutofGrind3, kTN_UBERGRIND_3}, {kAID_RSBS2FSGrind4, kAID_RSFS2FSGrind4, kAID_RSFakie2FSGrind4, kAID_RSReg2FSGrind4, kAID_RSFSGrind4Cycle, kAID_RSFSGrind4Bal, kAID_RSFSGrind4Land, kAID_RSFSOutofGrind4, kTN_UBERGRIND_4}};

} // namespace ssx::online::ssx3::game
