// Copied from SSX Tricky's decomp (ai/control/gatecontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "ai/boarderhandler.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void cSitAndWaitControl::update(const tControlCmd& cmd)
{
    cGame* game = cAppMan::TheAppMan->Game;
    if (game->AI->CurrentAIState == AIS_Race) {
        if (ViewIndex >= 0) {
            game->getViewCamera(ViewIndex)->startScript("RaceStarted2", 0);
        }
        RiderAnim.play(kAID_SG_FREERIDEGU, 0, PLAY_FROM_START);
        setMotionState(MS_WipeoutRecover);
        setControlState(CS_GetupFromSit);
    }
}

void cGetupFromSitControl::update(const tControlCmd& cmd)
{
    int id = RiderAnim.getCurrentAnimID(kSEQR_Body);
    if (id == kAID_RL_BASECYCLEFAST || id == kAID_J_2GO || RiderAnim.isCurrentAnimEndFlag(kSEQR_Body)) {
        if (id != kAID_J_2GO) {
            RiderAnim.play(kAID_J_2GO, 0, PLAY_FROM_START);
        }
        setControlState(CS_Cruise);
        setMotionState(MS_Ground);
        cBoarder* rider = this;
        rider->Velocity += rider->Forward * kph2cps(15.0f);
    } else {
        Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    }
    cBoarder* rider = this;
    rider->Crouch.clear();
    rider->Brake.clear();
}

void cGate2BaseControl::gainFocus(int previous)
{
    if (ViewIndex >= 0) {
        cAppMan::TheAppMan->Game->getViewCamera(ViewIndex)->startScript("RaceStarted", 0);
    }
}

void cGate2BaseControl::update(const tControlCmd& cmd)
{
    setupBoostWarp(cmd.CruiseCmd.BoostHeld, cmd.CruiseCmd.BoostPressed);
    setupLean(cmd.CruiseCmd.getCruiseTurn());
    playPunchAnim(cmd.CruiseCmd.getShoveSide(), cmd.CruiseCmd.getShoveFwd());
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(kResetHeight);
    } else if (RiderAnim.getCurrentAnimID(kSEQR_Body) != kAID_G_GATE2BASE) {
        setMotionState(MS_Ground);
        setControlState(CS_Cruise);
    }
}

void cGateAnticipateControl::gainFocus(int previous)
{
    HeldAtExtremeSec = 0.0f;
    CurThrustMin = 0.0f;
    CurThrustMax = 0.0f;
}

// Rocks back and forth in the gate with the stick, and keeps the last two ends (SSX 3's cGateControl::doGateRock).
void cGateAnticipateControl::update(const tControlCmd& cmd)
{
    float previous = GateRock.X;
    float highest = RiderAnim.getCurrentAnimMarkTime(1, kSEQR_Body);
    float target;
    if (cmd.GateCmd.getAnticipate() > 0.0f) {
        target = highest;
    } else if (cmd.GateCmd.getAnticipate() < 0.0f) {
        target = 0.0f;
    } else {
        target = highest * 0.5f;
    }
    KneeOffset = getStartGateKneeOffset();
    cBoarder* rider = this;
    float rate = scaleAbility(rider->Entry->Stats[kAbility_GateStart], 0.71808594f, 0.4875571f) * 4.437673f;
    float difference = EA::Math::fAbs(target - rider->GateRock.X);
    rider->GateRock.RateSlide(target, rate * (difference < 0.2146618f ? 0.2146618f : difference));
    rider->GateRock.update();
    float current = rider->GateRock.X;
    if (previous == current) {
        HeldAtExtremeSec += TICK_DT;
    } else {
        HeldAtExtremeSec = 0.0f;
        if (previous < current) {
            CurThrustMax = current;
        } else {
            CurThrustMin = current;
        }
    }
}

void cGateAnticipateControl::loseFocus(int next)
{
    cBoarder* rider = this;
    rider->LaunchAmount = kph2cps(20.0f);
    if (rider->GateRock.Z < 0.5f && HeldAtExtremeSec < 1.0f / 150.0f) {
        rider->LaunchAmount = (CurThrustMax - CurThrustMin) * 2024.8037f * (1.0f - rider->GateRock.X) /
            (HeldAtExtremeSec + 1.0f);
        if (rider->LaunchAmount < kph2cps(20.0f)) {
            rider->LaunchAmount = kph2cps(20.0f);
        }
    }
}

void cGateLaunchControl::gainFocus(int previous)
{
    GateRock.RateSlide(1.0f,
                       scaleAbility(Entry->Stats[kAbility_GateStart], 0.71808594f, 0.4875571f) * 4.437673f * 0.2146618f);
}

void cGateLaunchControl::update(const tControlCmd& cmd)
{
    GateRock.update();
    if (~Velocity == 0.0f) {
        if (GateRock.X >= RiderAnim.getCurrentAnimMarkTime(2, kSEQR_Body)) {
            Velocity = Forward * (scaleAbility(Entry->Stats[kAbility_GateStart], 0.71808594f, 0.4875571f) * LaunchAmount);
            setMotionState(MS_Ground);
        }
    }
    if (GateRock.X == 1.0f) {
        if (MotionState != MS_Ground) {
            setMotionState(MS_Ground);
        }
        RiderAnim.play(kAID_G_GATE2BASE, 0, PLAY_FROM_START);
        setControlState(CS_Gate2Base);
    }
    KneeOffset = getStartGateKneeOffset();
}

} // namespace ssx::online::tricky::ride
