// Copied from SSX (2000)'s decomp (ai/player.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ps2/tick.h"
#include "ai/boarderhandler.h"
#include "math/vector.h"
#include "ai/player.h"
#include "input/input.h"
#include "math/eamath.h"
#include "ai/boardercmd.h"
#include "main/gametable.h"
#include "math/quat.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
class cBoarder;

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

// Shakes a player's pad.
cPadRumble::cPadRumble(cPadMotors* pad)
{
    Pad = pad;
    Level = 0.0f;
}

// A hit against a surface: a hard one runs the small motor for 0.1 seconds (the limits leave nothing else), and the
// large motor's level goes up to the hit's.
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

// A knock. One over half runs the small motor for 0.1 seconds (the limits leave nothing else); the large one is given
// 0.8 more than the knock, 2 at most. The small motor is still in a replay.
void cPadRumble::addAmount(float amount)
{
    if (amount > 0.5f) {
        Pad->setSmallMotor(1, static_cast<int>(bracket(0.02f, amount * 1.6666666f, 0.1f) * 60.0f));
    }
    Level = bracket(Level, amount + 0.8f, 2.0f);
}

// Runs the large motor for the next two frames, at a strength that dies away.
void cPadRumble::update()
{
    if (Level > 0.0f) {
        Pad->setLargeMotor(2, Level > 1.0f ? 1.0f : Level);
        Level = Level * tickKeep(0.98333335f) - tickStep(0.025f);
        if (Level <= 0.0f) {
            Pad->setLargeMotor(-1, 0.0f);
        }
    } else {
        Pad->setLargeMotor(-1, 0.0f);
    }
}

cPlayer::cPlayer() : Rumble(&Motors)
{
    Driver = kDriver_Player;
    Input = 0;
}

cPlayer::~cPlayer()
{
}

// Descriptive names: take a grab over into the command if its buttons are held.
#define readGrab(command, grab) if (inputCheckExact(Input, grab)) { cmd->command.GrabID = grab; }
#define readGrabPressed(grab) if (inputCheckExact(Input, grab)) { cmd->NaturalAirCmd.GrabPressed = 1; }

// PORT: with the race shown mirrored, left on the pad is the rider's right.
#define port_mirror_mode() (cRace::Now->Mirrored) // ONLINE
#define readSide(axis) (port_mirror_mode() ? -Input->getAxis(axis) : Input->getAxis(axis))
#define readShove(side) \
    inputCheckExact(Input, port_mirror_mode() ? ((side) == kIS_ShoveLeft ? kIS_ShoveRight : kIS_ShoveLeft) : (side))

// Reads the pad into the frame's command, for the control the rider is in.
void cPlayer::getControlCmd(tControlCmd* cmd)
{
    MEM_fill(cmd, 0, sizeof(tControlCmd));
    if (gApplication.getGame()->OverlayMan->isInputBlocked()) {
        if (ControlState == CS_Spin || ControlState == CS_Air) {
            cmd->SpinCmd.GrabID = kIS_NoGrab;
        }
        return;
    }
    switch (ControlState) {
    case CS_Void:
    case CS_FinishLine:
    case CS_Gate2Base:
    case CS_ResetWait:
        break;
    case CS_Bump:
    case CS_Cruise:
    case CS_ChangeFakie:
    case CS_FakieCruise:
    case CS_LandHard:
    case CS_LandNormal:
    case CS_GetupFromSit: {
        float scale = 31.0f;
        updateSpeedScale();
        cmd->CruiseCmd.CruiseTurn = static_cast<int>(readSide(kISAxis_Turn) * scale);
        cmd->CruiseCmd.JumpPressed = inputCheckExactPressed(Input, kIS_Antic);
        cmd->CruiseCmd.JumpHeld = inputCheckExact(Input, kIS_Antic);
        cmd->CruiseCmd.AutoPop = inputCheckExact(Input, kIS_AutoPop);
        cmd->CruiseCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        cmd->CruiseCmd.BoostHeld = isAny(Input, kIS_Modifier);
        cmd->CruiseCmd.BoostPressed = isAnyPressed(Input, kIS_Modifier);
        cmd->CruiseCmd.CruiseBrake = static_cast<int>(Input->getAxis(kISAxis_Brake) * scale);
        cmd->CruiseCmd.CruiseCrouch = static_cast<int>(Input->getAxis(kISAxis_Crouch) * scale);
        cmd->CruiseCmd.ShoveLeft = readShove(kIS_ShoveLeft) || readSide(kISAxis_Shove) > 0.0f;
        cmd->CruiseCmd.ShoveRight = readShove(kIS_ShoveRight) || readSide(kISAxis_Shove) < 0.0f;
        State.RandomGrab = kIS_NoGrab;
        break;
    }
    case CS_Railslide: {
        float scale = 31.0f;
        updateSpeedScale();
        cmd->RailslideCmd.RailBalance = static_cast<int>(readSide(kISAxis_Turn) * scale);
        cmd->RailslideCmd.CruiseCrouch = static_cast<int>(Input->getAxis(kISAxis_Crouch) * scale);
        cmd->RailslideCmd.RailSpin = static_cast<int>(readSide(kISAxis_RailSpin) * scale);
        cmd->RailslideCmd.JumpPressed = inputCheckExactPressed(Input, kIS_Antic);
        cmd->RailslideCmd.JumpHeld = inputCheckExact(Input, kIS_Antic);
        cmd->RailslideCmd.AutoPop = inputCheckExact(Input, kIS_AutoPop);
        cmd->RailslideCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        cmd->RailslideCmd.SpinMode = isAny(Input, kIS_RailSpinMode);
        cmd->RailslideCmd.BoostHeld = isAny(Input, kIS_Modifier);
        break;
    }
    case CS_Prewind: {
        float scale = 31.0f;
        cmd->PrewindCmd.PrewindTurn = static_cast<int>(readSide(kISAxis_PrewindTurn) * scale);
        cmd->PrewindCmd.PrewindSpin = static_cast<int>(readSide(kISAxis_PrewindSpin) * scale);
        cmd->PrewindCmd.PrewindFlip = static_cast<int>(Input->getAxis(kISAxis_PrewindFlip) * scale);
        cmd->PrewindCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        cmd->PrewindCmd.JumpHeld = inputCheckExact(Input, kIS_Antic);
        cmd->PrewindCmd.JumpAbort = inputCheckExact(Input, kIS_AnticAbort);
        cmd->PrewindCmd.BoostHeld = isAny(Input, kIS_Modifier);
        break;
    }
    case CS_Jump:
        cmd->PrewindCmd.JumpHeld = inputCheckExact(Input, kIS_Antic);
        cmd->PrewindCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        break;
    case CS_Spin:
        cmd->SpinCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        cmd->SpinCmd.Tweak = inputCheckExact(Input, kIS_Tweak);
        cmd->SpinCmd.LateSpinMode = inputCheckExact(Input, kIS_LateSpinMode);
        cmd->SpinCmd.Spin = static_cast<int>(readSide(kISAxis_Spin) * 31.0f);
        cmd->SpinCmd.Flip = static_cast<int>(Input->getAxis(kISAxis_Flip) * 31.0f);
        cmd->SpinCmd.LateSpin = static_cast<int>(readSide(kISAxis_LateSpin));
        cmd->SpinCmd.LateFlip = static_cast<int>(Input->getAxis(kISAxis_LateFlip));
        cmd->SpinCmd.GrabID = kIS_NoGrab;
        cmd->SpinCmd.RandomGrab = inputCheckExact(Input, kIS_RandomGrab);
        if (!cmd->SpinCmd.RandomGrab) {
            readGrab(SpinCmd, kIS_CanadianBacon);
            readGrab(SpinCmd, kIS_ChickenSalad);
            readGrab(SpinCmd, kIS_Crail);
            readGrab(SpinCmd, kIS_Cross);
            readGrab(SpinCmd, kIS_Experimental);
            readGrab(SpinCmd, kIS_FlyingSquirrel);
            readGrab(SpinCmd, kIS_Iguana);
            readGrab(SpinCmd, kIS_Indy);
            readGrab(SpinCmd, kIS_Japan);
            readGrab(SpinCmd, kIS_Lein);
            readGrab(SpinCmd, kIS_Melancholy);
            readGrab(SpinCmd, kIS_Method);
            readGrab(SpinCmd, kIS_Mute);
            readGrab(SpinCmd, kIS_Nosegrab);
            readGrab(SpinCmd, kIS_Nuclear);
            readGrab(SpinCmd, kIS_RoastBeef);
            readGrab(SpinCmd, kIS_Rocket);
            readGrab(SpinCmd, kIS_Seatbelt);
            readGrab(SpinCmd, kIS_Skunk);
            readGrab(SpinCmd, kIS_Slob);
            readGrab(SpinCmd, kIS_Spaghetti);
            readGrab(SpinCmd, kIS_Stiffy);
            readGrab(SpinCmd, kIS_Stalefish);
            readGrab(SpinCmd, kIS_Stalemaskey);
            readGrab(SpinCmd, kIS_SwissCheese);
            readGrab(SpinCmd, kIS_Tailgrab);
        }
        break;
    case CS_Air:
        cmd->AirCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        cmd->AirCmd.Tweak = inputCheckExact(Input, kIS_Tweak);
        cmd->AirCmd.LateSpinMode = inputCheckExact(Input, kIS_LateSpinMode);
        cmd->AirCmd.ShoveLeft = readSide(kISAxis_Shove) > 0.0f;
        cmd->AirCmd.ShoveRight = readSide(kISAxis_Shove) < 0.0f;
        cmd->AirCmd.AirTurn = static_cast<int>(readSide(kISAxis_AirTurn) * 31.0f);
        cmd->AirCmd.AirTilt = static_cast<int>(Input->getAxis(kISAxis_AirTilt) * 31.0f);
        cmd->AirCmd.LateSpin = static_cast<int>(readSide(kISAxis_LateSpin));
        cmd->AirCmd.LateFlip = static_cast<int>(Input->getAxis(kISAxis_LateFlip));
        cmd->AirCmd.GrabID = kIS_NoGrab;
        cmd->AirCmd.RandomGrab = inputCheckExact(Input, kIS_RandomGrab);
        if (!cmd->AirCmd.RandomGrab) {
            readGrab(AirCmd, kIS_CanadianBacon);
            readGrab(AirCmd, kIS_ChickenSalad);
            readGrab(AirCmd, kIS_Crail);
            readGrab(AirCmd, kIS_Cross);
            readGrab(AirCmd, kIS_Experimental);
            readGrab(AirCmd, kIS_FlyingSquirrel);
            readGrab(AirCmd, kIS_Iguana);
            readGrab(AirCmd, kIS_Indy);
            readGrab(AirCmd, kIS_Japan);
            readGrab(AirCmd, kIS_Lein);
            readGrab(AirCmd, kIS_Melancholy);
            readGrab(AirCmd, kIS_Method);
            readGrab(AirCmd, kIS_Mute);
            readGrab(AirCmd, kIS_Nosegrab);
            readGrab(AirCmd, kIS_Nuclear);
            readGrab(AirCmd, kIS_RoastBeef);
            readGrab(AirCmd, kIS_Rocket);
            readGrab(AirCmd, kIS_Seatbelt);
            readGrab(AirCmd, kIS_Skunk);
            readGrab(AirCmd, kIS_Slob);
            readGrab(AirCmd, kIS_Spaghetti);
            readGrab(AirCmd, kIS_Stiffy);
            readGrab(AirCmd, kIS_Stalefish);
            readGrab(AirCmd, kIS_Stalemaskey);
            readGrab(AirCmd, kIS_SwissCheese);
            readGrab(AirCmd, kIS_Tailgrab);
        }
        break;
    case CS_NaturalAir: {
        float scale = 31.0f;
        cmd->NaturalAirCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        cmd->NaturalAirCmd.CruiseTurn = static_cast<int>(readSide(kISAxis_Turn) * scale);
        cmd->NaturalAirCmd.PrewindSpin = static_cast<int>(readSide(kISAxis_PrewindSpin) * scale);
        cmd->NaturalAirCmd.PrewindFlip = static_cast<int>(Input->getAxis(kISAxis_PrewindFlip) * scale);
        cmd->NaturalAirCmd.CruiseCrouch = static_cast<int>(Input->getAxis(kISAxis_Crouch) * scale);
        State.RandomGrab = kIS_NoGrab;
        if (inputCheckExact(Input, kIS_RandomGrab)) {
            cmd->NaturalAirCmd.GrabPressed = 1;
        } else {
            readGrabPressed(kIS_CanadianBacon);
            readGrabPressed(kIS_ChickenSalad);
            readGrabPressed(kIS_Crail);
            readGrabPressed(kIS_Cross);
            readGrabPressed(kIS_Experimental);
            readGrabPressed(kIS_FlyingSquirrel);
            readGrabPressed(kIS_Iguana);
            readGrabPressed(kIS_Indy);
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
    case CS_Wipeout:
        cmd->WipeoutCmd.AirTurn = static_cast<int>(readSide(kISAxis_AirTurn) * 31.0f);
        cmd->WipeoutCmd.AirTilt = static_cast<int>(Input->getAxis(kISAxis_AirTilt) * 31.0f);
        cmd->WipeoutCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        break;
    case CS_WipeoutRecover:
        cmd->WipeoutCmd.Reset = inputCheckExactPressed(Input, kIS_Reset);
        break;
    case CS_GateAnticipate:
    case CS_GateLaunch:
    case CS_SitAndWait:
        // ONLINE: up and down, which a mirrored race leaves as it is.
        cmd->GateCmd.Anticipate = static_cast<int>(Input->getAxis(kISAxis_GateRock) * 31.0f);
        break;
    case CS_LessonWait:
        cmd->LessonWaitCmd.Continue = isAnyPressed(Input, kIS_LessonWait);
        break;
    }
    switch (ControlState) {
    case CS_Spin:
        if (cmd->SpinCmd.RandomGrab) {
            if (State.RandomGrab == kIS_NoGrab) {
                State.RandomGrab = Rider()->chooseBasicGrab();
            }
            cmd->SpinCmd.GrabID = State.RandomGrab;
        } else {
            State.RandomGrab = kIS_NoGrab;
        }
        cmd->SpinCmd.RandomGrab = 0;
        break;
    case CS_Air:
        if (cmd->AirCmd.RandomGrab) {
            if (State.RandomGrab == kIS_NoGrab) {
                State.RandomGrab = Rider()->chooseBasicGrab();
            }
            cmd->AirCmd.GrabID = State.RandomGrab;
        } else {
            State.RandomGrab = kIS_NoGrab;
        }
        cmd->AirCmd.RandomGrab = 0;
        break;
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
        int* row = kTrickInputs[Rider()->Entry->TrickSet][Rider()->Entry->BoardKind];
        for (int i = 0; buttons[i] != 0; i++) {
            Input->setButtons(row[i], parser.getBoolGrabButtons(i), parser.getBoolGrabOthers(i));
        }
        setMappedButtons(Input, parser, kIS_AllShift);
        setMappedButtons(Input, parser, kIS_Antic);
        setMappedButtons(Input, parser, kIS_AnticAbort);
        setMappedButtons(Input, parser, kIS_AutoPop);
        setMappedButtons(Input, parser, kIS_Boost);
        setMappedButtons(Input, parser, kIS_CameraToggle);
        setMappedButtons(Input, parser, kIS_CameraReverse);
        setMappedButtons(Input, parser, kIS_DismissLeft);
        setMappedButtons(Input, parser, kIS_DismissRight);
        setMappedButtons(Input, parser, kIS_Modifier);
        setMappedButtons(Input, parser, kIS_Tweak);
        setMappedButtons(Input, parser, kIS_LateSpinMode);
        setMappedButtons(Input, parser, kIS_RailSpinMode);
        setMappedButtons(Input, parser, kIS_RandomGrab);
        setMappedButtons(Input, parser, kIS_Reset);
        setMappedButtons(Input, parser, kIS_StartRace);
        setMappedButtons(Input, parser, kIS_TauntLeft);
        setMappedButtons(Input, parser, kIS_TauntRight);
        setMappedButtons(Input, parser, kIS_ShoveLeft);
        setMappedButtons(Input, parser, kIS_ShoveRight);
        setMappedButtons(Input, parser, kIS_LessonWait);
        setMappedAxis(Input, parser, kISAxis_Brake);
        setMappedAxis(Input, parser, kISAxis_Crouch);
        setMappedAxis(Input, parser, kISAxis_Spin);
        setMappedAxis(Input, parser, kISAxis_Flip);
        setMappedAxis(Input, parser, kISAxis_Turn);
        setMappedAxis(Input, parser, kISAxis_Shove);
        setMappedAxis(Input, parser, kISAxis_RailSpin);
        setMappedAxis(Input, parser, kISAxis_LateSpin);
        setMappedAxis(Input, parser, kISAxis_LateFlip);
        setMappedAxis(Input, parser, kISAxis_AirTurn);
        setMappedAxis(Input, parser, kISAxis_AirTilt);
        setMappedAxis(Input, parser, kISAxis_PrewindTurn);
        setMappedAxis(Input, parser, kISAxis_PrewindSpin);
        setMappedAxis(Input, parser, kISAxis_PrewindFlip);
        setMappedAxis(Input, parser, kISAxis_GateRock);
    }
}

// Speeds the player up when a rival is ahead of him.
void cPlayer::updateSpeedScale()
{
    float value = 1.0f;
    if (CheckID >= 0) {
        tOpponentInfo* slot = &Slots[CheckID];
        ASSERT(LoCheckOffset < HiCheckOffset);
        float ahead = slot->XYDist * fCos(slot->Theta - PathHeading + 3.1415927f);
        if (ahead < LoCheckOffset) {
            value += (ahead - LoCheckOffset) / LoCheckOffset;
            value *= 1.1792631f;
        }
    }
    updateTimeWarp(bracket(1.0f, value, 1.1657194f));
}

// Whether an event of the given type lies ahead on the player's AI path.
bool cPlayer::isEventAhead(int type, float ahead)
{
    tPathEventNode** list;
    int typeMask = 0;
    int count = Rider()->AIPath->getEventsInRange(Rider()->PrevPathParam, Rider()->PathParam + ahead, &list, &typeMask, 0);
    for (int i = 0; i < count; i++) {
        if (*ps2_ptr_cast<int*>(list[i]) == type) {
            return true;
        }
    }
    return false;
}

// Shakes the pad too, but not in a replay.
void cPlayer::rumbleOnHit(const t4Vector& position, const t4Vector& a, const t4Vector& b)
{
    Rider()->cBoarder::rumbleOnHit(position, a, b);
    Rumble.addHit(a, b);
}

// Shakes the pad, but not in a replay.
void cPlayer::rumble(float amount)
{
    Rumble.addAmount(amount);
}

// The rider, and then the pad.
void cPlayer::update()
{
    Rider()->cBoarder::update();
    Rumble.update();
    if (tickFrame60()) {
        Motors.update();
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

cInput* cPlayer::getInput()
{
    return Input;
}

} // namespace ssx::online::ssx1::ride
