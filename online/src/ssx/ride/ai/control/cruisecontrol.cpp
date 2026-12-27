// Copied from SSX (2000)'s decomp (ai/control/cruisecontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "ai/riderplayer.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Nothing held and no rail.
void cCruiseControl::gainFocus(int previous)
{
    cCruiseControlState::LookBehindSec = 0.0f;
    RailslideMode = kRSM_None;
    IsJumpHeld = 0;
}

// A frame on the snow: boost, lean, crouch and brake, punches and the look back. Holding jump goes over to the
// wind-up, unless the brake is on; a slow rider who crouches without turning pushes himself off; the reset button
// puts him back on the path.
void cCruiseControl::update(const tControlCmd& cmd)
{
    int anim = RiderAnim->CurrentAnimID;
    if (FinishTime >= 0 && anim != kAID_J_2GO) {
        setControlState(CS_FinishLine);
        return;
    }
    setupBoostWarp(cmd.CruiseCmd.getBoostHeld(), cmd.CruiseCmd.getBoostPressed());
    setupLean(cmd.CruiseCmd.getCruiseTurn());
    setupCrouchBrake(cmd.CruiseCmd.getCruiseCrouch(), cmd.CruiseCmd.getCruiseBrake());
    playPunchAnim(cmd.CruiseCmd.getShoveLeft(), cmd.CruiseCmd.getShoveRight());
    lookBehind();
    playLeanAnim();
    if (IsJumpHeld) {
        IsJumpHeld = cmd.CruiseCmd.JumpPressed || cmd.CruiseCmd.JumpHeld;
    } else if (cmd.CruiseCmd.JumpPressed) {
        IsJumpHeld = 1;
    }
    cPrewindControl& prewind = *Handler;
    int unknown = prewind.isAborted();
    if (unknown && !IsJumpHeld) {
        prewind.setAborted(0);
    }
    if (anim == kAID_J_2GO) {
        if (RiderAnim->isClipFinished()) {
            RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
            Lean.clear();
            Crouch.clear();
            Brake.clear();
        }
    } else if (!unknown && (cmd.CruiseCmd.AutoPop || IsJumpHeld)) {
        moveBrake(0.0f);
        if (Brake.X == 0.0f) {
            Handler->setAutoPop(cmd.CruiseCmd.getAutoPop());
            setControlState(CS_Prewind);
            beginHighlight();
        }
    } else if (Speed < 833.3333f && Crouch.X > 0.0f && EA::Math::fAbs(Lean.X) < 0.2f &&
               Brake.X == 0.0f) {
        RiderAnim->play(kAID_J_2GO, 0, kClipPoint_Start);
    }
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(101.46069f);
    }
}

void cCruiseControl::loseFocus(int next)
{
    setupBoostWarp(false, false);
}

// When he has had no extra animation for a second, turns his head to a rider close behind.
void cCruiseControl::lookBehind()
{
    if (ExtraAnim != kExtraAnim_None) {
        cCruiseControlState::LookBehindSec = 0.0f;
        return;
    }
    cCruiseControlState::LookBehindSec += TICK_DT;
    if (cCruiseControlState::LookBehindSec < 1.0f) {
        return;
    }
    for (int i = 0; i < gApplication.getGame()->AI->NumberOfRidersAllocated; i++) {
        if (i != AIIndex) {
            float angle = minradian(Slots[i].Theta - Heading);
            if (Slots[i].XYDist < 1000.6453f && EA::Math::fAbs(angle) > 2.0943952f) {
                ExtraAnim = kExtraAnim_HeadCheck;
                RiderAnim->GraftingMask = kJoints_HeadCheck;
                if ((angle < 0.0f) == IsRidingFakie) {
                    RiderAnim->play(kAID_R_HEADCHECKHS, 0, kClipPoint_Start);
                } else {
                    RiderAnim->play(kAID_R_HEADCHECKTS, 0, kClipPoint_Start);
                }
                RiderAnim->GraftingMask = ALL_JOINTS;
                return;
            }
        }
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// Turns the board round and plays the switch.
void cChangeFakieControl::gainFocus(int previous)
{
    IsRidingFakie ^= 1;
    rotateOrientation(Up, 3.1415927f);
    RiderAnim->changeHeadingOffset(-3.1415927f); // ONLINE: as SSX Tricky does; or what still fades out turns the board back for a moment
    RiderAnim->setHeadingOffset(IsRidingFakie ? 3.1415927f : 0.0f);
    cRiderAnim* player = RiderAnim;
    if (BoardKind == kBoard_Alpine) {
        if (IsRidingFakie != Entry->Goofy) {
            RiderAnim->play(kAID_R_SWITCH, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
        }
    } else {
        player->IsFlipped = IsRidingFakie ? kTrue : kFalse;
        RiderAnim->play(kAID_R_SWITCH, 0, kClipPoint_Start);
    }
}

// Rides on when the switch has played.
void cChangeFakieControl::update(const tControlCmd& cmd)
{
    int anim = RiderAnim->CurrentAnimID;
    if (anim == kAID_R_FAKIECRUISE) {
        setControlState(CS_FakieCruise);
    } else if (anim == kAID_RL_BASECYCLEFAST || anim == kAID_J_2GO) {
        if (cmd.CruiseCmd.JumpHeld || cmd.CruiseCmd.AutoPop) {
            Handler->setAutoPop(cmd.CruiseCmd.getAutoPop());
            setControlState(CS_Prewind);
        } else {
            setControlState(CS_Cruise);
        }
    }
    setupLean(cmd.CruiseCmd.getCruiseTurn());
    moveCrouch(cmd.CruiseCmd.getCruiseCrouch());
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(101.46069f);
    }
}

void cChangeFakieControl::loseFocus(int next)
{
    Lean.clear();
    Brake.clear();
}

void cBumpControl::gainFocus(int previous)
{
}

// Descriptive name: whether a sequence is of a kind (in line in airmotion.cpp, spincontrol.cpp and wipeoutmotion.cpp as well).
static inline bool isClipType(int clip, int type) { return gRiderSequenceInfo[clip].AnimCategory == type; }

void cBumpControl::update(const tControlCmd& cmd)
{
    setupLean(cmd.CruiseCmd.getCruiseTurn());
    setupCrouchBrake(0.0f, cmd.CruiseCmd.getCruiseBrake());
    cRiderAnim* player = RiderAnim;
    if (isClipType(player->CurrentAnimID, kAnimCategory_Bump)) {
        float angle = cBumpControlState::BumpAngle * player->getClipProgress();
        rotateOrientation(Up, BumpAngleDone - angle);
        BumpAngleDone = angle;
    } else if (cmd.CruiseCmd.JumpHeld || cmd.CruiseCmd.AutoPop) {
        Handler->setAutoPop(cmd.CruiseCmd.getAutoPop());
        setControlState(CS_Prewind);
    } else {
        setControlState(CS_Cruise);
    }
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(101.46069f);
    }
}

// Rides on straight.
void cBumpControl::loseFocus(int next)
{
    Lean.clear();
    Crouch.clear();
    Brake.clear();
    cBumpControlState::BumpAngle = 0.0f;
    BumpAngleDone = 0.0f;
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// Rides backwards until the player turns; then he swings round to that side.
void cFakieCruiseControl::update(const tControlCmd& cmd)
{
    cRiderAnim* player = RiderAnim;
    int anim = player->CurrentAnimID;
    if (anim == kAID_R_SWITCH180HS || anim == kAID_R_SWITCH180TS) {
        Velocity *= tickKeep(0.98f);
        Speed *= tickKeep(0.98f);
    } else if (anim == kAID_R_FAKIECRUISE) {
        float turn = cmd.CruiseCmd.getCruiseTurn();
        if (FinishTime >= 0) {
            turn = 1.0f;
        }
        if (EA::Math::fAbs(turn) > 0.5f || Forward * Velocity < 0.0f) {
            if (IsRidingFakie) {
                IsRidingFakie = 0;
                player->setHeadingOffset(0.0f);
                player->IsFlipped = kFalse;
            } else {
                IsRidingFakie = 1;
                player->setHeadingOffset(3.1415927f);
                player->IsFlipped = kTrue;
            }
            if (Entry->Goofy) {
                turn = -turn;
            }
            if (turn > 0.5f) {
                RiderAnim->play(kAID_R_SWITCH180HS, 0, kClipPoint_Start);
            } else if (turn < -0.5f) {
                RiderAnim->play(kAID_R_SWITCH180TS, 0, kClipPoint_Start);
            } else {
                rotateOrientation(Up, 3.1415927f);
                RiderAnim->changeHeadingOffset(-3.1415927f); // ONLINE: as above
                RiderAnim->play(kAID_R_UNSWITCH, 0, kClipPoint_Start);
            }
        }
    } else if (anim == kAID_RL_BASECYCLEFAST || anim == kAID_J_2GO) {
        setControlState(CS_Cruise);
    }
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(101.46069f);
    }
}

void cFakieCruiseControl::loseFocus(int next)
{
    Lean.clear();
    Brake.clear();
    Crouch.clear();
}

// Straightens up; jumps when he is upright.
void cJumpControl::update(const tControlCmd& cmd)
{
    if (Crouch.X == 0.0f) {
        applyJumpPop(630.8786f);
        setMotionState(MS_Air);
        releaseJump();
    } else {
        setupLean(0.0f);
    }
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(101.46069f);
    }
}

void cJumpControl::loseFocus(int next)
{
}

void cLandHardControl::gainFocus(int previous)
{
}

// Ends the landing highlight and lets go of lean, crouch and brake.
void cLandHardControl::loseFocus(int next)
{
    endHighlight();
    Lean.clear();
    Crouch.clear();
    Brake.clear();
}

// Can only steer a little and brake until the hard landing has played.
void cLandHardControl::update(const tControlCmd& cmd)
{
    cRiderAnim* player = RiderAnim;
    int anim = player->CurrentAnimID;
    if (anim == kAID_RL_BASECYCLEFAST) {
        if (cmd.CruiseCmd.JumpHeld || cmd.CruiseCmd.AutoPop) {
            Handler->setAutoPop(cmd.CruiseCmd.getAutoPop());
            setControlState(CS_Prewind);
        } else {
            setControlState(CS_Cruise);
        }
    } else if (anim == kAID_R_FAKIECRUISE) {
        setControlState(CS_FakieCruise);
    } else if (player->isClipFinished()) {
        if (anim == kAID_L_FAKIE) {
            RiderAnim->play(kAID_R_FAKIECRUISE, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
        }
    }
    if (Velocity * Forward < 0.0f) {
        setupLean(-cmd.CruiseCmd.getCruiseTurn());
    } else {
        setupLean(cmd.CruiseCmd.getCruiseTurn());
    }
    setupCrouchBrake(0.0f, cmd.CruiseCmd.getCruiseBrake());
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(101.46069f);
    }
}

// How deep the landing presses him down, by the speed he comes down with: a quarter at least.
void cLandNormalControl::setLandCrouch(float speed)
{
    speed *= -0.00045000002f;
    cLandNormalControlState::LandCrouch = speed;
    cLandNormalControlState::LandCrouch = bracket(0.25f, speed, 1.0f);
}

// Plays the arms of a landing on top of the other sequence: forwards, or to the side he slides to.
void cLandNormalControl::gainFocus(int previous)
{
    if (cLandNormalControlState::LandCrouch > 0.25f) {
        if (ExtraAnim != kExtraAnim_None) {
            cRiderAnim* player = RiderAnim;
            player->CurrentAnimID = removeExtraClips(&player->List);
        }
        unsigned int mask = kJoints_UpperBody;
        ExtraAnim = kExtraAnim_Land;
        RiderAnim->GraftingMask = mask;
        t4Vector direction = Velocity * (1.0f / Speed);
        direction = !(direction - Up * (direction * Up));
        if (EA::Math::fAbs(Forward * direction) > 0.866f) {
            RiderAnim->play(kAID_L_ARMS, 0, kClipPoint_Start);
        } else {
            float side = Side * direction;
            if (IsRidingFakie) {
                side = -side;
            }
            if (side > 0.0f) {
                RiderAnim->play(kAID_L_TS, 0, kClipPoint_Start);
            } else {
                RiderAnim->play(kAID_L_HS, 0, kClipPoint_Start);
            }
        }
        RiderAnim->GraftingMask = ALL_JOINTS;
    }
}

void cLandNormalControl::loseFocus(int next)
{
    endHighlight();
}

// Steers as ever, but is pressed down first.
void cLandNormalControl::update(const tControlCmd& cmd)
{
    if (cLandNormalControlState::LandCrouch <= Crouch.X) {
        if (cmd.CruiseCmd.JumpHeld || cmd.CruiseCmd.AutoPop) {
            Handler->setAutoPop(cmd.CruiseCmd.getAutoPop());
            setControlState(CS_Prewind);
        } else {
            setControlState(CS_Cruise);
        }
    }
    if (!(cmd.CruiseCmd.JumpHeld || cmd.CruiseCmd.AutoPop)) {
        if (Velocity * Forward < 0.0f) {
            setupLean(-cmd.CruiseCmd.getCruiseTurn());
        } else {
            setupLean(cmd.CruiseCmd.getCruiseTurn());
        }
    }
    if (Brake.X == 0.0f) {
        float crouch = cmd.CruiseCmd.getCruiseCrouch();
        Crouch.RateSlide(crouch < cLandNormalControlState::LandCrouch ? cLandNormalControlState::LandCrouch : crouch, 8.333333f);
    }
    if (cmd.CruiseCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.CruiseCmd.Reset;
        resetToPath(101.46069f);
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// Starts the crouch for a jump.
void cPrewindControl::gainFocus(int previous)
{
    Lean.RateSlide(0.0f, 6.6666665f);
    Brake.clear();
    cRiderAnim* player = RiderAnim;
    player->CurrentAnimID = removeExtraClips(&player->List);
    ExtraAnim = kExtraAnim_None;
    RiderAnim->play(kAID_J_PWDFWD, 0, kClipPoint_Start);
    cPrewindControlState::IsAborted = 0;
}

// Winds up for a spin or flip while the button is held, and jumps when it is let go. The player can give the jump up.
void cPrewindControl::update(const tControlCmd& cmd)
{
    if (cmd.PrewindCmd.JumpAbort || cPrewindControlState::IsAborted || FinishTime >= 0) {
        PrewindSpin.RateSlide(0.0f, 2.000505f);
        PrewindFlip.RateSlide(0.0f, 2.000505f);
        cPrewindControlState::IsAborted = 1;
        if (PrewindSpin.X == 0.0f && PrewindFlip.X == 0.0f) {
            RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
            setControlState(CS_Cruise);
            return;
        }
    } else if (cPrewindControlState::IsAutoPop ? Crouch.X == 1.0f : !cmd.PrewindCmd.JumpHeld) {
        Crouch.RateSlide(0.0f, 13.333333f);
        float spin = EA::Math::fAbs(PrewindSpin.X);
        LaunchAmount = Crouch.X;
        float flip = EA::Math::fAbs(PrewindFlip.X);
        if (spin < 0.2f) {
            tBoarderValue& value = PrewindSpin;
            value.clear();
            spin = value.Y;
        }
        if (flip < 0.2f) {
            tBoarderValue& value = PrewindFlip;
            value.clear();
            flip = value.Y;
        }
        if (spin != 0.0f || flip != 0.0f) {
            float angle = EA::Math::fATan2(flip, spin);
            if (angle > 1.3962256f) {
                PrewindSpin.clear();
            } else if (angle < 0.17457072f) {
                PrewindFlip.clear();
            }
        }
        RiderAnim->playPrewind();
        setControlState(CS_Jump);
        return;
    } else {
        setupBoostWarp(cmd.PrewindCmd.getBoostHeld(), false);
        moveCrouch(1.0f);
        float turn = bracket(-0.5f, cmd.PrewindCmd.getPrewindTurn(), 0.5f);
        if (Velocity * Forward > 0.0f) {
            setupLean(turn);
        } else if (turn != 0.0f) {
            cPrewindControlState::IsAborted = 1;
        }
        slidePrewind(cmd.PrewindCmd.getPrewindSpin(), 0, &PrewindSpin, 2.000505f);
        slidePrewind(cmd.PrewindCmd.getPrewindFlip(), IsRidingFakie ^ 1, &PrewindFlip, 2.000505f);
    }
    if (cmd.PrewindCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.PrewindCmd.Reset;
        resetToPath(101.46069f);
    }
}

// No boost and no brake.
void cPrewindControl::loseFocus(int next)
{
    setupBoostWarp(false, false);
    cBoarder* rider = this;
    rider->Brake.clear();
}

// Moves one of the prewind's directions towards the stick, as fast as the rider's prewind ability lets it.
void cPrewindControl::slidePrewind(float target, int flip, tBoarderValue* value, float rate)
{
    if (flip) {
        target = -target;
    }
    value->RateSlide(target, rate * EA::Math::fAbs(target - value->X) *
                                 (Entry->Stats[kAbility_Prewind] * 0.32901537f * (1.0f / 255.0f) + 0.8124317f));
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.
} // namespace ssx::online::ssx1::ride
