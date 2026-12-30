// Copied from SSX Tricky's decomp (ai/player.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "input/input.h"
#include "input/padcache.h"
#include "ai/motionstates.h"
#include "outside.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"
#include "ai/player.h"
#include "main/gamedata.h"
#include "main/riderstats.h"
#include "math/eamath.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void cPadMotors::setSmallMotor(int on, int frames)
{
    SmallMotorFrames = frames;
    SmallMotor = on;
}

void cPadMotors::setLargeMotor(int frames, float strength)
{
    LargeMotorFrames = frames;
    LargeMotor = static_cast<int>(strength * 255.0f);
}

void cPadMotors::update()
{
    if (SmallMotorFrames > 0) {
        SmallMotorFrames--;
    } else if (SmallMotorFrames == 0) {
        SmallMotorFrames = -1;
        SmallMotor = 0;
    }
    if (LargeMotorFrames > 0) {
        LargeMotorFrames--;
    } else if (LargeMotorFrames == 0) {
        LargeMotorFrames = -1;
        LargeMotor = 0;
    }
}

cPadRumble::cPadRumble(cPadMotors* pad)
{
    Pad = pad;
    Level = 0.0f;
}

// A hit against a surface: the faster it is, the longer the small motor runs.
void cPadRumble::addHit(const t4Vector& velocity, const t4Vector& normal)
{
    float level = bracket(0.0f, velocity * normal * -1.3888888f, 2.0f);
    if (level > 0.3f) {
        Pad->setSmallMotor(1, static_cast<int>(bracket(0.02f, level * 1.6666666f, 0.1f) * 60.0f));
    }
    if (Level < level) {
        Level = level;
    }
}

void cPadRumble::addAmount(float amount)
{
    if (amount > 0.5f) {
        Pad->setSmallMotor(1, static_cast<int>(bracket(0.02f, amount * 1.6666666f, 0.1f) * 60.0f));
    }
    Level = bracket(Level, amount + 0.8f, 2.0f);
}

void cPadRumble::update()
{
    if (Level > 0.0f) {
        Pad->setLargeMotor(2, Level > 1.0f ? 1.0f : Level);
        Level = Level * 0.98333335f - 0.025f;
        if (Level <= 0.0f) {
            Pad->setLargeMotor(-1, 0.0f);
        }
    } else {
        Pad->setLargeMotor(-1, 0.0f);
    }
}

cPlayer::cPlayer() : Vibration(&Motors)
{
    Driver = kDriver_Player;
    Input = 0;
}

cPlayer::~cPlayer()
{
}

// Descriptive name: the direction of an axis that is over half way out: -1, 0 or 1.
static inline int axisDirection(float value)
{
    return value < -0.5f ? -1 : (0.5f < value ? 1 : 0);
}

// PORT: with the race shown mirrored, left on the pad is the rider's right.
#define port_mirror_mode() (cRace::Now->Mirrored) // ONLINE
#define readSide(axis) (port_mirror_mode() ? -Input->getAxis(axis) : Input->getAxis(axis))
#define readShove(side) Input->isExact(port_mirror_mode() ? ((side) == kIS_ShoveLeft ? kIS_ShoveRight : kIS_ShoveLeft) : (side))

// Descriptive names: take a grab over into the command if its buttons are held.
#define readGrab(grab) if (Input->isExact(grab)) { cmd->SpinCmd.GrabID = grab; }
#define readGrabPressed(grab) if (Input->isExact(grab)) { cmd->NaturalAirCmd.GrabPressed = true; }

// Reads the pad into the frame's command, for the control the rider is in.
void cPlayer::getControlCmd(tControlCmd* cmd)
{
    MEM_fill(cmd, 0, sizeof(tControlCmd));
    if (cAppMan::TheAppMan->Game->OverlayMan->isInputBlocked()) {
        if (ControlState == CS_Spin) {
            cmd->SpinCmd.GrabID = kIS_NoGrab;
        }
        return;
    }
    if (cAppMan::TheAppMan->Game->LessonMan) {
        cAppMan::TheAppMan->Game->LessonMan->showPose();
    }
    switch (ControlState) {
    case CS_Void:
        break;
    case CS_Bump:
    case CS_Cruise:
    case CS_ChangeFakie:
    case CS_FakieCruise:
    case CS_Gate2Base:
    case CS_LandHard:
    case CS_LandNormal:
    case CS_GetupFromSit: {
        float scale = kFullStick;
        updateSpeedScale();
        cmd->CruiseCmd.CruiseTurn = static_cast<int>(readSide(kISAxis_Turn) * scale);
        cmd->CruiseCmd.JumpPressed = Input->isExactPressed(kIS_Antic);
        cmd->CruiseCmd.JumpHeld = Input->isExact(kIS_Antic);
        cmd->CruiseCmd.Reset = Input->isExactPressed(kIS_Reset);
        cmd->CruiseCmd.BoostHeld = Input->isAny(kIS_Boost);
        cmd->CruiseCmd.BoostPressed = Input->isAnyPressed(kIS_Boost);
        cmd->CruiseCmd.CruiseBrake = static_cast<int>(Input->getAxis(kISAxis_Brake) * scale);
        cmd->CruiseCmd.CruiseCrouch = static_cast<int>(Input->getAxis(kISAxis_Crouch) * scale);
        if (readShove(kIS_ShoveLeft)) {
            cmd->CruiseCmd.ShoveSide = axisDirection(-1.0f);
        } else if (readShove(kIS_ShoveRight)) {
            cmd->CruiseCmd.ShoveSide = axisDirection(1.0f);
        } else {
            cmd->CruiseCmd.ShoveSide = axisDirection(readSide(kISAxis_ShoveSide));
        }
        cmd->CruiseCmd.ShoveFwd = axisDirection(Input->getAxis(kISAxis_ShoveFwd));
        cPlayerState::RandomGrab = kIS_NoGrab;
        break;
    }
    case CS_Railslide: {
        float scale = kFullStick;
        updateSpeedScale();
        cmd->RailslideCmd.RailBalance = static_cast<int>(readSide(kISAxis_Turn) * scale);
        cmd->RailslideCmd.CruiseCrouch = static_cast<int>(Input->getAxis(kISAxis_Crouch) * scale);
        cmd->RailslideCmd.RailSpin = static_cast<int>(readSide(kISAxis_RailSpin) * scale);
        cmd->RailslideCmd.JumpPressed = Input->isExactPressed(kIS_Antic);
        cmd->RailslideCmd.JumpHeld = Input->isExact(kIS_Antic);
        cmd->RailslideCmd.Reset = Input->isExactPressed(kIS_Reset);
        cmd->RailslideCmd.SpinMode = Input->isAny(kIS_RailSpinMode);
        cmd->RailslideCmd.BoostHeld = Input->isAny(kIS_Boost);
        break;
    }
    case CS_Prewind: {
        float scale = kFullStick;
        cmd->PrewindCmd.PrewindTurn = static_cast<int>(readSide(kISAxis_PrewindTurn) * scale);
        cmd->PrewindCmd.PrewindSpin = static_cast<int>(readSide(kISAxis_PrewindSpin) * scale);
        cmd->PrewindCmd.PrewindFlip = static_cast<int>(Input->getAxis(kISAxis_PrewindFlip) * scale);
        cmd->PrewindCmd.Reset = Input->isExactPressed(kIS_Reset);
        cmd->PrewindCmd.JumpHeld = Input->isExact(kIS_Antic);
        cmd->PrewindCmd.JumpAbort = Input->isExact(kIS_AnticAbort);
        cmd->PrewindCmd.BoostHeld = Input->isAny(kIS_Boost);
        cmd->PrewindCmd.TurnMode = Input->isAny(kIS_PrewindTurnMode);
        break;
    }
    case CS_Jump:
        cmd->PrewindCmd.JumpHeld = Input->isExact(kIS_Antic);
        cmd->PrewindCmd.Reset = Input->isExactPressed(kIS_Reset);
        break;
    case CS_Spin:
        cmd->SpinCmd.Reset = Input->isExactPressed(kIS_Reset);
        cmd->SpinCmd.Tweak = Input->isAny(kIS_Tweak);
        cmd->SpinCmd.LateSpinMode = Input->isAny(kIS_LateSpinMode);
        cmd->SpinCmd.Spin = axisDirection(readSide(kISAxis_Spin));
        cmd->SpinCmd.Flip = axisDirection(Input->getAxis(kISAxis_Flip));
        cmd->SpinCmd.LateSpin = axisDirection(readSide(kISAxis_LateSpin));
        cmd->SpinCmd.LateFlip = axisDirection(Input->getAxis(kISAxis_LateFlip));
        cmd->SpinCmd.AirTurn = axisDirection(readSide(kISAxis_AirTurn));
        cmd->SpinCmd.AirTilt = axisDirection(Input->getAxis(kISAxis_AirTilt));
        cmd->SpinCmd.GrabID = kIS_NoGrab;
        cmd->SpinCmd.RandomGrab = Input->isExact(kIS_RandomGrab);
        if (readShove(kIS_ShoveLeft)) {
            cmd->SpinCmd.ShoveSide = axisDirection(-1.0f);
        } else if (readShove(kIS_ShoveRight)) {
            cmd->SpinCmd.ShoveSide = axisDirection(1.0f);
        } else {
            cmd->SpinCmd.ShoveSide = axisDirection(readSide(kISAxis_ShoveSide));
        }
        cmd->SpinCmd.ShoveFwd = axisDirection(Input->getAxis(kISAxis_ShoveFwd));
        if (!cmd->SpinCmd.RandomGrab) {
            readGrab(kIS_CanadianBacon);
            readGrab(kIS_ChickenSalad);
            readGrab(kIS_Crail);
            readGrab(kIS_Cross);
            readGrab(kIS_Experimental);
            readGrab(kIS_FlyingSquirrel);
            readGrab(kIS_Indy);
            readGrab(kIS_Iguana);
            readGrab(kIS_Japan);
            readGrab(kIS_Lein);
            readGrab(kIS_Melancholy);
            readGrab(kIS_Method);
            readGrab(kIS_Mute);
            readGrab(kIS_Nosegrab);
            readGrab(kIS_Nuclear);
            readGrab(kIS_RoastBeef);
            readGrab(kIS_Rocket);
            readGrab(kIS_Seatbelt);
            readGrab(kIS_Skunk);
            readGrab(kIS_Slob);
            readGrab(kIS_Spaghetti);
            readGrab(kIS_Stiffy);
            readGrab(kIS_Stalefish);
            readGrab(kIS_Stalemaskey);
            readGrab(kIS_SwissCheese);
            readGrab(kIS_Tailgrab);
        }
        break;
    case CS_NaturalAir: {
        float scale = kFullStick;
        cmd->NaturalAirCmd.Reset = Input->isExactPressed(kIS_Reset);
        cmd->NaturalAirCmd.CruiseTurn = static_cast<int>(readSide(kISAxis_Turn) * scale);
        cmd->NaturalAirCmd.PrewindSpin = static_cast<int>(readSide(kISAxis_PrewindSpin) * scale);
        cmd->NaturalAirCmd.PrewindFlip = static_cast<int>(Input->getAxis(kISAxis_PrewindFlip) * scale);
        cmd->NaturalAirCmd.CruiseCrouch = static_cast<int>(Input->getAxis(kISAxis_Crouch) * scale);
        if (readShove(kIS_ShoveLeft)) {
            cmd->NaturalAirCmd.ShoveSide = axisDirection(-1.0f);
        } else if (readShove(kIS_ShoveRight)) {
            cmd->NaturalAirCmd.ShoveSide = axisDirection(1.0f);
        } else {
            cmd->NaturalAirCmd.ShoveSide = axisDirection(readSide(kISAxis_ShoveSide));
        }
        cmd->NaturalAirCmd.ShoveFwd = axisDirection(Input->getAxis(kISAxis_ShoveFwd));
        cPlayerState::RandomGrab = kIS_NoGrab;
        if (Input->isExact(kIS_RandomGrab)) {
            cmd->NaturalAirCmd.GrabPressed = true;
        } else {
            readGrabPressed(kIS_CanadianBacon);
            readGrabPressed(kIS_ChickenSalad);
            readGrabPressed(kIS_Crail);
            readGrabPressed(kIS_Cross);
            readGrabPressed(kIS_Experimental);
            readGrabPressed(kIS_FlyingSquirrel);
            readGrabPressed(kIS_Indy);
            readGrabPressed(kIS_Iguana);
            readGrabPressed(kIS_Japan);
            readGrabPressed(kIS_Lein);
            readGrabPressed(kIS_Melancholy);
            readGrabPressed(kIS_Method);
            readGrabPressed(kIS_Mute);
            readGrabPressed(kIS_Nosegrab);
            readGrabPressed(kIS_Nuclear);
            readGrabPressed(kIS_RoastBeef);
            readGrabPressed(kIS_Rocket);
            readGrabPressed(kIS_Seatbelt);
            readGrabPressed(kIS_Skunk);
            readGrabPressed(kIS_Slob);
            readGrabPressed(kIS_Spaghetti);
            readGrabPressed(kIS_Stiffy);
            readGrabPressed(kIS_Stalefish);
            readGrabPressed(kIS_Stalemaskey);
            readGrabPressed(kIS_SwissCheese);
            readGrabPressed(kIS_Tailgrab);
        }
        break;
    }
    case CS_Wipeout: {
        float scale = kFullStick;
        cmd->WipeoutCmd.AirTurn = static_cast<int>(readSide(kISAxis_AirTurn) * scale);
        cmd->WipeoutCmd.AirTilt = static_cast<int>(Input->getAxis(kISAxis_AirTilt) * scale);
        cmd->WipeoutCmd.Reset = Input->isExactPressed(kIS_Reset);
        break;
    }
    case CS_WipeoutRecover:
        cmd->WipeoutCmd.Reset = Input->isExactPressed(kIS_Reset);
        break;
    case CS_GateAnticipate:
    case CS_GateLaunch:
    case CS_SitAndWait:
        // ONLINE: up and down, which a mirrored race leaves as it is.
        cmd->GateCmd.Anticipate = static_cast<int>(Input->getAxis(kISAxis_GateRock) * kFullStick);
        break;
    case CS_LessonWait:
        cmd->LessonWaitCmd.Continue = Input->isAnyPressed(kIS_LessonWait);
        break;
    case CS_ResetWait:
        break;
    }
    if (cAppMan::TheAppMan->Game->LessonMan) {
        cAppMan::TheAppMan->Game->LessonMan->stepTrickInput(cmd);
        cAppMan::TheAppMan->Game->LessonMan->restorePad();
    }
    if (ControlState == CS_Spin) {
        if (cmd->SpinCmd.RandomGrab) {
            if (cPlayerState::RandomGrab == kIS_NoGrab) {
                cPlayerState::RandomGrab = chooseBasicGrab();
            }
            cmd->SpinCmd.GrabID = cPlayerState::RandomGrab;
        } else {
            cPlayerState::RandomGrab = kIS_NoGrab;
        }
        cmd->SpinCmd.RandomGrab = false;
    }
}

// Sets up the player's pad from a button map file, and the rumble with it.
void cPlayer::setInput(cInput* input, cPadConfigParser* map)
{
    // Every combination of the shoulder buttons, in the order of the button map's grabs.
    int buttons[] = {
        PAD_LSHIFT2,
        PAD_RSHIFT,
        PAD_RSHIFT2,
        PAD_LSHIFT,
        PAD_RSHIFT | PAD_RSHIFT2,
        PAD_LSHIFT | PAD_LSHIFT2,
        PAD_LSHIFT | PAD_RSHIFT2,
        PAD_LSHIFT2 | PAD_RSHIFT2,
        PAD_LSHIFT | PAD_RSHIFT,
        PAD_RSHIFT | PAD_LSHIFT2,
        PAD_LSHIFT | PAD_RSHIFT | PAD_RSHIFT2,
        PAD_RSHIFT | PAD_LSHIFT2 | PAD_RSHIFT2,
        PAD_LSHIFT | PAD_RSHIFT | PAD_LSHIFT2,
        PAD_LSHIFT | PAD_LSHIFT2 | PAD_RSHIFT2,
        PAD_SHOULDERS,
        0,
    };
    Input = input;
    if (map) {
        cPadConfigParser& parser = *map;
        int (*row)[kNumTrickCols] = kTrickInputs[Entry->TrickSet][Entry->BoardKind];
        for (int i = 0; buttons[i] != 0; i++) {
            Input->setButtons(row[i][kTrickCol_Input], parser.getBoolGrabButtons(i), parser.getBoolGrabOthers(i));
        }
        setMappedButtons(Input, parser, kIS_Antic);
        setMappedButtons(Input, parser, kIS_AnticAbort);
        setMappedButtons(Input, parser, kIS_Boost);
        setMappedButtons(Input, parser, kIS_CameraToggle);
        setMappedButtons(Input, parser, kIS_CameraReverse);
        setMappedButtons(Input, parser, kIS_Tweak);
        setMappedButtons(Input, parser, kIS_LateSpinMode);
        setMappedButtons(Input, parser, kIS_RailSpinMode);
        setMappedButtons(Input, parser, kIS_PrewindTurnMode);
        setMappedButtons(Input, parser, kIS_RandomGrab);
        setMappedButtons(Input, parser, kIS_Reset);
        setMappedButtons(Input, parser, kIS_ShoveLeft);
        setMappedButtons(Input, parser, kIS_ShoveRight);
        setMappedButtons(Input, parser, kIS_LessonWait);
        setMappedAxis(Input, parser, kISAxis_Brake);
        setMappedAxis(Input, parser, kISAxis_Crouch);
        setMappedAxis(Input, parser, kISAxis_Spin);
        setMappedAxis(Input, parser, kISAxis_Flip);
        setMappedAxis(Input, parser, kISAxis_Turn);
        setMappedAxis(Input, parser, kISAxis_ShoveSide);
        setMappedAxis(Input, parser, kISAxis_ShoveFwd);
        setMappedAxis(Input, parser, kISAxis_RailSpin);
        setMappedAxis(Input, parser, kISAxis_LateSpin);
        setMappedAxis(Input, parser, kISAxis_LateFlip);
        setMappedAxis(Input, parser, kISAxis_AirTurn);
        setMappedAxis(Input, parser, kISAxis_AirTilt);
        setMappedAxis(Input, parser, kISAxis_PrewindTurn);
        setMappedAxis(Input, parser, kISAxis_PrewindSpin);
        setMappedAxis(Input, parser, kISAxis_PrewindFlip);
        setMappedAxis(Input, parser, kISAxis_GateRock);
        row = kTrickInputs[Entry->TrickSet][riderBoard(Entry->Rider, 0).Kind];
        for (int j = 0; buttons[j] != 0; j++) {
            Input->setShownButtons(row[j][kTrickCol_Input], parser.getBoolGrabButtons(j));
        }
        setMappedShownButtons(Input, parser, kIS_Antic);
        setMappedShownButtons(Input, parser, kIS_AnticAbort);
        setMappedShownButtons(Input, parser, kIS_Boost);
        setMappedShownButtons(Input, parser, kIS_CameraToggle);
        setMappedShownButtons(Input, parser, kIS_CameraReverse);
        setMappedShownButtons(Input, parser, kIS_Tweak);
        setMappedShownButtons(Input, parser, kIS_LateSpinMode);
        setMappedShownButtons(Input, parser, kIS_RailSpinMode);
        setMappedShownButtons(Input, parser, kIS_PrewindTurnMode);
        setMappedShownButtons(Input, parser, kIS_RandomGrab);
        setMappedShownButtons(Input, parser, kIS_Reset);
        setMappedShownButtons(Input, parser, kIS_ShoveLeft);
        setMappedShownButtons(Input, parser, kIS_ShoveRight);
        setMappedShownButtons(Input, parser, kIS_LessonWait);
    }
}

// Descriptive name: a value kept inside a range, as in ai/boarderanim.cpp and ai/computer.cpp.
static inline float clamp(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}
// Changes the rider's speed by how far ahead or behind the rider in CheckID is.
void cPlayer::updateSpeedScale()
{
    float scale = 1.0f;
    if (CheckID >= 0) {
        tOpponentInfo& slot = Slots[CheckID];
        float amount = slot.XYDist * fCos(slot.Theta - PathHeading + EA::Math::kPi);
        if (amount < LoCheckOffset) {
            scale += (amount - LoCheckOffset) / LoCheckOffset;
            scale *= 1.0940528f;
        }
    }
    updateTimeWarp(clamp(scale, 1.0f, 1.1657194f));
}

bool cPlayer::isEventAhead(int type, float distance)
{
    tPathEventNode** events;
    int typeMask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + distance, &events, &typeMask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == type) {
            return true;
        }
    }
    return false;
}

void cPlayer::rumbleOnHit(const t4Vector& position, const t4Vector& velocity, const t4Vector& normal)
{
    cBoarder::rumbleOnHit(position, velocity, normal);
    Vibration.addHit(velocity, normal);
}

void cPlayer::rumble(float amount)
{
    Vibration.addAmount(amount);
}

} // namespace ssx::online::tricky::ride
