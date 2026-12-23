// Copied from SSX 3 (the decomp's src/ai/control/gatecontrol.cpp).
#include "common.h"
#include "outside.h"
#include "ai/control/gatecontrol.h"
#include "eamath.h"
#include "ai/rideranim.h"

namespace ssx::online::ssx3::game {

// Gate anticipation tuning (doGateRock and doGateLaunch; the PSP has them as file constants too).
static const float kMaxAnticipate = 0.62f;
static const float kMinAnticipateDiff = 0.2f;
static const float kAnticipateRateScale = 4.5f;

void cGateControl::gainFocus(eControlState prev)
{
    IsRidingFakie = IsGoofyStance;
    RiderAnim->reset();
    RiderAnim->setIsFlipped(IsRidingFakie);
    RiderAnim->setHeadingOffset(IsRidingFakie ? EA::Math::kPi : 0.0f);
    if (GateState == kGS_Sit) {
        RiderAnim->play(kAID_SitCycle, false, -1.0f);
    } else {
        RiderAnim->play(kAID_GateRock, false, -1.0f);
        GateState = kGS_GateRock;
    }
    GateAnticipate = 0.0f;
    HeldAtExtremeSec = 0.0f;
    CurThrustMin = 0.0f;
    CurThrustMax = 0.0f;
}

void cGateControl::update(const tGateCmd& cmd)
{
    setupBoostWarp(false, false);
    switch (GateState) {
    case kGS_GateRock:
        doGateRock(cmd);
        break;
    case kGS_GateLaunch:
        doGateLaunch(cmd);
        break;
    case kGS_Sit:
        doSit(cmd);
        break;
    case kGS_GetupFromSit:
        doGetupFromSit(cmd);
        break;
    }
}

bool cGateControl::isLaunchAllowed()
{
    cAI* ai = SSXApp->getGame()->getAI();
    bool allowed = false;
    if (ai->getAIState() == AIS_Race) {
        allowed = ai->getRaceTimeElapsed() >= getLaunchDelaySecs();
    }
    return allowed;
}

bool cGateControl::isForceLaunch()
{
    if (SSXApp->getGame()->getAI()->getAIState() == AIS_Race) {
        return true;
    }
    if (PostFinishSec >= 0.0f) {
        return true;
    }
    return false;
}

void cGateControl::doSit(const tGateCmd& cmd)
{
    if (isLaunchAllowed() && isForceLaunch()) { // ONLINE: it is a race, so when that begins, not when they push ahead
        RiderAnim->play(kAID_SitToCruiseFwd, false, -1.0f);
        GateState = kGS_GetupFromSit;
    }
}

void cGateControl::doGetupFromSit(const tGateCmd& cmd)
{
    setupCrouchBrake(1.0f, 0.0f);
    if (RiderAnim->getCurrentAnimID(kSEQR_Body) == kAID_SitToCruiseFwd) {
        if (getMotionState() == MS_Static && RiderAnim->getCurrentAnimFramePercent(kSEQR_Body) > 0.5f) {
            Velocity = getFront() * 555.55554f; // kph2cps(20) in the PSP build
            setMotionState(MS_Ground);
        }
    } else {
        if (getMotionState() == MS_Air) {
            setControlState(CS_NaturalAir);
        } else {
            setControlState(CS_Cruise);
        }
        GateState = kGS_GateRock;
    }
}

void cGateControl::doGateRock(const tGateCmd& cmd)
{
    float prevAnticipate = GateAnticipate;
    float target;
    if (cmd.getAnticipate() > 0.0f) {
        target = kMaxAnticipate;
    } else if (cmd.getAnticipate() < 0.0f) {
        target = 0.0f;
    } else {
        target = kMaxAnticipate * 0.5f;
    }
    {
        cRider* rider = this;
        float knee = rider->getStartGateKneeOffset();
        rider = this;
        // KneeOffset.Set(knee) in the PSP build; the inline call doesn't reproduce retail's schedule
        rider->KneeOffset.Terminus = knee;
        rider->KneeOffset.Value = knee;
        rider->KneeOffset.Rate = 0.0f;
    }
    float diff = EA::Math::fAbs(target - GateAnticipate);
    float rate = kAnticipateRateScale * (kMinAnticipateDiff <= diff ? diff : kMinAnticipateDiff);
    GateAnticipate = rateslide(GateAnticipate, target, rate * TICK_DT);
    HeldAtExtremeSec += TICK_DT;
    if (prevAnticipate != GateAnticipate) {
        HeldAtExtremeSec = 0.0f;
        if (prevAnticipate < GateAnticipate) {
            CurThrustMax = GateAnticipate;
        } else {
            CurThrustMin = GateAnticipate;
        }
    }
    if (isLaunchAllowed() && isForceLaunch()) {
        float speed = 0.0f;
        if (target > 0.5f && HeldAtExtremeSec < 0.4f) {
            // kph2cps(73) in the PSP build
            speed = 2027.7778f * (CurThrustMax - CurThrustMin) * (1.0f - GateAnticipate) / (HeldAtExtremeSec + 1.0f);
        }
        if (speed < 555.55554f) { // kph2cps(20)
            speed = 555.55554f;
        }
        CurThrustMax = speed;
        GateState = kGS_GateLaunch;
    }
}

void cGateControl::doGateLaunch(const tGateCmd& cmd)
{
    {
        cRider* rider = this;
        float knee = rider->getStartGateKneeOffset();
        rider = this;
        // KneeOffset.Set(knee) in the PSP build (see doGateRock)
        rider->KneeOffset.Terminus = knee;
        rider->KneeOffset.Value = knee;
        rider->KneeOffset.Rate = 0.0f;
    }
    GateAnticipate = rateslide(GateAnticipate, 1.0f, kAnticipateRateScale * kMinAnticipateDiff * TICK_DT);
    setupCrouchBrake(1.0f, 0.0f);
    if (getMotionState() == MS_Static && GateAnticipate >= kMaxAnticipate) {
        Velocity = getFront() * CurThrustMax;
        setMotionState(MS_Ground);
    }
    if (GateAnticipate == 1.0f) {
        RiderAnim->play(kAID_CruiseCrouch, false, -1.0f);
        if (getMotionState() == MS_Air) {
            setControlState(CS_NaturalAir);
        } else {
            setControlState(CS_Cruise);
        }
    }
}

} // namespace ssx::online::ssx3::game
