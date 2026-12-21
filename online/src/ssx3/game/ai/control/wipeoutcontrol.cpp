// Copied from SSX 3 (the decomp's src/ai/control/wipeoutcontrol.cpp).
#include "common.h"
#include "replay/replaycache.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "ai/control/wipeoutcontrol.h"
#include "animation/gameanimmap.h"
#include "eamath.h"
#include "animation/animsequencer.h"
#include "ai/riderhandler.h"
#include "ai/rideranim.h"
#include "ai/ridermetrix.h"
#include "wscript/wscriptman.h"
#include "ai/computer.h"
#include "path/pathsys.h"
#include "confman/cmphysics.h"

namespace ssx::online::ssx3::game {

void cWipeoutControl::gainFocus(eControlState prev)
{
    TrickBoostSec = 0.0f;
    SpeedBoostSec = 0.0f;
    IsNewImpact = false;
    RecoverPercent = 0.0f;
    cAudioInterface::bxAudio()->ResetWipeoutRecoverHit(this);

    RiderPrevPose = AnimModel->getSkelPose()[HipSkelIndex];
    BoardPrevPose = AnimModel->getSkelPose()[BoardChildSkelIndex];
    RiderPrevPose.P += ResolveOffset;
    BoardPrevPose.P += ResolveOffset;
    RiderState = kRS_Launch;

    // Knocked off the board, the board is thrown clear.
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WHitNoBoard) {
        RiderHandler->throwItem(Velocity, t4Vector::Zero, BoardPrevPose);
        LegIK = 0.0f;
    }

    SSXApp->getGame()->getReplay()->eventWipeout(AIIndex, RiderMetrix->Totals);
    cWScriptMan::TheWScriptMan->eventWipeout();
}

// Each press of the recover button fills the recovery meter, while the meter otherwise drains back to empty.
void cWipeoutControl::update(const tWipeoutCmd& cmd)
{
    setupBoostWarp(false, false);
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (canRecover()) {
        RecoverPercent = rateslide(RecoverPercent, 0.0f, tickStep(0.0041698627f));
        if (cmd.Recover) {
            float rate = cfm_sav::Physics_Collision_kWipeoutRecoverRate;
            switch (mWipeoutRecoveryMode) {
            case kWRM_Slower:
                rate = cfm_sav::Physics_Collision_kWipeoutRecoverRateSlower;
                break;
            case kWRM_Faster:
                rate = cfm_sav::Physics_Collision_kWipeoutRecoverRateFaster;
                break;
            }
            RecoverPercent += rate * (1.0f / 60.0f);
            if (RecoverPercent >= 1.0f) {
                cAudioInterface::bxAudio()->PlayWipeoutRecoverFull(this);
            } else {
                cAudioInterface::bxAudio()->PlayWipeoutRecoverHit(this, RecoverPercent);
            }
        }
    }
    switch (RiderState) {
    case kRS_Launch:
        updateLaunch();
        break;
    case kRS_Air:
        updateAir();
        break;
    case kRS_Ground:
        updateGround();
        break;
    case kRS_Recover:
        updateRecover();
        break;
    case kRS_Stuck:
        updateStuck();
        break;
    }
}

// The inverse rotation (the PSP calls tquat::invert): a copy with x, y and z negated, which is how retail builds
// it here (descriptive name).
static inline tquat conjugate(const t4Vector& q)
{
    tquat result;
    result.w = q.w;
    result.x = q.x;
    result.y = q.y;
    result.z = q.z;
    result.x = -result.x;
    result.y = -result.y;
    result.z = -result.z;
    return result;
}

// Throws the rider (and, when the board comes off, the board) with the velocity the hit clip had at its last frame,
// then starts the air or ground part of the wipeout.
// 99.58%: same behaviour; two loads are scheduled the other way round. See docs/problematic_functions.md.
void cWipeoutControl::updateLaunch()
{
    tPose* riderPose = &AnimModel->getSkelPose()[HipSkelIndex];
    tPose* boardPose = &AnimModel->getSkelPose()[BoardChildSkelIndex];
    float percent = RiderAnim->getCurrentAnimFramePercent(kSEQR_Body);
    if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
        cAnimSequence* seq = RiderAnim->getCurrentAnimSequence(kSEQR_Body);
        float rate = seq->TimeScale;
        float invDt = rate / ((percent - PrevFramePercent) * seq->getTotalTime(0));
        // PSP cWipeoutControl::calcVelFromAnim, written out here for the rider and the board. FrameRateFactor is
        // read directly (PSP cRiderAnimBase::getFrameRateFactor) and the conjugate is PSP tquat::invert.
        t4Vector vel = (riderPose->P - RiderPrevPose.P) * RiderAnim->FrameRateFactor * invDt;
        t4Vector diff = riderPose->Q - RiderPrevPose.Q;
        tquat spin = static_cast<const tquat&>(diff) * conjugate(riderPose->Q);
        t4Vector angVel = t4Vector(spin.x, spin.y, spin.z, 0.0f) * (invDt * 2.0f);
        RiderHandler->throwRider(Velocity, angVel);
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WHitLoseBoard) {
            vel = (boardPose->P - BoardPrevPose.P) * RiderAnim->FrameRateFactor * invDt;
            diff = boardPose->Q - BoardPrevPose.Q;
            spin = static_cast<const tquat&>(diff) * conjugate(boardPose->Q);
            angVel = t4Vector(spin.x, spin.y, spin.z, 0.0f) * (invDt * 2.0f);
            RiderHandler->throwItem(vel, angVel, *boardPose);
        }
        if (RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Air) {
            RiderState = kRS_Air;
            playWipeoutHitTransitionAnim();
        } else {
            RiderState = kRS_Ground;
            playWipeoutHitTransitionAnim();
            if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlide
                || RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlideNoBoard) {
                cAudioInterface::bxAudio()->WipeoutSlideStart(this);
            } else {
                cAudioInterface::bxAudio()->WipeoutTumbleStart(this);
            }
        }
    } else if (percent < 0.95f) {
        PrevFramePercent = percent;
        RiderPrevPose = *riderPose;
        BoardPrevPose = *boardPose;
    }
}

// The tumble or slide along the ground: shakes the camera with the speed, and once the clip ends (or the rider
// slows down) either gets up, resets the rider or gets stuck. Leaving the ground starts the air part again.
void cWipeoutControl::updateGround()
{
    float speed = ~Velocity;
    if (ViewIndex >= 0) {
        // PSP rampStep(0, 100, cps2kph(speed)); retail divides without subtracting the zero.
        float kph = cps2kph(speed);
        float shake = 0.0f;
        float hi = 100.0f;
        if (0.0f <= kph) {
            if (kph <= hi) {
                shake = kph / hi;
            } else {
                shake = 1.0f;
            }
        }
        if (isLocal()) {
            SSXApp->getGame()->getViewMan()->getView(ViewIndex)->shakeCamera(eCST_Wipeout, shake, 0.0f);
        }
    }
    float rate = chooseTumbleAnimRate();
    vibrationRumble(rate * 0.5f);
    if (IsNewImpact) {
        IsNewImpact = false;
        vibrationBump(~LatestImpact);
    } else if (isYardsale() && speed < kph2cps(1.0f)) {
        playWipeoutStuckAnim();
        RiderState = kRS_Stuck;
        cAudioInterface::bxAudio()->WipeoutSlideEnd(this);
        cAudioInterface::bxAudio()->WipeoutTumbleEnd(this);
    } else if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)
               || RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlide
               || RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlideNoBoard) {
        float minSpeed = kph2cps(25.0f);
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WTumble) { // PSP 0x1F
            minSpeed = kph2cps(60.0f);
        }
        bool done = RecoverPercent >= 1.0f || isPastFinishLine();
        if ((!isYardsale() && speed < minSpeed) || done) {
            if (SurfaceType == eST_Rock_WipeOut || isYardsale()) {
                if (done) {
                    checkForReset(false, eAR_UberWipeout);
                    flagEventWipeoutRecover(true);
                } else if (speed < kph2cps(10.0f)) {
                    playWipeoutStuckAnim();
                    RiderState = kRS_Stuck;
                }
            } else {
                flagEventWipeoutRecover(done);
                if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WTumble) {
                    // PSP: PlayGrunt(this, 1, true)
                    cAudioInterface::bxAudio()->PlayGrunt(this, keCharGruntLength_Long, 0);
                }
                playWipeoutGroundRecoverAnim();
                RiderState = kRS_Recover;
            }
            cAudioInterface::bxAudio()->WipeoutSlideEnd(this);
            cAudioInterface::bxAudio()->WipeoutTumbleEnd(this);
        } else if (RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Air) {
            playWipeoutAirAnim();
            RiderState = kRS_Air;
            cAudioInterface::bxAudio()->WipeoutSlideEnd(this);
            cAudioInterface::bxAudio()->WipeoutTumbleEnd(this);
        } else if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
            playWipeoutGroundAnim();
        }
    }
}

// The airborne part of a wipeout: a new impact either goes flat into the ground (stuck) or starts the ground
// tumble or slide; without one, the rider recovers once the clip ends.
void cWipeoutControl::updateAir()
{
    chooseTumbleAnimRate();
    if (IsNewImpact) {
        if (RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Ground) {
            if (GroundNormal.z > 0.9f && LatestImpact * GroundNormal < ~LatestImpact * -0.9f) {
                playWipeoutStuckAnim();
                Velocity = GroundNormal * (GroundNormal * Velocity);
                RiderState = kRS_Stuck;
            } else {
                if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlide
                    || RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlideNoBoard) {
                    playWipeoutGroundImpactAnim();
                    cAudioInterface::bxAudio()->WipeoutSlideStart(this);
                } else {
                    float percent = RiderAnim->getCurrentAnimFramePercent(kSEQR_Body);
                    playWipeoutGroundAnim();
                    float totalTime = RiderAnim->getCurrentAnimSequence(kSEQR_Body)->getTotalTime(0);
                    RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setSubAnimTime(0, totalTime * percent);
                    cAudioInterface::bxAudio()->WipeoutTumbleStart(this);
                }
                RiderState = kRS_Ground;
            }
            cAudioInterface::bxAudio()->WipeoutHit(this);
        }
        IsNewImpact = false;
        vibrationBump(~LatestImpact);
    } else if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)
               || RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlide
               || RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlideNoBoard) {
        bool done = false;
        if (RecoverPercent >= 1.0f || isPastFinishLine()) {
            done = true;
        }
        if (done) {
            // Retail reads this flag at 0x150 as a word and compares it with 1.
            bool yardsale = *reinterpret_cast<int*>(&UseBoardOrientation) == 1;
            if (!yardsale) {
                flagEventWipeoutRecover(done);
                playWipeoutAirRecoverAnim();
                RiderState = kRS_Recover;
            } else {
                checkForReset(false, eAR_UberWipeout);
                flagEventWipeoutRecover(true);
            }
        } else if (RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Ground) {
            playWipeoutGroundAnim();
            RiderState = kRS_Ground;
        } else if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
            playWipeoutAirAnim();
        }
    }
}

// Waits for the getting-up animation, then hands the rider back to the ground controls or into the air.
void cWipeoutControl::updateRecover()
{
    if (IsNewImpact) {
        IsNewImpact = false;
        vibrationBump(~LatestImpact);
        cAudioInterface::bxAudio()->Land(this, 0.0f);
    }
    if (RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Ground) {
        vibrationRumble((1.0f - RiderAnim->getCurrentAnimFramePercent(kSEQR_Body)) * 2.0f);
    }
    if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
        if (RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Ground) {
            RiderAnim->play(kAID_CruiseFwd, false, -1.0f);
            setControlState(CS_Cruise);
            setMotionState(MS_Ground);
        } else {
            RiderMetrix->evTakeoff(IsRidingFakie != IsGoofyStance, false);
            RiderAnim->play(kAID_AirCycle, false, -1.0f);
            setControlState(CS_Spin);
            setMotionState(MS_Air);
        }
    }
}

void cWipeoutControl::updateStuck()
{
    bool done = RecoverPercent >= 1.0f || isPastFinishLine();
    if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body) || done) {
        flagEventWipeoutRecover(done);
        checkForReset(false, eAR_Stuck);
    }
}

void cWipeoutControl::playWipeoutHitTransitionAnim()
{
    bool inAir = RiderState == kRS_Air;
    tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID anim = current;
    switch (current) {
    case kAID_WH_GrndFromLeft2RollRight:
        anim = inAir ? kAID_WA_RollRight : kAID_WG_RollRight;
        break;
    case kAID_WH_GrndFromRight2RollLeft:
        anim = inAir ? kAID_WA_RollLeft : kAID_WG_RollLeft;
        break;
    case kAID_WH_GrndFromBack2RollFwd:
        anim = inAir ? kAID_WA_RollFwd : kAID_WG_RollFwd;
        break;
    case kAID_WH_GrndFromBack2FwdFaceDown:
        anim = inAir ? kAID_WA_FwdFaceDown : kAID_WG_FwdFaceDown;
        break;
    case kAID_WH_GrndFromFrontLow2CartFwd:
        anim = inAir ? kAID_WA_CartFwd : kAID_WG_CartFwd;
        break;
    case kAID_WH_GrndFromFront2CartBwd:
        anim = inAir ? kAID_WA_CartBwd : kAID_WG_CartBwd;
        break;
    case kAID_WH_GrndFromFront2FwdFaceUp:
        anim = inAir ? kAID_WA_FwdFaceUp : kAID_WG_FwdFaceUp;
        break;
    case kAID_WH_GrndFromFront2BwdFaceUp:
        anim = inAir ? kAID_WA_BwdFaceUp : kAID_WG_BwdFaceUp;
        break;
    case kAID_WH_GrndFromFront2RollBwd:
        anim = inAir ? kAID_WA_RollBwd : kAID_WG_RollBwd;
        break;
    case kAID_WH_GrndFromFront2BwdFaceDown:
        anim = inAir ? kAID_WA_BwdFaceDown : kAID_WG_BwdFaceDown;
        break;
    case kAID_WH_AirFromLeft2RollRight:
        anim = inAir ? kAID_WA_RollRight : kAID_WG_RollRight;
        break;
    case kAID_WH_AirFromRight2RollLeft:
        anim = inAir ? kAID_WA_RollLeft : kAID_WG_RollLeft;
        break;
    case kAID_WH_AirFromBack2RollFwd:
        anim = inAir ? kAID_WA_RollFwd : kAID_WG_RollFwd;
        break;
    case kAID_WH_AirFromBack2FwdFaceDown:
        anim = inAir ? kAID_WA_FwdFaceDown : kAID_WG_FwdFaceDown;
        break;
    case kAID_WH_AirFromFrontLow2CartFwd:
        anim = inAir ? kAID_WA_CartFwd : kAID_WG_CartFwd;
        break;
    case kAID_WH_AirFromFront2BwdFaceUp:
        anim = inAir ? kAID_WA_BwdFaceUp : kAID_WG_BwdFaceUp;
        break;
    case kAID_WH_AirFromFront2BwdFaceDown:
        anim = inAir ? kAID_WA_BwdFaceDown : kAID_WG_BwdFaceDown;
        break;
    case kAID_WH_AirFromFront2RollBwd:
        anim = inAir ? kAID_WA_RollBwd : kAID_WG_RollBwd;
        break;
    case kAID_WH_AirFromFront2CartBwd:
        anim = inAir ? kAID_WA_CartBwd : kAID_WG_CartBwd;
        break;
    case kAID_WH_AirFromFront2FwdFaceUp:
        anim = inAir ? kAID_WA_FwdFaceUp : kAID_WG_FwdFaceUp;
        break;
    case kAID_WH_LandTiltFwd2FwdFaceDown:
        anim = inAir ? kAID_WA_FwdFaceDown : kAID_WG_FwdFaceDown;
        break;
    case kAID_WH_LandTiltBwd2BwdFaceDown:
        anim = inAir ? kAID_WA_BwdFaceDown : kAID_WG_BwdFaceDown;
        break;
    case kAID_WH_LandOnHead2RollFwd:
        anim = inAir ? kAID_WA_RollFwd : kAID_WG_RollFwd;
        break;
    case kAID_WH_LandOnFeet2CartFwd:
        anim = inAir ? kAID_WA_CartFwd : kAID_WG_CartFwd;
        break;
    case kAID_WH_LandOnFeet2BwdFaceUp:
        anim = inAir ? kAID_WA_BwdFaceUp : kAID_WG_BwdFaceUp;
        break;
    case kAID_WH_LandOnFeet2FwdFaceDown:
        anim = inAir ? kAID_WA_FwdFaceDown : kAID_WG_FwdFaceDown;
        break;
    case kAID_WH_LandOnFace2FwdFaceDown:
        anim = inAir ? kAID_WA_FwdFaceDown : kAID_WG_FwdFaceDown;
        break;
    case kAID_WH_LandOnBack2FwdFaceUp:
        anim = inAir ? kAID_WA_FwdFaceUp : kAID_WG_FwdFaceUp;
        break;
    case kAID_WH_LandOnLeft2RollLeft:
        anim = inAir ? kAID_WA_RollLeft : kAID_WG_RollLeft;
        break;
    case kAID_WH_LandOnRight2RollRight:
        anim = inAir ? kAID_WA_RollRight : kAID_WG_RollRight;
        break;
    case kAID_WH_NoseFwd2FwdFaceDown:
        anim = inAir ? kAID_WA_FwdFaceDown : kAID_WG_FwdFaceDown;
        break;
    case kAID_WH_TailBwd2FwdFaceUp:
        anim = inAir ? kAID_WA_FwdFaceUp : kAID_WG_FwdFaceUp;
        break;
    case kAID_WH_LB_FromFront2FwdFaceDown:
        anim = inAir ? kAID_WA_NB_FwdFaceDown : kAID_WG_NB_FwdFaceDown;
        break;
    case kAID_WH_NB_LandOnFace2FwdFaceDown:
        anim = inAir ? kAID_WA_NB_FwdFaceDown : kAID_WG_NB_FwdFaceDown;
        break;
    }
    if (anim != current) {
        RiderAnim->play(anim, false, -1.0f);
        chooseTumbleAnimRate();
    }
}

void cWipeoutControl::playWipeoutAirAnim()
{
    tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID anim = current;
    bool riderOriented = !UseBoardOrientation;
    if (riderOriented) {
        switch (current) {
        case kAID_WG_RollRight:
            anim = kAID_WA_RollRight;
            break;
        case kAID_WG_RollLeft:
            anim = kAID_WA_RollLeft;
            break;
        case kAID_WG_RollFwd:
            anim = kAID_WA_RollFwd;
            break;
        case kAID_WG_RollBwd:
            anim = kAID_WA_RollBwd;
            break;
        case kAID_WG_CartFwd:
            anim = kAID_WA_CartFwd;
            break;
        case kAID_WG_CartBwd:
            anim = kAID_WA_CartBwd;
            break;
        case kAID_WG_FwdFaceDown:
            anim = kAID_WA_FwdFaceDown;
            break;
        case kAID_WG_BwdFaceDown:
            anim = kAID_WA_BwdFaceDown;
            break;
        case kAID_WG_FwdFaceUp:
            anim = kAID_WA_FwdFaceUp;
            break;
        case kAID_WG_BwdFaceUp:
            anim = kAID_WA_BwdFaceUp;
            break;
        case kAID_WGI_FwdFaceDown:
            anim = kAID_WA_FwdFaceDown;
            break;
        case kAID_WGI_BwdFaceDown:
            anim = kAID_WA_BwdFaceDown;
            break;
        case kAID_WGI_FwdFaceUp:
            anim = kAID_WA_FwdFaceUp;
            break;
        case kAID_WGI_BwdFaceUp:
            anim = kAID_WA_BwdFaceUp;
            break;
        }
    } else {
        anim = kAID_WA_NB_FwdFaceDown;
    }
    if (anim != current) {
        RiderAnim->play(anim, false, -1.0f);
        chooseTumbleAnimRate();
    }
}

void cWipeoutControl::playWipeoutGroundAnim()
{
    tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID anim = current;
    bool riderOriented = !UseBoardOrientation;
    if (riderOriented) {
        switch (current) {
        case kAID_WA_RollRight:
            anim = kAID_WG_RollRight;
            break;
        case kAID_WA_RollLeft:
            anim = kAID_WG_RollLeft;
            break;
        case kAID_WA_RollFwd:
            anim = kAID_WG_RollFwd;
            break;
        case kAID_WA_RollBwd:
            anim = kAID_WG_RollBwd;
            break;
        case kAID_WA_CartFwd:
            anim = kAID_WG_CartFwd;
            break;
        case kAID_WA_CartBwd:
            anim = kAID_WG_CartBwd;
            break;
        case kAID_WA_FwdFaceDown:
            anim = kAID_WG_FwdFaceDown;
            break;
        case kAID_WA_BwdFaceDown:
            anim = kAID_WG_BwdFaceDown;
            break;
        case kAID_WA_FwdFaceUp:
            anim = kAID_WG_FwdFaceUp;
            break;
        case kAID_WA_BwdFaceUp:
            anim = kAID_WG_BwdFaceUp;
            break;
        case kAID_WGI_FwdFaceDown:
            anim = kAID_WG_FwdFaceDown;
            break;
        case kAID_WGI_BwdFaceDown:
            anim = kAID_WG_BwdFaceDown;
            break;
        case kAID_WGI_FwdFaceUp:
            anim = kAID_WG_FwdFaceUp;
            break;
        case kAID_WGI_BwdFaceUp:
            anim = kAID_WG_BwdFaceUp;
            break;
        }
    } else {
            anim = kAID_WG_NB_FwdFaceDown;
    }
    if (anim != current) {
        RiderAnim->play(anim, false, -1.0f);
        chooseTumbleAnimRate();
    }
}

void cWipeoutControl::playWipeoutAirRecoverAnim()
{
    tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID anim = current;
    switch (current) {
    case kAID_WA_RollRight:
        anim = kAID_WAR_FromRollRight;
        break;
    case kAID_WA_RollLeft:
        anim = kAID_WAR_FromRollLeft;
        break;
    case kAID_WA_RollFwd:
        anim = kAID_WAR_FromRollFwd;
        break;
    case kAID_WA_RollBwd:
        anim = kAID_WAR_FromRollBwd;
        break;
    case kAID_WA_CartFwd:
        anim = kAID_WAR_FromCartFwd;
        break;
    case kAID_WA_CartBwd:
        anim = kAID_WAR_FromCartBwd;
        break;
    case kAID_WA_FwdFaceDown:
        anim = kAID_WAR_FromFwdFaceDown;
        break;
    case kAID_WA_BwdFaceDown:
        anim = kAID_WAR_FromBwdFaceDown;
        break;
    case kAID_WA_FwdFaceUp:
        anim = kAID_WAR_FromFwdFaceUp;
        break;
    case kAID_WA_BwdFaceUp:
        anim = kAID_WAR_FromBwdFaceUp;
        break;
    }
    if (anim != current) {
        RiderAnim->play(anim, false, -1.0f);
    }
}

void cWipeoutControl::playWipeoutGroundRecoverAnim()
{
    tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    tAIAnimID anim = current;
    switch (current) {
    case kAID_WG_RollRight:
        anim = kAID_WGR_FromRollRight;
        break;
    case kAID_WG_RollLeft:
        anim = kAID_WGR_FromRollLeft;
        break;
    case kAID_WG_RollFwd:
        anim = kAID_WGR_FromRollFwd;
        break;
    case kAID_WG_RollBwd:
        anim = kAID_WGR_FromRollBwd;
        break;
    case kAID_WG_CartFwd:
        anim = kAID_WGR_FromCartFwd;
        break;
    case kAID_WG_CartBwd:
        anim = kAID_WGR_FromCartBwd;
        break;
    case kAID_WG_FwdFaceDown:
        anim = kAID_WGR_FromFwdFaceDown;
        break;
    case kAID_WG_BwdFaceDown:
        anim = kAID_WGR_FromBwdFaceDown;
        break;
    case kAID_WG_FwdFaceUp:
        anim = kAID_WGR_FromFwdFaceUp;
        break;
    case kAID_WG_BwdFaceUp:
        anim = kAID_WGR_FromBwdFaceUp;
        break;
    case kAID_WGI_FwdFaceDown:
        anim = kAID_WGR_FromFwdFaceDown;
        break;
    case kAID_WGI_BwdFaceDown:
        anim = kAID_WGR_FromBwdFaceDown;
        break;
    case kAID_WGI_FwdFaceUp:
        anim = kAID_WGR_FromFwdFaceUp;
        break;
    case kAID_WGI_BwdFaceUp:
        anim = kAID_WGR_FromBwdFaceUp;
        break;
    }
    if (anim != current) {
        RiderAnim->play(anim, false, -1.0f);
    }
}

// Starts the stuck clip from where the rider lies now: moves the rider by the clip's hip pose relative to its root,
// and turns the animation the other way by the same amount so the body stays where it is.
void cWipeoutControl::playWipeoutStuckAnim()
{
    tAIAnimID anim = kAID_WS_NB_FwdFaceDown;
    if (!isYardsale()) {
        anim = kAID_WS_FwdFaceDown;
    }
    tAnimBlendFrame frame = RiderAnim->getAIAnimFrame(anim, 0.0f, D_004A4C08);
    tPose root = AnimModel->getFrameRoot(frame, 0);
    tPose hip;
    hip.P = AnimModel->getBoneOffset(HipSkelIndex);
    hip.Q = AnimModel->getBoneQuaternion(HipSkelIndex);
    tPose offset = hip * root.invert();
    Orientation = Orientation * offset;
    updateOrientationImplicit();
    RiderAnim->changeOrientationOffset(offset.invert());
    RiderAnim->play(anim, false, -1.0f);
}

void cWipeoutControl::playWipeoutGroundImpactAnim()
{
    switch (RiderAnim->getCurrentAnimID(kSEQR_Body)) {
    case kAID_WA_FwdFaceDown:
        RiderAnim->play(kAID_WGI_FwdFaceDown, false, -1.0f);
        break;
    case kAID_WA_BwdFaceDown:
        RiderAnim->play(kAID_WGI_BwdFaceDown, false, -1.0f);
        break;
    case kAID_WA_FwdFaceUp:
        RiderAnim->play(kAID_WGI_FwdFaceUp, false, -1.0f);
        break;
    case kAID_WA_BwdFaceUp:
        RiderAnim->play(kAID_WGI_BwdFaceUp, false, -1.0f);
        break;
    case kAID_WA_NB_FwdFaceDown:
        RiderAnim->play(kAID_WGI_NB_FwdFaceDown, false, -1.0f);
        break;
    }
}

float cWipeoutControl::chooseTumbleAnimRate()
{
    const t4Vector& angVel = RiderHandler->getRiderAngVel();
    float totalTime = RiderAnim->getCurrentAnimSequence(kSEQR_Body)->getTotalTime(0);
    float rate = bracket(0.5f, ~angVel * totalTime * (1.0f / (EA::Math::kPi * 2.0f)), 2.0f);
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlide ||
        RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlideNoBoard) {
        RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(1.0f);
    } else if (RecoverPercent >= 1.0f || isPastFinishLine()) {
        RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(ps2_max(rate, 2.0f));
    } else {
        RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(rate);
    }
    return rate;
}

void cWipeoutControl::loseFocus(eControlState next)
{
    if (AITick() % 2 == 0) {
        if (isHuman()) {
            flagEventReaction(kREACT_Neg, 0.0f);
        }
        cAudioInterface::bxAudio()->PlayWipeoutEndSpeech(this);
    }
}

} // namespace ssx::online::ssx3::game
