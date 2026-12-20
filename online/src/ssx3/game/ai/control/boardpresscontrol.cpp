// Copied from SSX 3 (the decomp's src/ai/control/boardpresscontrol.cpp).
#include "common.h"
#include "outside.h"
#include "ai/control/boardpresscontrol.h"
#include "ai/ridermetrix.h"
#include "ai/riderhandler.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// The two balance-rate graphs checkForWipeout blends (unnamed; small data in ai/ai, see docs/unnamed_symbols.md).
extern const t2Vector* kBPEasyBalanceRate;
extern const t2Vector* kBPHardBalanceRate;

void cBoardPressControl::gainFocus(eControlState prev)
{
    State = kBP_Into;
    JumpHeldSec = 0.0f;
    BalanceSec = 0.0f;
    OffBalanceSec = 0.0f;
    PressTimer = 0.0f;
    IsOllieHeld = false;
}

void cBoardPressControl::update(const tBoardPressCmd& cmd)
{
    if (checkForFinishLine() || checkForReset(cmd.Reset, eAR_None)
        || checkRailBoardCollisions() || checkAirMotion() || checkForPrewind(cmd.JumpHeld, cmd.JumpPressed)) {
        return;
    }
    setupBoostWarp(cmd.BoostHeld, cmd.BoostPressed);
    setupCrouchBrake(0.0f, 0.0f);
    {
        cRider* rider = this;
        if (rider->RailslideMode != kRSM_None) {
            rider->setupRailBalance(bracket(-0.5f, cmd.getRailBalance(), 0.5f));
        } else {
            // The turn the press leaves room for: none half way through a pivot.
            float pivot = EA::Math::fAbs(rider->BoardPressPivot.Value);
            float limit = pivot > 0.5f ? pivot - 0.5f : 0.5f - pivot;
            setupLean(bracket(-limit, cmd.getCruiseTurn(), limit));
        }
    }
    checkForReaction();
    checkForProximityAction();
    switch (State) {
    case kBP_Into:
        handleIntoState(cmd);
        break;
    case kBP_Balance:
        handleBalanceState(cmd);
        break;
    case kBP_IntoAir:
        handleIntoAirState(cmd);
        break;
    case kBP_Exit:
        handleExitState(cmd);
        break;
    }
}

void cBoardPressControl::loseFocus(eControlState next)
{
    PressMode = kPM_None;
    {
        cRider* rider = this;
        rider->BoardPressBal.Rate = TICK_DT;
        rider->BoardPressBal.Terminus = 0.0f;
    }
    {
        cRider* rider = this;
        rider->BoardPressInto.Rate = 2.0f * TICK_DT;
        rider->BoardPressInto.Terminus = 0.0f;
    }
}

// Turns the rider round during a board press: fakie, the animation's facing, the press side and the pivot.
void cBoardPressControl::changeFakieBoardPress()
{
    IsRidingFakie = !IsRidingFakie;
    RiderAnim->setHeadingOffset(IsRidingFakie ? EA::Math::kPi : 0.0f);
    RiderAnim->setIsFlipped(IsRidingFakie);
    if (RailslideMode == kRSM_Riding) {
        RailslideMode = kRSM_Fakie;
    } else if (RailslideMode == kRSM_Fakie) {
        RailslideMode = kRSM_Riding;
    }
    BoardPressPivot.Value = -BoardPressPivot.Value;
    BoardPressPivot.Terminus = -BoardPressPivot.Terminus;
    verifyRailslideModeDEBUG();
}

// In the air the press turns into an air pivot: once the pivot animation has (nearly) finished, the press and
// pivot points are awarded and the rider goes back to the air control. The raw animation IDs have no PSP name.
bool cBoardPressControl::checkAirMotion()
{
    int motionState = getMotionState();
    if (motionState != 1) {
        return false;
    }
    if (RailslideMode != kRSM_None) {
        RailslideMode = kRSM_None;
        verifyRailslideModeDEBUG();
    }
    int anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
    if (State == kBP_IntoAir) {
        bool done = false;
        if (anim == kAID_TailPivotL || anim == kAID_TailPivotR) {
            {
                cRider* rider = this;
                rider->BoardPressPivot.Terminus = 0.0f;
                rider->BoardPressPivot.Rate = rider->TimeWarp * (1.5f * TICK_DT);
            }
            done = EA::Math::fAbs(BoardPressPivot.Value) <= 0.15f;
        } else if (anim == kAID_NosePivotL || anim == kAID_NosePivotR) {
            if (BoardPressPivot.Value < 0.0f) {
                cRider* rider = this;
                rider->BoardPressPivot.Terminus = -1.0f;
                rider->BoardPressPivot.Rate = rider->TimeWarp * (1.5f * TICK_DT);
            } else {
                cRider* rider = this;
                rider->BoardPressPivot.Terminus = 1.0f;
                rider->BoardPressPivot.Rate = rider->TimeWarp * (1.5f * TICK_DT);
            }
            done = 0.85f <= EA::Math::fAbs(BoardPressPivot.Value);
        }
        if (!done) {
            return true;
        }
        flagEventBoostPowerUp(RiderMetrix->evPressPivot(PressMode), 1);
        flagEventBoostPowerUp(RiderMetrix->evPressEnd(), 1);
        RiderAnim->play(kAID_AirCycle, false, -1.0f);
        setControlState(CS_Spin);
        return true;
    }
    if (anim == kAID_TailPivotL || anim == kAID_TailPivotR || anim == kAID_NosePivotL || anim == kAID_NosePivotR) {
        State = kBP_IntoAir;
    } else {
        if (PressMode == kPM_Nose) {
            RiderAnim->play(kAID_NoseOllie, false, -1.0f);
        } else {
            RiderAnim->play(kAID_TailOllie, false, -1.0f);
        }
        setControlState(CS_Spin);
    }
    return true;
}

// Pushes the press into the board, or backs out if the stick is let go. The raw animation IDs have no PSP name.
void cBoardPressControl::handleIntoState(const tBoardPressCmd& cmd)
{
    float press = cmd.getBoardPress();
    float pivot = cmd.getBoardPivot();

    if (press == 0.0f && EA::Math::fAbs(pivot) < 0.5f) {
        {
            cRider* rider = this;
            rider->BoardPressInto.Rate = 2.0f * rider->TimeWarp * TICK_DT;
            rider->BoardPressInto.Terminus = 0.0f;
        }
        State = kBP_Exit;
        if (PressMode == kPM_Tail) {
            RiderAnim->play(kAID_TailOutof, false, -1.0f);
        } else {
            RiderAnim->play(kAID_NoseOutof, false, -1.0f);
        }
    } else {
        {
            cRider* rider = this;
            rider->BoardPressBal.Rate = rider->TimeWarp * TICK_DT;
            rider->BoardPressBal.Terminus = 0.5f;
        }
        {
            cRider* rider = this;
            rider->BoardPressInto.Rate = 2.0f * rider->TimeWarp * TICK_DT;
            rider->BoardPressInto.Terminus = 1.0f;
        }
        if (BoardPressInto.Value == 1.0f) {
            flagEventBoostPowerUp(RiderMetrix->evPressStart(PressMode), 1);
            State = kBP_Balance;
            if (PressMode == kPM_Tail) {
                RiderAnim->play(kAID_TailBalance, false, -1.0f);
                cRider* rider = this;
                rider->BoardPressPivot.Terminus = 1.0f;
                rider->BoardPressPivot.Value = 1.0f;
                rider->BoardPressPivot.Rate = 0.0f;
            } else {
                RiderAnim->play(kAID_NoseBalance, false, -1.0f);
                cRider* rider = this;
                rider->BoardPressPivot.Terminus = 0.0f;
                rider->BoardPressPivot.Value = 0.0f;
                rider->BoardPressPivot.Rate = 0.0f;
            }
        }
    }
}

void cBoardPressControl::handleBalanceState(const tBoardPressCmd& cmd)
{
    if (checkForFakie() || checkForOllie(cmd) || checkForPivot(cmd) || checkForWipeout(cmd)) {
        return;
    }
    if (checkForExit(cmd)) {
        {
            cRider* rider = this;
            rider->BoardPressInto.Rate = 2.0f * rider->TimeWarp * TICK_DT;
            rider->BoardPressInto.Terminus = 0.0f;
        }
        if (PressMode == kPM_Tail) {
            RiderAnim->play(kAID_TailOutof, false, -1.0f);
        } else {
            RiderAnim->play(kAID_NoseOutof, false, -1.0f);
        }
        State = kBP_Exit;
    }
}

void cBoardPressControl::handleIntoAirState(const tBoardPressCmd& cmd)
{
    State = kBP_Balance;
}

// While the press is backing out, pushing the stick hard the same way again goes back into it. Otherwise the
// press ends, returning to the rail or to normal control. The raw animation IDs have no PSP name.
void cBoardPressControl::handleExitState(const tBoardPressCmd& cmd)
{
    tAIAnimID anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
    if ((anim == kAID_TailOutof || anim == kAID_NoseOutof) && BoardPressInto.Value > 0.0f) {
        float press = cmd.getBoardPress();
        if ((press < -0.5f && anim == kAID_TailOutof) || (press > 0.5f && anim == kAID_NoseOutof)) {
            if (press < 0.0f) {
                RiderAnim->play(kAID_TailInto, false, -1.0f);
                PressMode = kPM_Tail;
            } else {
                RiderAnim->play(kAID_NoseInto, false, -1.0f);
                PressMode = kPM_Nose;
            }
            {
                cRider* rider = this;
                rider->BoardPressInto.Rate = 2.0f * rider->TimeWarp * TICK_DT;
                rider->BoardPressInto.Terminus = 1.0f;
            }
            State = kBP_Into;
        }
    } else {
        if (PressMode == kPM_Nose || PressMode == kPM_Tail) {
            flagEventBoostPowerUp(RiderMetrix->evPressEnd(), 1);
        }
        if (getMotionState() == MS_Railslide) {
            RiderHandler->playGainFocusAnim(false);
            setControlState(CS_Railslide);
        } else {
            undoRailslideModeOrientation();
            setControlState(CS_Cruise);
        }
    }
}

// Swaps between the nose and tail press when the rider rides fakie. The raw animation IDs have no PSP name.
bool cBoardPressControl::checkForFakie()
{
    // The animation IDs have no PS2 names: 0x25 and 0x26, then 0x1D and 0x1E, are the two pivots; 0x1C and
    // 0x24 are what plays after them.
    tAIAnimID anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
    if (anim == kAID_NoseChangeFakie || anim == kAID_TailChangeFakie) {
        return true;
    }
    if (anim == kAID_TailPivotL || anim == kAID_TailPivotR || anim == kAID_NosePivotL || anim == kAID_NosePivotR) {
        return false;
    }
    if (getMotionState() == MS_Ground && SpinAngVel == 0.0f && isChangeFakieGround()) {
        if (PressMode == kPM_Nose) {
            RiderAnim->play(kAID_NoseChangeFakie, false, -1.0f);
            PressMode = kPM_Tail;
        } else {
            RiderAnim->play(kAID_TailChangeFakie, false, -1.0f);
            PressMode = kPM_Nose;
        }
        return true;
    }
    return false;
}

// Releasing the ollie button pops the rider into the air. The raw animation IDs have no PSP name.
bool cBoardPressControl::checkForOllie(const tBoardPressCmd& cmd)
{
    if (cmd.OllieHeld) {
        IsOllieHeld = true;
    }
    bool released = IsOllieHeld && !cmd.OllieHeld;
    cRider* rider = this;
    float pivot = EA::Math::fAbs(rider->BoardPressPivot.Value);
    if (released) {
        blendOutOfPivot();
        if (pivot > 0.5f) {
            RiderAnim->play(kAID_TailOllie, false, -1.0f);
        } else {
            RiderAnim->play(kAID_NoseOllie, false, -1.0f);
        }
        if (RailslideMode != kRSM_None) {
            RailslideMode = kRSM_None;
            verifyRailslideModeDEBUG();
        }
        applyJumpPop(1.0f);
        setMotionState(MS_Air);
        setControlState(CS_Spin);
        gSSXAudio->Lift(this);
        return true;
    }
    return false;
}

// Turns the board pivot towards the angle of the stick. Part way round it plays the pivot animation for the
// press and side, turning the rider round first when no pivot is playing yet. The raw animation IDs have no
// PSP name.
bool cBoardPressControl::checkForPivot(const tBoardPressCmd& cmd)
{
    float press = cmd.getBoardPress();
    float pivot = cmd.getBoardPivot();
    float stick = EA::Math::fAbs(pivot) < EA::Math::fAbs(press) ? EA::Math::fAbs(press) : EA::Math::fAbs(pivot);

    if (stick < 0.1f || Velocity * SlipDir < 0.0f || IsOllieHeld) {
        autoCompletePivot();
        cRider* rider = this;
        float amount = EA::Math::fAbs(rider->BoardPressPivot.Value);
        if (!(amount <= 0.2f) && !(amount >= 0.8f)) {
            return true;
        }
        if (stick < 0.1f) {
            PressTimer = 1.0f;
        }
    } else {
        if (IsRidingFakie) {
            pivot = -pivot;
        }
        float angle = EA::Math::fATan2(pivot, press);
        float current = BoardPressPivot.Value * EA::Math::kPi;
        float diff = minradian(angle - current);

        int anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
        bool pivoting = false;
        if (anim == kAID_TailPivotL || anim == kAID_TailPivotR || anim == kAID_NosePivotL || anim == kAID_NosePivotR) {
            pivoting = true;
        }

        if (!pivoting && EA::Math::fAbs(diff) >= deg2rad(27.0f)) {
            cRider* rider = this;
            if (EA::Math::fAbs(rider->BoardPressPivot.Value) > 0.5f) {
                if (diff > 0.0f) {
                    rider->BoardPressPivot.Terminus = -0.85f;
                    rider->BoardPressPivot.Value = -0.85f;
                    rider->BoardPressPivot.Rate = 0.0f;
                } else {
                    rider->BoardPressPivot.Terminus = 0.85f;
                    rider->BoardPressPivot.Value = 0.85f;
                    rider->BoardPressPivot.Rate = 0.0f;
                }
            } else {
                if (diff < 0.0f) {
                    rider->BoardPressPivot.Terminus = -0.15f;
                    rider->BoardPressPivot.Value = -0.15f;
                    rider->BoardPressPivot.Rate = 0.0f;
                } else {
                    rider->BoardPressPivot.Terminus = 0.15f;
                    rider->BoardPressPivot.Value = 0.15f;
                    rider->BoardPressPivot.Rate = 0.0f;
                }
            }
        } else {
            float delta = diff * TICK_DT * (2.0f * TimeWarp);
            float turned;
            if (current < 0.0f && delta > 0.0f) {
                turned = minradian(current + delta - 6.2831855f);
            } else if (current > 0.0f && delta < 0.0f) {
                turned = minradian(current + delta + 6.2831855f);
            } else {
                turned = minradian(current + delta);
            }
            float value = turned * (1.0f / EA::Math::kPi);
            cRider* rider = this;
            rider->BoardPressPivot.Terminus = value;
            rider->BoardPressPivot.Value = value;
            rider->BoardPressPivot.Rate = 0.0f;
        }

        cRider* rider = this;
        float amount = EA::Math::fAbs(rider->BoardPressPivot.Value);
        if (amount >= 0.15f && amount <= 0.85f) {
            rider->BoardPressBal.RateSlide(0.5f, rider->TimeWarp * TICK_DT);
            int next;
            if (PressMode == kPM_Nose) {
                next = BoardPressPivot.Value > 0.0f ? 0x1D : 0x1E;
            } else {
                next = BoardPressPivot.Value > 0.0f ? 0x25 : 0x26;
            }
            if (anim != next) {
                if (!pivoting) {
                    changeFakieBoardPress();
                }
                RiderAnim->play(static_cast<tAIAnimID>(next), false, -1.0f);
            }
            return true;
        }
    }
    blendOutOfPivot();
    return false;
}

// Steers the press balance toward the stick (all the way once the press has been held a second) and wipes the
// rider out after a second fully off balance.
bool cBoardPressControl::checkForWipeout(const tBoardPressCmd& cmd)
{
    float dt = TimeWarp * TICK_DT;
    BalanceSec += dt;
    if (BoardPressBal.Value == 1.0f) {
        OffBalanceSec += dt;
    } else {
        OffBalanceSec = 0.0f;
    }
    float press = cmd.getBoardPress();
    if (PressMode == kPM_Tail) {
        press = ps2_max(-press, 0.0f);
    } else {
        press = ps2_max(press, 0.0f);
    }
    if (BalanceSec <= 1.0f) {
        press = ps2_min(press, BalanceSec * 0.5f + 0.5f);
    } else {
        float pivot = EA::Math::fAbs(cmd.getBoardPivot());
        float stick = press <= pivot ? pivot : press;
        press = 0.0f;
        if (stick > 0.5f) {
            press = 1.0f;
        }
    }
    float rate;
    if ((press <= 0.5f && BoardPressBal.Value > 0.5f) || (press >= 0.5f && BoardPressBal.Value < 0.5f)) {
        rate = 1.0f;
    } else {
        float low = cfmGraphEval(kBPEasyBalanceRate, BoardPressBal.Value);
        float high = cfmGraphEval(kBPHardBalanceRate, BoardPressBal.Value);
        float t = ps2_min(BalanceSec * 0.2000089586f, 1.0f);
        rate = low * (1.0f - t) + high * t;
        if (BoardPressBal.Value > 0.8f) {
            cAudioInterface::bxAudio()->PlayBoardPressWipeoutSpeech(this);
        }
    }
    BoardPressBal.RateSlide(press, rate * dt);
    if (OffBalanceSec > 1.0f) {
        float speed = ~Velocity;
        tCollideInfo info;
        info.Pos = Orientation.P;
        info.Reflect = -t4Vector::ZAxis;
        info.Vel = speed;
        if (speed > 0.001f) {
            info.Direct = Velocity / speed;
        } else {
            info.Direct = t4Vector::ZAxis;
        }
        if (PressMode == kPM_Tail) {
            flagEventWipeout(kAID_WH_TailBwd2FwdFaceUp, false, SurfaceType, info);
        } else {
            flagEventWipeout(kAID_WH_NoseFwd2FwdFaceDown, false, SurfaceType, info);
        }
        return true;
    }
    return false;
}

// Ends the press once the stick has been let go long enough, or pushed the other way.
bool cBoardPressControl::checkForExit(const tBoardPressCmd& cmd)
{
    float press = cmd.getBoardPress();
    float pivot = cmd.getBoardPivot();

    if (press == 0.0f && EA::Math::fAbs(pivot) < 0.5f) {
        PressTimer += TimeWarp * TICK_DT;
    } else {
        PressTimer = 0.0f;
    }

    if (PressTimer > 0.5f || (PressMode == kPM_Tail && press > 0.8f)
        || (PressMode == kPM_Nose && press < -0.8f)) {
        cRider* rider = this;
        rider->BoardPressBal.Rate = 2.0f * rider->TimeWarp * TICK_DT;
        rider->BoardPressBal.Terminus = 0.0f;
        if (BoardPressBal.Value < 0.5f) {
            return true;
        }
    }
    if (BoardPressBal.Value == 0.0f) {
        return true;
    }
    return false;
}

void cBoardPressControl::forceExit()
{
    autoCompletePivot();
    blendOutOfPivot();
    cRider* rider = this;
    if (rider->PressMode == kPM_Nose || rider->PressMode == kPM_Tail) {
        flagEventBoostPowerUp(rider->RiderMetrix->evPressEnd(), 1);
    }
}

void cBoardPressControl::autoCompletePivot()
{
    cRider* rider = this;
    if (rider->BoardPressPivot.Value < -0.5f) {
        rider->BoardPressPivot.Terminus = -1.0f;
        rider->BoardPressPivot.Rate = rider->TimeWarp * (1.5f * TICK_DT);
    } else if (rider->BoardPressPivot.Value > 0.5f) {
        rider->BoardPressPivot.Terminus = 1.0f;
        rider->BoardPressPivot.Rate = rider->TimeWarp * (1.5f * TICK_DT);
    } else {
        rider->BoardPressPivot.Terminus = 0.0f;
        rider->BoardPressPivot.Rate = rider->TimeWarp * (1.5f * TICK_DT);
    }
}

// Finishes whichever pivot is playing: less than half way it goes back, otherwise it completes (turning
// the rider round for the other direction).
void cBoardPressControl::blendOutOfPivot()
{
    // The animation IDs have no PS2 names: 0x25 and 0x26, then 0x1D and 0x1E, are the two pivots; 0x1C and
    // 0x24 are what plays after them.
    tAIAnimID anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
    if (anim == kAID_TailPivotL || anim == kAID_TailPivotR) {
        if (EA::Math::fAbs(BoardPressPivot.Value) <= 0.5f) {
            flagEventBoostPowerUp(RiderMetrix->evPressPivot(PressMode), 1);
            RiderAnim->play(kAID_NoseBalance, false, -1.0f);
            PressMode = kPM_Nose;
        } else {
            changeFakieBoardPress();
            RiderAnim->play(kAID_TailBalance, false, -1.0f);
        }
    } else if (anim == kAID_NosePivotL || anim == kAID_NosePivotR) {
        if (EA::Math::fAbs(BoardPressPivot.Value) >= 0.5f) {
            flagEventBoostPowerUp(RiderMetrix->evPressPivot(PressMode), 1);
            RiderAnim->play(kAID_TailBalance, false, -1.0f);
            PressMode = kPM_Tail;
        } else {
            changeFakieBoardPress();
            RiderAnim->play(kAID_NoseBalance, false, -1.0f);
        }
    }
}

} // namespace ssx::online::ssx3::game
