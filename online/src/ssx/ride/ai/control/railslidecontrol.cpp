// Copied from SSX (2000)'s decomp (ai/control/railslidecontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "ai/riderplayer.h"
#include "ai/riderscore.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Turns the board across the rail for a slide, from the way he rides.
void cRailSlideControl::gainFocus(int previous)
{
    cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_None;
    TurnedAngle = 0;
    float heading = RiderAnim->HeadingOffset;
    getScoring()->evSpin(0);
    IsJumpHeld = 0;
    Brake.clear();
    if (RailslideMode == kRSM_FS) {
        rotateOrientation(Up, -1.5707964f);
        if (IsRidingFakie) {
            if (BoardKind == kBoard_Alpine) {
                RiderAnim->setHeadingOffset(heading + 1.5707964f);
            } else {
                IsRidingFakie = 0;
                RiderAnim->setHeadingOffset(heading - 1.5707964f);
                RiderAnim->IsFlipped = kFalse;
            }
            RailslideMode = kRSM_BS;
            RiderAnim->play(kAID_RS_BSANTIC, 0, kClipPoint_Start);
        } else {
            RiderAnim->setHeadingOffset(heading - 1.5707964f);
            RiderAnim->play(kAID_RS_FSANTIC, 0, kClipPoint_Start);
        }
    } else if (RailslideMode == kRSM_BS) {
        rotateOrientation(Up, 1.5707964f);
        if (IsRidingFakie) {
            if (BoardKind == kBoard_Alpine) {
                RiderAnim->setHeadingOffset(heading - 1.5707964f);
            } else {
                IsRidingFakie = 0;
                RiderAnim->setHeadingOffset(heading + 1.5707964f);
                RiderAnim->IsFlipped = kFalse;
            }
            RailslideMode = kRSM_FS;
            RiderAnim->play(kAID_RS_FSANTIC, 0, kClipPoint_Start);
        } else {
            RiderAnim->setHeadingOffset(heading + 1.5707964f);
            RiderAnim->play(kAID_RS_BSANTIC, 0, kClipPoint_Start);
        }
    } else {
        RiderAnim->play(kAID_RS_CYCLEBASE, 0, kClipPoint_Start);
    }
}

// Balances, turns on the rail to another slide, or winds up for the jump off.
void cRailSlideControl::update(const tControlCmd& cmd)
{
    setupBoostWarp(cmd.RailslideCmd.getBoostHeld(), false);
    float turn = cmd.RailslideCmd.getRailBalance();
    if (IsJumpHeld) {
        IsJumpHeld = cmd.RailslideCmd.JumpPressed || cmd.RailslideCmd.JumpHeld;
    } else if (cmd.RailslideCmd.JumpPressed) {
        IsJumpHeld = 1;
    }
    if (cRailSlideControlState::RailTurn == cRailSlideControlState::kRailTurn_None) {
        if (cmd.RailslideCmd.SpinMode || cmd.RailslideCmd.getRailSpin() != 0.0f) {
            float value = cmd.RailslideCmd.getRailSpin();
            if (value != 0.0f) {
                turn = value;
            }
            moveCrouch(0.0f);
            if (Crouch.X == 0.0f && turn != 0.0f) {
                turnOnRail(this, 0.0f < turn);
            }
        } else {
            setupRailBalance(turn);
            moveCrouch(cmd.RailslideCmd.getCruiseCrouch());
            if (IsJumpHeld || cmd.RailslideCmd.AutoPop) {
                Handler->setAutoPop(cmd.RailslideCmd.getAutoPop());
                setControlState(CS_Prewind);
            }
        }
    } else if (RiderAnim->isClipFinished()) {
        updateTurn();
    }
    if (cmd.RailslideCmd.Reset) {
        resetToPath(101.46069f);
    }
}

void cRailSlideControl::loseFocus(int next)
{
    setupBoostWarp(false, false);
}

// Ends a turn on the rail: the slide it leads to.
void cRailSlideControl::updateTurn()
{
    switch (cRailSlideControlState::RailTurn) {
    case cRailSlideControlState::kRailTurn_ToRiding:
        RailslideMode = kRSM_Riding;
        RiderAnim->play(kAID_RS_CYCLEBASE, 0, kClipPoint_Start);
        break;
    case cRailSlideControlState::kRailTurn_ToFakie:
        if (BoardKind == kBoard_Alpine) {
            IsRidingFakie ^= 1;
        } else {
            cRiderAnim* player = RiderAnim;
            IsRidingFakie = 1;
            player->IsFlipped = kTrue;
        }
        RailslideMode = kRSM_Fakie;
        RiderAnim->play(kAID_RS_FAKIE, 0, kClipPoint_Start);
        break;
    case cRailSlideControlState::kRailTurn_ToFS:
        RailslideMode = kRSM_FS;
        RiderAnim->play(kAID_RS_FSANTIC, 0, kClipPoint_Start);
        break;
    case cRailSlideControlState::kRailTurn_ToBS:
        RailslideMode = kRSM_BS;
        RiderAnim->play(kAID_RS_BSANTIC, 0, kClipPoint_Start);
        break;
    case cRailSlideControlState::kRailTurn_None:
        break;
    }
    cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_None;
}

// Turns the rider a quarter round on the rail, to one side or the other.
void turnOnRail(cRailSlideControl* control, bool side)
{
    cRiderAnim* player = control->RiderAnim;
    float heading = player->HeadingOffset;
    if (control->BoardKind == kBoard_Alpine) {
        int foot = control->Entry->Goofy;
        if (foot) {
            side = !side;
        }
        if (control->IsRidingFakie != foot) {
            control->IsRidingFakie ^= 1;
        }
    } else if (control->IsRidingFakie) {
        player->IsFlipped = kFalse;
        control->IsRidingFakie = 0;
    }
    if (side) {
        control->RiderAnim->setHeadingOffset(heading - 1.5707964f);
        control->TurnedAngle -= 0x5A;
        control->getScoring()->evSpin(control->TurnedAngle);
        switch (control->RailslideMode) {
        case kRSM_None:
        case kRSM_Riding:
            control->RiderAnim->play(kAID_RSR_REG2FS, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToFS;
            break;
        case kRSM_Fakie:
            control->RiderAnim->play(kAID_RSR_FAKIE2BS, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToBS;
            break;
        case kRSM_FS:
            control->RiderAnim->play(kAID_RSR_FS2FAKIE, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToFakie;
            break;
        case kRSM_BS:
            control->RiderAnim->play(kAID_RSR_BS2REG, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToRiding;
            break;
        }
    } else {
        control->RiderAnim->setHeadingOffset(heading + 1.5707964f);
        control->TurnedAngle += 0x5A;
        control->getScoring()->evSpin(control->TurnedAngle);
        switch (control->RailslideMode) {
        case kRSM_None:
        case kRSM_Riding:
            control->RiderAnim->play(kAID_RSR_REG2BS, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToBS;
            break;
        case kRSM_Fakie:
            control->RiderAnim->play(kAID_RSR_FAKIE2FS, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToFS;
            break;
        case kRSM_FS:
            control->RiderAnim->play(kAID_RSR_FS2REG, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToRiding;
            break;
        case kRSM_BS:
            control->RiderAnim->play(kAID_RSR_BS2FAKIE, 0, kClipPoint_Start);
            control->cRailSlideControlState::RailTurn = cRailSlideControlState::kRailTurn_ToFakie;
            break;
        }
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.
} // namespace ssx::online::ssx1::ride
