// Copied from SSX Tricky's decomp (ai/control/railslidecontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "ai/control/railslidecontrol.h"
#include "math/eamath.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void onRailslideChange(cBoarder*)
{
}

// Turns the rider and their animation from the way they were riding to the way they slide (RailslideMode), and starts the
// slide's animation.
void cRailSlideControl::gainFocus(int previous)
{
    RailTurn = kRailTurn_None;
    TurnedAngle = 0;
    RiderMetrix.evSpin(0);
    moveBrake(0.0f);
    IsJumpHeld = 0;
    AirCycle.RateSlide(0.0f, 3.3333333f); // all the way in 0.3 seconds
    RiderAnim.blendOutAll();
    if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
        if (RailslideMode == kRSM_Fakie) {
            RailslideMode = kRSM_Riding;
        } else if (RailslideMode == kRSM_Riding) {
            RailslideMode = kRSM_Fakie;
        }
    }
    if (RailslideMode == kRSM_BS) {
        if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
            if (!IsRidingFakie) {
                changeFakie();
                RiderAnim.changeHeadingOffset(EA::Math::kPi);
            }
            rotateOrientation(Up, -EA::Math::kPi / 2.0f);
            RiderAnim.changeHeadingOffset(EA::Math::kPi / 2.0f);
            RiderAnim.setHeadingOffset(-EA::Math::kPi / 2.0f);
        } else {
            if (BoardKind == kBoard_Alpine) {
                if (IsRidingFakie) {
                    changeFakie();
                    RiderAnim.changeHeadingOffset(EA::Math::kPi);
                }
            } else if (IsRidingFakie) {
                changeFakie();
            }
            rotateOrientation(Up, EA::Math::kPi / 2.0f);
            RiderAnim.changeHeadingOffset(EA::Math::kPi / 2.0f);
            RiderAnim.setHeadingOffset(EA::Math::kPi / 2.0f);
        }
        RiderAnim.play(kAID_RS_BSANTIC, 0, PLAY_FROM_START);
    } else if (RailslideMode == kRSM_FS) {
        if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
            if (!IsRidingFakie) {
                changeFakie();
                RiderAnim.changeHeadingOffset(EA::Math::kPi);
            }
            rotateOrientation(Up, EA::Math::kPi / 2.0f);
            RiderAnim.changeHeadingOffset(-EA::Math::kPi / 2.0f);
            RiderAnim.setHeadingOffset(EA::Math::kPi / 2.0f);
        } else {
            if (BoardKind == kBoard_Alpine) {
                if (IsRidingFakie) {
                    changeFakie();
                    RiderAnim.changeHeadingOffset(EA::Math::kPi);
                }
            } else if (IsRidingFakie) {
                changeFakie();
            }
            rotateOrientation(Up, -EA::Math::kPi / 2.0f);
            RiderAnim.changeHeadingOffset(-EA::Math::kPi / 2.0f);
            RiderAnim.setHeadingOffset(-EA::Math::kPi / 2.0f);
        }
        RiderAnim.play(kAID_RS_FSANTIC, 0, PLAY_FROM_START);
    } else if (RailslideMode == kRSM_Fakie) {
        if (BoardKind == kBoard_Alpine) {
            if (Entry->IsGoofy) {
                if (IsRidingFakie) {
                    changeFakie();
                    RiderAnim.setIsFlipped(true);
                    RiderAnim.changeHeadingOffset(EA::Math::kPi);
                    RiderAnim.setHeadingOffset(0.0f);
                }
            } else if (!IsRidingFakie) {
                changeFakie();
                RiderAnim.setIsFlipped(false);
                RiderAnim.changeHeadingOffset(EA::Math::kPi);
                RiderAnim.setHeadingOffset(EA::Math::kPi);
            }
        } else if (!IsRidingFakie) {
            changeFakie();
            RiderAnim.changeHeadingOffset(EA::Math::kPi);
            RiderAnim.setHeadingOffset(EA::Math::kPi);
        }
        RiderAnim.play(kAID_RS_FAKIE, 0, PLAY_FROM_START);
    } else {
        if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
            if (!IsRidingFakie) {
                changeFakie();
                RiderAnim.changeHeadingOffset(EA::Math::kPi);
                RiderAnim.setHeadingOffset(EA::Math::kPi);
            }
        } else if (IsRidingFakie) {
            changeFakie();
            RiderAnim.changeHeadingOffset(EA::Math::kPi);
            RiderAnim.setHeadingOffset(0.0f);
        }
        RiderAnim.play(kAID_RS_CYCLEBASE, 0, PLAY_FROM_START);
    }
    onRailslideChange(this);
}

// The sticks turn the rider in quarters or shift their balance; the jump button starts the prewind. A quarter turn goes on
// until its animation has ended.
void cRailSlideControl::update(const tControlCmd& cmd)
{
    setupBoostWarp(cmd.RailslideCmd.BoostHeld, false);
    float turn = cmd.RailslideCmd.getRailBalance();
    if (IsJumpHeld) {
        IsJumpHeld = cmd.RailslideCmd.JumpPressed || cmd.RailslideCmd.JumpHeld;
    } else if (cmd.RailslideCmd.JumpPressed) {
        IsJumpHeld = 1;
    }
    if (RailTurn == kRailTurn_None) {
        if (cmd.RailslideCmd.SpinMode || cmd.RailslideCmd.getRailSpin() != 0.0f) {
            float spin = cmd.RailslideCmd.getRailSpin();
            if (spin != 0.0f) {
                turn = spin;
            }
            moveCrouch(0.0f);
            if (Crouch.X == 0.0f && turn != 0.0f) {
                turnOnRail(turn > 0.0f);
            }
        } else {
            setupRailBalance(turn);
            moveCrouch(cmd.RailslideCmd.getCruiseCrouch());
            if (IsJumpHeld) {
                setControlState(CS_Prewind);
            }
        }
    } else if (RiderAnim.isCurrentAnimEndFlag(kSEQR_Body)) {
        updateTurn();
    }
    if (cmd.RailslideCmd.Reset) {
        resetToPath(kResetHeight);
    }
}

void cRailSlideControl::loseFocus(int next)
{
    setupBoostWarp(false, false);
    updateTurn();
}

// Takes the turn's end over as the way the rider slides now.
void cRailSlideControl::updateTurn()
{
    switch (RailTurn) {
    case kRailTurn_None:
        break;
    case kRailTurn_ToRiding:
        RailslideMode = kRSM_Riding;
        RiderAnim.play(kAID_RS_CYCLEBASE, 0, PLAY_FROM_START);
        break;
    case kRailTurn_ToFakie:
        if (BoardKind == kBoard_Alpine) {
            if (Entry->IsGoofy) {
                IsRidingFakie = 0;
            } else {
                IsRidingFakie = 1;
            }
        } else {
            IsRidingFakie = 1;
            RiderAnim.IsFlipped = true;
        }
        RailslideMode = kRSM_Fakie;
        RiderAnim.play(kAID_RS_FAKIE, 0, PLAY_FROM_START);
        break;
    case kRailTurn_ToFS:
        RailslideMode = kRSM_FS;
        RiderAnim.play(kAID_RS_FSANTIC, 0, PLAY_FROM_START);
        break;
    case kRailTurn_ToBS:
        RailslideMode = kRSM_BS;
        RiderAnim.play(kAID_RS_BSANTIC, 0, PLAY_FROM_START);
        break;
    }
    onRailslideChange(this);
    RailTurn = kRailTurn_None;
}

// The two sides differ only in the direction of the angles and in where the turn ends. A goofy rider on an alpine board
// turns the other way.
void cRailSlideControl::turnOnRail(int side)
{
    if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
        side ^= 1;
    }
    if (side) {
        RiderAnim.changeHeadingOffset(-EA::Math::kPi / 2.0f);
        TurnedAngle -= 90;
        RiderMetrix.evSpin(TurnedAngle);
        onRailslideChange(this);
        switch (RailslideMode) {
        case kRSM_Riding:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                RiderAnim.setHeadingOffset(EA::Math::kPi / 2.0f);
            } else {
                RiderAnim.setHeadingOffset(-EA::Math::kPi / 2.0f);
            }
            RiderAnim.play(kAID_RSR_REG2FS, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToFS;
            break;
        case kRSM_Fakie:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                IsRidingFakie = 1;
                RiderAnim.setHeadingOffset(-EA::Math::kPi / 2.0f);
            } else {
                IsRidingFakie = 0;
                RiderAnim.setIsFlipped(false);
                RiderAnim.changeIsFlipped(0);
                RiderAnim.setHeadingOffset(EA::Math::kPi / 2.0f);
            }
            RiderAnim.play(kAID_RSR_FAKIE2BS, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToBS;
            break;
        case kRSM_FS:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                RiderAnim.setHeadingOffset(0.0f);
            } else {
                RiderAnim.setHeadingOffset(EA::Math::kPi);
            }
            RiderAnim.play(kAID_RSR_FS2FAKIE, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToFakie;
            break;
        case kRSM_BS:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                RiderAnim.setHeadingOffset(EA::Math::kPi);
            } else {
                RiderAnim.setHeadingOffset(0.0f);
            }
            RiderAnim.play(kAID_RSR_BS2REG, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToRiding;
            break;
        }
    } else {
        RiderAnim.changeHeadingOffset(EA::Math::kPi / 2.0f);
        TurnedAngle += 90;
        RiderMetrix.evSpin(TurnedAngle);
        onRailslideChange(this);
        switch (RailslideMode) {
        case kRSM_Riding:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                RiderAnim.setHeadingOffset(-EA::Math::kPi / 2.0f);
            } else {
                RiderAnim.setHeadingOffset(EA::Math::kPi / 2.0f);
            }
            RiderAnim.play(kAID_RSR_REG2BS, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToBS;
            break;
        case kRSM_Fakie:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                IsRidingFakie = 1;
                RiderAnim.setHeadingOffset(EA::Math::kPi / 2.0f);
            } else {
                IsRidingFakie = 0;
                RiderAnim.setIsFlipped(false);
                RiderAnim.changeIsFlipped(0);
                RiderAnim.setHeadingOffset(-EA::Math::kPi / 2.0f);
            }
            RiderAnim.play(kAID_RSR_FAKIE2FS, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToFS;
            break;
        case kRSM_FS:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                RiderAnim.setHeadingOffset(EA::Math::kPi);
            } else {
                RiderAnim.setHeadingOffset(0.0f);
            }
            RiderAnim.play(kAID_RSR_FS2REG, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToRiding;
            break;
        case kRSM_BS:
            if (BoardKind == kBoard_Alpine && Entry->IsGoofy) {
                RiderAnim.setHeadingOffset(0.0f);
            } else {
                RiderAnim.setHeadingOffset(EA::Math::kPi);
            }
            RiderAnim.play(kAID_RSR_BS2FAKIE, 0, PLAY_FROM_START);
            RailTurn = kRailTurn_ToFakie;
            break;
        }
    }
}

void cRailSlideControl::changeFakie()
{
    IsRidingFakie = !IsRidingFakie;
    rotateOrientation(Up, EA::Math::kPi);
    cBoarder* rider = this;
    rider->Lean.X = -rider->Lean.X;
    rider->RiderAnim.IsFlipped = rider->IsRidingFakie;
    rider->LeanOffset.X = -rider->LeanOffset.X;
    rider->AirAdjRotFB = -rider->AirAdjRotFB;
    rider->AirAdjRotLR = -rider->AirAdjRotLR;
}

} // namespace ssx::online::tricky::ride
