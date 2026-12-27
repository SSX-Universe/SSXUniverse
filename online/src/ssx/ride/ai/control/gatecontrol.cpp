// Copied from SSX (2000)'s decomp (ai/control/gatecontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "camera/camera.h"
#include "ai/riderplayer.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Gets up when the race is on.
void cSitAndWaitControl::update(const tControlCmd& cmd)
{
    cGame* game = gApplication.getGame();
    tAIState state = game->AI->CurrentAIState;
    ASSERT(state != AIS_PreRace); // leaves the unused load of 1 in the branch's delay slot
    ASSERT(game);
    if (state == AIS_Race) {
        if (ViewIndex >= 0) {
            game->getView(ViewIndex)->Camera->startScript("RaceStarted2");
        }
        RiderAnim->play(kAID_SG_FREERIDEGU, 0, kClipPoint_Start);
        setMotionState(MS_WipeoutRecover);
        setControlState(CS_GetupFromSit);
    }
}

// Rides off when he is up.
void cGetupFromSitControl::update(const tControlCmd& cmd)
{
    cRiderAnim* player = RiderAnim;
    int anim = player->CurrentAnimID;
    if (anim == kAID_RL_BASECYCLEFAST || anim == kAID_J_2GO || player->isClipFinished()) {
        if (anim != kAID_J_2GO) {
            RiderAnim->play(kAID_J_2GO, 0, kClipPoint_Start);
        }
        setControlState(CS_Cruise);
        setMotionState(MS_Ground);
        Velocity += Forward * 416.66666f;
        Speed = ~Velocity;
    } else {
        Velocity[0] = 0.0f;
        Velocity[1] = 0.0f;
        Velocity[2] = 0.0f;
        Speed = 0.0f;
    }
    Lean.clear();
    Crouch.clear();
    Brake.clear();
}

// Runs the camera's script for the start.
void cGate2BaseControl::gainFocus(int previous)
{
    if (ViewIndex >= 0) {
        {
            cBxCamera* camera = gApplication.getGame()->getView(ViewIndex)->Camera;
            camera->startScript("RaceStarted");
        }
    }
}

// Rides on when the start has played.
void cGate2BaseControl::update(const tControlCmd& cmd)
{
    if (RiderAnim->CurrentAnimID != kAID_G_GATE2BASE) {
        setMotionState(MS_Ground);
        setControlState(CS_Cruise);
    }
}

// Starts to measure how he rocks.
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
    float target = 0.5f - cmd.GateCmd.getAnticipate() * 0.5f;
    KneeOffset = getStartGateKneeOffset();
    float rate = (Entry->Stats[kAbility_GateStart] * 0.71808594f * (1.0f / 255.0f) + 0.4875571f) * 4.437673f;
    float difference = EA::Math::fAbs(target - GateRock.X);
    GateRock.RateSlide(target, rate * (difference < 0.2146618f ? 0.2146618f : difference));
    GateRock.update();
    float current = GateRock.X;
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

// The speed he starts with: more the further he swung, if the gate opens while he still swings; a fixed one if he is
// holding still by then.
void cGateAnticipateControl::loseFocus(int next)
{
    LaunchAmount = 555.55554f;
    if (GateRock.Z < 0.5f && HeldAtExtremeSec < 1.0f / 150.0f) {
        LaunchAmount = (CurThrustMax - CurThrustMin) * 2024.8037f * (1.0f - GateRock.X) / (HeldAtExtremeSec + 1.0f);
        if (LaunchAmount < 0.0f) {
            LaunchAmount = 0.0f;
        }
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// Pushes off, as well as the rider's gate ability lets him.
void cGateLaunchControl::update(const tControlCmd& cmd)
{
    int anim = RiderAnim->CurrentAnimID;
    KneeOffset = getStartGateKneeOffset();
    float scale = Entry->Stats[kAbility_GateStart] * 0.71808594f * (1.0f / 255.0f) + 0.4875571f;
    if (anim == kAID_G_GATESTART) {
        RiderAnim->play(kAID_GateLaunch, 0, kClipPoint_Start);
        GateRock.RateSlide(1.0f, scale * 4.437673f * 0.2146618f);
    } else if (anim != 1) {
        setMotionState(MS_Ground);
        setControlState(CS_Gate2Base);
        Velocity = Forward * (scale * LaunchAmount);
        Speed = ~Velocity;
    }
    GateRock.update();
}

// Starts to let go of the brake.
void cNaturalAirControl::gainFocus(int previous)
{
    Brake.RateSlide(0.0f, 4.0f);
    StartLean = Lean.X;
    ASSERT(RailslideMode);
}
} // namespace ssx::online::ssx1::ride
