// Copied from SSX 3 (the decomp's src/ai/control/handplantcontrol.cpp).
#include "common.h"
#include "outside.h"
#include "ai/control/handplantcontrol.h"
#include "intersect/intersectinfo.h"
#include "object/spline3d.h"
#include "eamath.h"
#include "ai/rideranim.h"
#include "ai/ridermetrix.h"
#include "ai/airpredictor.h"
#include "animation/animsequencer.h"
#include "confman/cmphysics.h"

namespace ssx::online::ssx3::game {

// kHandplantAnim: the animation each handplant mode starts with, by handplant type. Placeholder struct name (no PSP
// struct for this table).
struct tHandplantAnim {
    /* 0x0 */ tAIAnimID Anim;
    /* 0x4 */ bool TurnRound; // playHandplantAnim turns the rider round first
};
extern const tHandplantAnim kHandplantAnim[][2];

void cHandplantControl::gainFocus(eControlState prev)
{
    {
        cRider* rider = this;
        rider->AnimLean.Rate = 3.0f * TICK_DT;
        rider->AnimLean.Terminus = 0.0f;
    }
    {
        cRider* rider = this;
        rider->Lean.Rate = 3.0f * TICK_DT;
        rider->Lean.Terminus = 0.0f;
    }
    HandplantMode = kHM_Enter;
    cAudioInterface::bxAudio()->HandPlantSound(this);
    // The entry animation is stretched to take EnterSec.
    RiderAnim->FrameRateFactor =
        RiderAnim->getAIAnimDuration(kHandplantAnim[HandplantMode][HandplantType].Anim) / EnterSec;
    playHandplantAnim(static_cast<eHandplantMode>(HandplantMode), HandplantType);
    RiderAnim->FrameRateFactor = 1.0f;
    CurBalance = 0.0f;
    RiderAnim->blendOutAll(kSEQR_Graft, 0.33f);
    RiderAnim->blendOutAll(kSEQR_GraftCycle, 0.33f);
}

void cHandplantControl::init(float enterSec, const tIntersectInfo& info, bool isToeside)
{
    EnterSec = enterSec;
    HandplantType = isToeside ? kHT_TS : kHT_HS;
    IsMissedHandplant = ~Velocity > 2222.2222f; // kph2cps(80) in the PSP build
    IsRailSpline = info.Spline != 0 && (info.Spline->m_iFlags & 1);
}

// Enter: once the entry animation ends, balance (holding the handplant) or reflect. Balance: the stick tilts the
// rider; letting go (or tipping over) picks an exit. Exit: back to the air or the ground when the animation ends.
void cHandplantControl::update(const tHandplantCmd& cmd)
{
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (HandplantMode == kHM_Enter) {
        if (!RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
            return;
        }
        if (cmd.Handplant && !IsMissedHandplant) {
            HandplantMode = kHM_Balance;
            flagEventBoostPowerUp(RiderMetrix->evHandplantStart(kTN_HANDPLANT_BAL), 1);
        } else {
            HandplantMode = kHM_TransitionReflect;
            flagEventBoostPowerUp(RiderMetrix->evHandplantStart(kTN_HANDPLANT_TRANS), 1);
        }
        playHandplantAnim(static_cast<eHandplantMode>(HandplantMode), HandplantType);
        EnterSec = 0.0f;
        return;
    }
    if (HandplantMode == kHM_Balance) {
        float dt = TimeWarp * TICK_DT;
        EnterSec += dt;
        if (cmd.Handplant && fabsf(HandplantTilt.Value) < 1.0f) {
            float balance = cmd.getHandplantBalance();
            if (IsRidingFakie) {
                balance = -balance;
            }
            if (HandplantType == kHT_TS) {
                balance = -balance;
            }
            HandplantBalance.RateSlide(balance, dt * 5.0f);
            float tilt = CurBalance = rateslide(CurBalance, balance, dt * 3.0f);
            if (tilt < 0.0f) {
                tilt = -1.0f;
            } else if (0.0f < tilt) {
                tilt = 1.0f;
            } else {
                if (cfm_sav::Physics_Handplant_kHPTimeToEasy < EnterSec || HandplantTilt.Value != 0.0f) {
                    tilt = 1.0f;
                    if (HandplantTilt.Value < 0.0f) {
                        tilt = -1.0f;
                    }
                }
            }
            // The tilt rate blends from slow to fast as the tilt grows, and both speed up over the first five seconds.
            float t = ps2_min((EnterSec * 0.1999913156f), 1.0f);
            float slow = t * 4.0f + (1.0f - t);
            float fast = t * 5.5f + (1.0f - t) * 1.5f;
            float a = EA::Math::fAbs(HandplantTilt.Value);
            HandplantTilt.RateSlide(tilt, (fast * a + slow * (1.0f - a)) * dt);
            return;
        }
        if (IsRailSpline && fabsf(HandplantTilt.Value) < 0.25f) {
            HandplantMode = kHM_ExitBalanceCenter;
        } else if (HandplantTilt.Value < -0.05f) {
            HandplantMode = kHM_ExitBalanceThrough;
        } else {
            HandplantMode = kHM_ExitBalanceReflect;
        }
        doLeanPoseAdjust(Orientation);
        updateOrientationImplicit();
        Lean.Set(0.0f);
        TiltBwd.Set(0.0f);
        HandplantTilt.Set(0.0f);
        playHandplantAnim(static_cast<eHandplantMode>(HandplantMode), HandplantType);
        return;
    }
    if (getMotionState() == MS_Handplant) {
        flagEventBoostPowerUp(RiderMetrix->evHandplantEnd(), 1);
        setMotionState(MS_Air);
    }
    if (RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(1)) {
        if (checkRailBoardCollisions()) {
            return;
        }
        if (getMotionState() == MS_Ground) {
            RiderAnim->play(kAID_LandNormal, false, -1.0f);
            setControlState(CS_Cruise);
            return;
        }
    } else if (getMotionState() == MS_Air) {
        int state = AirPredictor->SimState;
        bool predicting = state == 1 || state == 3;
        if (predicting) {
            float airTime = AirPredictor->TotalAirTime - AirPredictor->CurAirTime;
            if (0.0f < airTime) {
                cAnimSequence* sequence = RiderAnim->getCurrentAnimSequence(kSEQR_Body);
                float scale = (sequence->getTotalTime(0) - sequence->getTime(0)) / airTime;
                sequence->setTimeScale(bracket(0.5f, scale, 2.0f));
            }
        }
    }
    if (!RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
        return;
    }
    if (getMotionState() == MS_Air) {
        RiderAnim->play(kAID_AirCycle, false, -1.0f);
        setControlState(CS_NaturalAir);
    } else {
        RiderAnim->play(kAID_LandNormal, false, -1.0f);
        setControlState(CS_Cruise);
    }
}

void cHandplantControl::loseFocus(eControlState next)
{
    HandplantMode = kHM_None;
    cRider* rider = this;
    rider->HandplantBalance.Rate = 3.0f * TICK_DT;
    rider->HandplantBalance.Terminus = 0.0f;
}

// The half turn is built as the PSP build does: a t3Vector of the up axis, then tQuaternion(float, const t3Vector&).
void cHandplantControl::playHandplantAnim(eHandplantMode mode, cHandplantControlState::eHandplantType type)
{
    if (kHandplantAnim[mode][type].TurnRound) {
        // Half a turn about the up axis.
        tquat orientation = tQuaternion(0.0f, t3Vector(getUp())) * Orientation.Q;
        Orientation.Q = orientation;
        updateOrientationImplicit();
        RiderAnim->changeHeadingOffset(EA::Math::kPi);
    }
    RiderAnim->play(kHandplantAnim[mode][type].Anim, false, -1.0f);
}

const tHandplantAnim kHandplantAnim[][2] = {{{kAID_Invalid, false}, {kAID_Invalid, false}}, {{kAID_HPHS_Into, false}, {kAID_HPTS_Into, false}}, {{kAID_HPHS_Balance, false}, {kAID_HPTS_Balance, false}}, {{kAID_HPHS_TransReflect, true}, {kAID_HPTS_TransReflect, true}}, {{kAID_HPHS_ExitBalanceThrough, false}, {kAID_HPTS_ExitBalanceThrough, false}}, {{kAID_HPHS_ExitBalanceReflect, true}, {kAID_HPTS_ExitBalanceReflect, true}}, {{kAID_HPHS_ExitBalanceThrough, false}, {kAID_HPTS_ExitBalanceThrough, false}}};

} // namespace ssx::online::ssx3::game
