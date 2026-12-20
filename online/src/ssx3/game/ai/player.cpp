// Copied from SSX 3 (the decomp's src/ai/player.cpp).
#include "common.h"
#include "replay/replaycache.h"
#include "eamath.h"
#include "outside.h"
#include "ai/player.h"
#include "input/input.h"
#include "ai/computer.h"
#include "ai/control/handplantcontrol.h"
#include "ai/control/gatecontrol.h"
#include "ai/control/boardpresscontrol.h"
#include "ai/control/spincontrol.h"
#include "ai/control/prewindcontrol.h"
#include "ai/control/naturalaircontrol.h"
#include "ai/control/bumpcontrol.h"
#include "ai/control/ubergrindcontrol.h"
#include "ai/control/railslidecontrol.h"
#include "ai/control/finishlinecontrol.h"

namespace ssx::online::ssx3::game {

// Decays the two rumble levels one tick and drives the two actuators of the pad from them. The g++ >? operator
// keeps the operand order of retail's max.s, which EA::Math::fMax does not here.
void updateRumble(float* rumble, cPadDevice* pad, bool on)
{
    if (!on) {
        rumble[0] = rumble[1] = 0.0f;
        pad->clearAllVibrations();
    } else {
        float keep = tickKeep(0.91333336f);
        float impact = rumble[0] * keep - 18.518518f * ((1.0f - keep) / (1.0f - 0.91333336f));
        float level = 0.0f;
        if (0.0f <= impact) {
            level = impact;
        }
        rumble[0] = level;
        rumble[1] *= tickKeep(0.99166667f);
        if (pad->numActuators() == 2) {
            pad->setActuator(0, ps2_max((ps2_max(((rumble[1] - 0.5f) * 0.01f), ((rumble[0] - 2.0f) / 972.22223f))), 0.0f));
            pad->setActuator(1, ps2_max((ps2_max(((rumble[1] - 70.0f) * 0.00625f), ((rumble[0] - 100.0f) / 5000.0f))), 0.0f));
        }
    }
}

cPlayer::cPlayer()
{
    Pad = 0;
    UnknownDFC = 0.0f;
    UnknownE00 = 0.0f;
    Human = true;
    ReplayCache = SSXApp->getGame()->getReplay()->addCache();
}

cPlayer::cPlayer(bool human)
{
    Input = 0;
    Pad = 0;
    UnknownDFC = 0.0f;
    UnknownE00 = 0.0f;
    ReplayCache = 0;
    if (human) {
        Human = true;
        ReplayCache = SSXApp->getGame()->getReplay()->addCache();
    }
}

// Gives the replay cache back; g++ then destroys the effect and motion bases and the shared cRider.
cPlayer::~cPlayer()
{
    if (!ReplayCache) return;
    SSXApp->getGame()->getReplay()->removeCache(ReplayCache);
}

int cPlayer::getGrabHeld()
{
    if (Input->getState(kIS_Trick1)) {
        return 0;
    }
    if (Input->getState(kIS_Trick2)) {
        return 1;
    }
    if (Input->getState(kIS_Trick3)) {
        return 2;
    }
    if (Input->getState(kIS_Trick4)) {
        return 3;
    }
    if (Input->getState(kIS_Trick5)) {
        return 4;
    }
    if (Input->getState(kIS_Trick6)) {
        return 5;
    }
    if (Input->getState(kIS_Trick7)) {
        return 6;
    }
    if (Input->getState(kIS_Trick8)) {
        return 7;
    }
    if (Input->getState(kIS_Trick9)) {
        return 8;
    }
    if (Input->getState(kIS_Trick10)) {
        return 9;
    }
    if (Input->getState(kIS_Trick11)) {
        return 10;
    }
    if (Input->getState(kIS_Trick12)) {
        return 11;
    }
    if (Input->getState(kIS_Trick13)) {
        return 12;
    }
    if (Input->getState(kIS_Trick14)) {
        return 13;
    }
    if (Input->getState(kIS_Trick15)) {
        return 14;
    }
    return -1;
}

int cPlayer::getUberGrindHeld()
{
    if (Input->getState(kIS_UberGrind1)) {
        return 0;
    }
    if (Input->getState(kIS_UberGrind2)) {
        return 1;
    }
    if (Input->getState(kIS_UberGrind3)) {
        return 2;
    }
    if (Input->getState(kIS_UberGrind4)) {
        return 3;
    }
    return -1;
}

// cRider slot 16 (0x4583A8): stops the pad rumble.
void cPlayer::vibrationReset()
{
    UnknownE00 = 0.0f;
    UnknownDFC = 0.0f;
}

// cRider slot 17 (0x4583A8): a wipeout hit the ground at this speed; keeps the largest.
void cPlayer::vibrationBump(float speed)
{
    UnknownDFC = EA::Math::fMax(speed, UnknownDFC);
}

// cRider slot 18 (0x4583A8): the get-up rumble.
void cPlayer::vibrationRumble(float amount)
{
    UnknownE00 = amount;
}

// cRider slot 19 (0x4583A8): passes the rumble to the pad. It stays off while a replay plays back.
void cPlayer::vibrationUpdate()
{
    if (Pad) {
        bool on = false;
        cBENewPlayerInterface* players = static_cast<cBENewPlayerInterface*>(cBE::getBE()->getInterface(kInt_Newplayer));
        if (players->getUseDualShock(getAIIndex())) {
            on = !SSXApp->getGame()->getReplay()->isPlayback();
        }
        updateRumble(&UnknownDFC, Pad, on);
    }
}

// PORT: with the course shown mirrored (the mirror_mode setting), left on the pad is the rider's right. What is recorded
// for a replay is what the rider did, so it plays the same either way.
static inline float portSideValue(float value)
{
    return port_mirror_mode() ? -value : value;
}

// Reads the pad into this frame's command, packed for the rider's control state (buttons 1 bit, sticks 6 bits
// scaled by 31), and passes it to the replay recorder when there is one.
void cPlayer::getControlCmd(tControlCmd& cmd)
{
    MEM_fill(&cmd, 0, 8);
    switch (getControlState()) {
    case CS_Cruise: {
        tCruiseCmd& cruise = cmd.CruiseCmd;
        float k = 31.0f;
        cruise.Reset = Input->getState(kIS_ResetPath);
        cruise.Handplant = Input->getState(kIS_Handplant);
        cruise.JumpPressed = Input->getState(kIS_JumpPressed);
        cruise.JumpHeld = Input->getState(kIS_JumpHeld);
        cruise.BoostPressed = Input->getState(kIS_BoostPressed);
        cruise.BoostHeld = Input->getState(kIS_BoostHeld);
        cruise.AttackLeft = Input->getState(port_mirror_mode() ? kIS_AttackRight : kIS_AttackLeft);
        cruise.AttackRight = Input->getState(port_mirror_mode() ? kIS_AttackLeft : kIS_AttackRight);
        cruise.CruiseTurn = static_cast<int>(portSideValue(Input->getValue(kIS_CruiseTurn)) * k);
        cruise.CruiseCrouch = static_cast<int>(Input->getValue(kIS_CruiseCrouch) * k);
        cruise.CruiseBrake = static_cast<int>(Input->getValue(kIS_CruiseBrake) * k);
        cruise.BoardPress = static_cast<int>(Input->getValue(kIS_BoardPress) * k);
        break;
    }
    case CS_Handplant: {
        tHandplantCmd& handplant = reinterpret_cast<tHandplantCmd&>(cmd);
        handplant.Reset = Input->getState(kIS_ResetPath);
        handplant.Handplant = Input->getState(kIS_Handplant);
        handplant.HandplantBalance = static_cast<int>(portSideValue(Input->getValue(kIS_HandplantBalance)) * 31.0f);
        break;
    }
    case CS_BoardPress: {
        tBoardPressCmd& boardPress = reinterpret_cast<tBoardPressCmd&>(cmd);
        float k = 31.0f;
        boardPress.Reset = Input->getState(kIS_ResetPath);
        boardPress.BoostPressed = Input->getState(kIS_BoostPressed);
        boardPress.BoostHeld = Input->getState(kIS_BoostHeld);
        boardPress.JumpPressed = Input->getState(kIS_JumpPressed);
        boardPress.JumpHeld = Input->getState(kIS_JumpHeld);
        boardPress.OllieHeld = Input->getState(kIS_OllieHeld);
        boardPress.RailBalance = static_cast<int>(portSideValue(Input->getValue(kIS_RailBalance)) * k);
        boardPress.CruiseTurn = static_cast<int>(portSideValue(Input->getValue(kIS_CruiseTurn)) * k);
        boardPress.BoardPress = static_cast<int>(Input->getValue(kIS_BoardPress) * k);
        boardPress.BoardPivot = static_cast<int>(portSideValue(Input->getValue(kIS_BoardPivot)) * k);
        break;
    }
    case CS_Gate: {
        tGateCmd& gate = reinterpret_cast<tGateCmd&>(cmd);
        gate.Anticipate = static_cast<int>(Input->getValue(kIS_GateAnticipate) * 31.0f);
        break;
    }
    case CS_Railslide: {
        tRailslideCmd& railslide = reinterpret_cast<tRailslideCmd&>(cmd);
        float k = 31.0f;
        railslide.Reset = Input->getState(kIS_ResetPath);
        railslide.JumpPressed = Input->getState(kIS_JumpPressed);
        railslide.JumpHeld = Input->getState(kIS_JumpHeld);
        railslide.BoostPressed = Input->getState(kIS_BoostPressed);
        railslide.BoostHeld = Input->getState(kIS_BoostHeld);
        railslide.UberGrindID = getUberGrindHeld();
        railslide.RailBalance = static_cast<int>(portSideValue(Input->getValue(kIS_RailBalance)) * k);
        railslide.RailSpin = static_cast<int>(portSideValue(Input->getValue(kIS_RailSpin)) * k);
        railslide.BoardPress = static_cast<int>(Input->getValue(kIS_BoardPress) * k);
        break;
    }
    case CS_UberGrind: {
        tUberGrindCmd& uberGrind = reinterpret_cast<tUberGrindCmd&>(cmd);
        uberGrind.Reset = Input->getState(kIS_ResetPath);
        uberGrind.BoostPressed = Input->getState(kIS_BoostPressed);
        uberGrind.BoostHeld = Input->getState(kIS_BoostHeld);
        uberGrind.UberGrindID = getUberGrindHeld();
        uberGrind.RailBalance = static_cast<int>(portSideValue(Input->getValue(kIS_RailBalance)) * 31.0f);
        break;
    }
    case CS_Prewind: {
        tPrewindCmd& prewind = reinterpret_cast<tPrewindCmd&>(cmd);
        float k = 31.0f;
        prewind.Reset = Input->getState(kIS_ResetPath);
        prewind.JumpHeld = Input->getState(kIS_JumpHeld);
        prewind.BoostHeld = Input->getState(kIS_BoostHeld);
        prewind.PrewindSpin = static_cast<int>(portSideValue(Input->getValue(kIS_PrewindSpin)) * k);
        prewind.PrewindFlip = static_cast<int>(Input->getValue(kIS_PrewindFlip) * k);
        prewind.PrewindTurn = static_cast<int>(portSideValue(Input->getValue(kIS_PrewindTurn)) * k);
        prewind.RailBalance = static_cast<int>(portSideValue(Input->getValue(kIS_RailBalance)) * k);
        break;
    }
    case CS_Bump: {
        tBumpCmd& bump = reinterpret_cast<tBumpCmd&>(cmd);
        float k = 31.0f;
        bump.Reset = Input->getState(kIS_ResetPath);
        bump.BoostPressed = Input->getState(kIS_BoostPressed);
        bump.BoostHeld = Input->getState(kIS_BoostHeld);
        bump.CruiseTurn = static_cast<int>(portSideValue(Input->getValue(kIS_CruiseTurn)) * k);
        bump.RailBalance = static_cast<int>(portSideValue(Input->getValue(kIS_RailBalance)) * k);
        break;
    }
    case CS_NaturalAir: {
        tNaturalAirCmd& naturalAir = reinterpret_cast<tNaturalAirCmd&>(cmd);
        float k = 31.0f;
        naturalAir.Reset = Input->getState(kIS_ResetPath);
        naturalAir.Handplant = Input->getState(kIS_Handplant);
        naturalAir.AttackLeft = Input->getState(port_mirror_mode() ? kIS_AttackRight : kIS_AttackLeft);
        naturalAir.AttackRight = Input->getState(port_mirror_mode() ? kIS_AttackLeft : kIS_AttackRight);
        naturalAir.GrabID = getGrabHeld();
        naturalAir.CruiseTurn = static_cast<int>(portSideValue(Input->getValue(kIS_CruiseTurn)) * k);
        naturalAir.CruiseCrouch = static_cast<int>(Input->getValue(kIS_CruiseCrouch) * k);
        break;
    }
    case CS_Spin: {
        tSpinCmd& spin = reinterpret_cast<tSpinCmd&>(cmd);
        float k = 31.0f;
        spin.Reset = Input->getState(kIS_ResetPath);
        spin.Handplant = Input->getState(kIS_Handplant);
        spin.Tweak = Input->getState(kIS_Tweak);
        spin.LateSpin = Input->getState(kIS_LateSpin);
        spin.GrabID = getGrabHeld();
        spin.SpinAdjust = static_cast<int>(portSideValue(Input->getValue(kIS_Spin)) * k);
        spin.FlipAdjust = static_cast<int>(Input->getValue(kIS_Flip) * k);
        spin.AirAdjRotLR = static_cast<int>(portSideValue(Input->getValue(kIS_AirAdjRotLR)) * k);
        spin.AirAdjRotFB = static_cast<int>(Input->getValue(kIS_AirAdjRotFB) * k);
        float axisValue = Input->getValue(kIS_BoardPress);
        int axisDir;
        if (-0.5f <= axisValue) {
            axisDir = 0.5f < axisValue;
        } else {
            axisDir = -1;
        }
        spin.BoardPress = axisDir;
        break;
    }
    case CS_Wipeout: {
        tWipeoutCmd& wipeout = reinterpret_cast<tWipeoutCmd&>(cmd);
        wipeout.Reset = Input->getState(kIS_ResetPath);
        wipeout.Recover = Input->getState(kIS_WipeoutRecover);
        break;
    }
    case CS_FinishLine: {
        tFinishLineCmd& finishLine = reinterpret_cast<tFinishLineCmd&>(cmd);
        finishLine.CruiseTurn = static_cast<int>(portSideValue(Input->getValue(kIS_CruiseTurn)) * 31.0f);
        break;
    }
    case CS_Void:
        break;
    }
    if (ReplayCache) {
        ReplayCache->updateControlCmd(cmd);
    }
}

} // namespace ssx::online::ssx3::game
