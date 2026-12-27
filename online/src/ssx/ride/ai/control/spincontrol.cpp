// Copied from SSX (2000)'s decomp (ai/control/spincontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "math/quat.h"
#include "ai/riderplayer.h"
#include "ai/riderscore.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
void turnBoardBySticks(cAirControl* control, const tControlCmd& cmd, int active);

// Descriptive name: keeps the pair of ends at least the limit from zero, on the side the first is on.
static inline void keepTurning(float& high, float& low, float limit)
{
    if (high < 0.0f) {
        if (-limit < low) {
            low = -limit;
            if (-limit < high) {
                high = -limit;
            }
        }
    } else {
        if (high < limit) {
            high = limit;
            if (low < limit) {
                low = limit;
            }
        }
    }
}

// Descriptive name: the angle of the vector (x, y), from fATan.
static inline float arcTangent(float y, float x)
{
    if (x == 0.0f) {
        if (y == 0.0f) {
            return y;
        }
        if (0.0f <= y) {
            return 1.57079637f;
        }
        return -1.57079637f;
    }
    float angle = EA::Math::fATan(y / x);
    if (x < 0.0f) {
        if (0.0f < y) {
            angle += 3.1415927f;
        } else {
            angle -= 3.1415927f;
        }
    }
    return angle;
}

// Descriptive name.
static inline bool isClipType(int clip, int type) { return gRiderSequenceInfo[clip].AnimCategory == type; }

// The inverse rotation in line, the form this game's tquat::xform has (math/quat.h's invxform calls out of line).
static inline t4Vector unrotate(const tquat& q, const t4Vector& v)
{
    ASSERT(v.Vector.W == 0.0f);
    const t3Vector& axis = q.imaginary();
    const t3Vector& p = reinterpret_cast<const t3Vector&>(v);
    t3Vector cross = axis % p;
    t3Vector cross2 = axis % cross;
    return t4Vector(p - (q.W + q.W) * cross + 2.0f * cross2, 0.0f);
}

// Off an edge without a jump: comes to rest from the lean and the prewind, then the player can steer in the air.
void cNaturalAirControl::update(const tControlCmd& cmd)
{
    int animation = RiderAnim->CurrentAnimID;
    if (animation == kAID_A_FALLRECOVER) {
        Crouch.set(1.0f);
    } else {
        moveCrouch(cmd.NaturalAirCmd.getCruiseCrouch());
    }
    int flag = cmd.NaturalAirCmd.GrabPressed;
    if (Brake.X == 0.0f && Lean.X == 0.0f && PrewindSpin.X == 0.0f && PrewindFlip.X == 0.0f) {
        if (cmd.NaturalAirCmd.getCruiseTurn() != 0.0f || Crouch.X < 0.5f || flag) {
            if (animation != kAID_A_FALLRECOVER) {
                AirCycle.set(1.0f - Crouch.X);
                if (AirPredictor.getTotalAirTime() > 0.35f) {
                    RiderAnim->playRailDismount();
                }
                setControlState(CS_Air);
            }
        }
    } else if (flag) {
        Lean.RateSlide(0.0f, 4.0f);
        PrewindSpin.RateSlide(0.0f, 4.0f);
        PrewindFlip.RateSlide(0.0f, 4.0f);
    } else if (Lean.Z == 0.0f) {
        Lean.RateSlide(0.0f, 4.0f);
        if (PrewindSpin.X != 0.0f && cmd.NaturalAirCmd.getPrewindSpin() == 0.0f) {
            PrewindSpin.RateSlide(0.0f, 4.0f);
        }
        if (PrewindFlip.X != 0.0f && cmd.NaturalAirCmd.getPrewindFlip() == 0.0f) {
            PrewindFlip.RateSlide(0.0f, 4.0f);
        }
    } else {
        setupLean(cmd.NaturalAirCmd.getCruiseTurn());
        if (EA::Math::fAbs(cNaturalAirControlState::StartLean) <= EA::Math::fAbs(Lean.X)) {
            Lean.X = cNaturalAirControlState::StartLean;
        } else {
            Lean.RateSlide(0.0f, 4.0f);
        }
    }
    if (cmd.NaturalAirCmd.Reset) {
        resetToPath(101.46069f);
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// The speeds between which the player can change the spin and the flip: faster after a trick with boost, slower in
// fakie.
void cSpinControl::gainFocus(int previous)
{
    ASSERT(SpinAngle == 0.0f);
    ASSERT(FlipAngle == 0.0f);
    if (0.0f < TrickBoostSec) {
        SpinSpeed *= 1.6f;
        FlipSpeed *= 1.6f;
        TrickBoostSec = 0.0f;
    }
    if (IsRidingFakie != Entry->Goofy) {
        SpinSpeed *= 0.8f;
        FlipSpeed *= 0.8f;
    }
    if (SpinSpeed > 0.0f) {
        cSpinControlState::MaxSpinSpeed = SpinSpeed;
        cSpinControlState::MinSpinSpeed = SpinSpeed * 0.3f;
        cSpinControlState::LeastSpinSpeed = SpinSpeed < 1.39626336f ? SpinSpeed : 1.39626336f;
        gpBXAudio->PlaySpinWindUp(this);
    } else if (SpinSpeed < 0.0f) {
        cSpinControlState::MinSpinSpeed = SpinSpeed;
        cSpinControlState::MaxSpinSpeed = SpinSpeed * 0.3f;
        cSpinControlState::LeastSpinSpeed = -SpinSpeed < 1.39626336f ? -SpinSpeed : 1.39626336f;
        gpBXAudio->PlaySpinWindUp(this);
    } else {
        cSpinControlState::LeastSpinSpeed = 0.0f;
        cSpinControlState::MaxSpinSpeed = 0.0f;
        cSpinControlState::MinSpinSpeed = 0.0f;
    }
    if (FlipSpeed > 0.0f) {
        cSpinControlState::MaxFlipSpeed = FlipSpeed;
        cSpinControlState::MinFlipSpeed = FlipSpeed * 0.3f;
        cSpinControlState::LeastFlipSpeed = FlipSpeed < 1.39626336f ? FlipSpeed : 1.39626336f;
        gpBXAudio->PlayFlipWindUp(this);
    } else if (FlipSpeed < 0.0f) {
        cSpinControlState::MinFlipSpeed = FlipSpeed;
        cSpinControlState::MaxFlipSpeed = FlipSpeed * 0.3f;
        cSpinControlState::LeastFlipSpeed = -FlipSpeed < 1.39626336f ? -FlipSpeed : 1.39626336f;
        gpBXAudio->PlayFlipWindUp(this);
    } else {
        LeastFlipSpeed = 0.0f;
        cSpinControlState::MaxFlipSpeed = 0.0f;
        cSpinControlState::MinFlipSpeed = 0.0f;
    }
    cSpinControlState::SpinState = 0;
    getAirTurn(&static_cast<cSpinControlState*>(this)->LandTurnAxis.Vector.X, &static_cast<cSpinControlState*>(this)->LandTurnAngle);
}

// Spins and flips the rider by the sticks, and brings him round to land when they are let go.
void cSpinControl::update(const tControlCmd& cmd)
{
    float time = TimeWarp * TICK_DT;
    if (0.0f < AirPredictor.getAirTimeLeft() && cSpinControlState::LandTurnAngle != 0.0f) {
        float sine;
        float cosine;
        fSinCos(cSpinControlState::LandTurnAngle *
                          (time / (AirPredictor.getAirTimeLeft() + AirPredictor.getCurAirTime())) * 0.5f,
                      &sine, &cosine);
        tquat turn(cosine, sine * LandTurnAxis.Vector.X, sine * LandTurnAxis.Vector.Y, sine * LandTurnAxis.Vector.Z);
        Rotation *= turn;
        updateOrientationImplicit();
    }
    SpinAngle += SpinSpeed * time;
    FlipAngle += FlipSpeed * time;
    if (Entry->Goofy) {
        getScoring()->evSpin(static_cast<int>(-SpinAngle * 57.2957764f));
    } else {
        getScoring()->evSpin(static_cast<int>(SpinAngle * 57.2957764f));
    }
    getScoring()->evFlip(static_cast<int>(FlipAngle * 57.2957764f));

    float spin = cmd.SpinCmd.getSpin();
    float flip = cmd.SpinCmd.getFlip();
    if (IsLateSpin && !cmd.SpinCmd.LateSpinMode) {
        spin = cmd.SpinCmd.LateSpin;
        flip = cmd.SpinCmd.LateFlip;
    }
    if ((spin == 0.0f && flip == 0.0f) || cSpinControlState::SpinState == 2) {
        if (cSpinControlState::SpinState != 2) {
            cRiderAnim* clip = RiderAnim;
            clip->FrameRateFactor = Entry->Stats[kAbility_Spin] * 0.674178123f * (1.0f / 255.0f) + 0.544913888f;
            clip->playSpinExit();
            RiderAnim->FrameRateFactor = 1.0f;
            cSpinControlState::SpinState = 2;
            if (cSpinControlState::MaxSpinSpeed < 0.0f) {
                cSpinControlState::MaxSpinSpeed = 0.0f;
            } else {
                cSpinControlState::MinSpinSpeed = 0.0f;
            }
            cSpinControlState::LeastSpinSpeed = 0.0f;
            if (cSpinControlState::MaxFlipSpeed < cSpinControlState::LeastSpinSpeed) {
                cSpinControlState::MaxFlipSpeed = cSpinControlState::LeastSpinSpeed;
            } else {
                cSpinControlState::MinFlipSpeed = cSpinControlState::LeastSpinSpeed;
            }
            LeastFlipSpeed = 0.0f;
            int animation = RiderAnim->CurrentAnimID;
            if (animation == kAID_A_OUTOFSPINBS || animation == kAID_A_OUTOFSPINFS) {
                cSpinControlState::OutOfSpinPercent = 0.0f;
                cSpinControlState::OutOfSpinAngle = 3.1415927f;
                if (IsRidingFakie) {
                    cSpinControlState::OutOfSpinAngle = -cSpinControlState::OutOfSpinAngle;
                }
                if (animation == kAID_A_OUTOFSPINFS) {
                    cSpinControlState::OutOfSpinAngle = -cSpinControlState::OutOfSpinAngle;
                }
            } else {
                cSpinControlState::OutOfSpinAngle = 0.0f;
            }
        } else {
            cRiderAnim* player = RiderAnim;
            int animation = player->CurrentAnimID;
            if (animation == kAID_A_OUTOFSPINBS || animation == kAID_A_OUTOFSPINFS) {
                float frame = player->getClipProgress();
                float turned = (frame - cSpinControlState::OutOfSpinPercent) * 3.1415927f;
                cSpinControlState::OutOfSpinPercent = frame;
                if (IsRidingFakie) {
                    turned = -turned;
                }
                if (animation == kAID_A_OUTOFSPINFS) {
                    turned = -turned;
                }
                SpinAngle += turned;
                cSpinControlState::OutOfSpinAngle -= turned;
            }
        }
        float spinLeft = minradian(SpinAngle + cSpinControlState::OutOfSpinAngle);
        if (EA::Math::fAbs(spinLeft) < 0.698131681f) {
            spinLeft = -spinLeft;
        } else if (2.44346094f < EA::Math::fAbs(spinLeft)) {
            spinLeft = -minradian(spinLeft - 3.1415927f);
        } else if (0.0f < cSpinControlState::MaxSpinSpeed) {
            if (spinLeft < 0.0f) {
                spinLeft += 3.1415927f;
            }
        } else {
            if (0.0f < spinLeft) {
                spinLeft -= 3.1415927f;
            }
        }
        float flipLeft = minradian(FlipAngle);
        if (EA::Math::fAbs(flipLeft) < 0.698131681f) {
            flipLeft = -flipLeft;
        } else if (0.0f < cSpinControlState::MaxFlipSpeed) {
            if (flipLeft < 0.0f) {
                flipLeft += 6.2831855f;
            }
        } else {
            if (0.0f < flipLeft) {
                flipLeft -= 6.2831855f;
            }
        }
        float speed = (Entry->Stats[kAbility_Spin] * 0.674178123f * (1.0f / 255.0f) + 0.544913888f) * 150.536652f;
        // PORT: speeds, so by the original's step whatever the update rate.
        SpinSpeed = speed * spinLeft * (TimeWarp * (1.0f / 60.0f));
        FlipSpeed = speed * flipLeft * (TimeWarp * (1.0f / 60.0f));
    } else {
        spin *= EA::Math::fAbs(cSpinControlState::MinSpinSpeed + cSpinControlState::MaxSpinSpeed);
        flip *= -EA::Math::fAbs(cSpinControlState::MinFlipSpeed + cSpinControlState::MaxFlipSpeed);
        SpinSpeed = rateslide(SpinSpeed, spin, time * 75.0f);
        FlipSpeed = rateslide(FlipSpeed, flip, time * 75.0f);
    }

    float decay = tickKeep(Entry->Stats[kAbility_Spin] * 0.00201433897f * (1.0f / 255.0f) + 0.99301171f);
    cSpinControlState::MinFlipSpeed *= decay;
    cSpinControlState::MaxFlipSpeed *= decay;
    cSpinControlState::MinSpinSpeed *= decay;
    cSpinControlState::MaxSpinSpeed *= decay;
    keepTurning(cSpinControlState::MinSpinSpeed, cSpinControlState::MaxSpinSpeed, cSpinControlState::LeastSpinSpeed);
    keepTurning(cSpinControlState::MinFlipSpeed, cSpinControlState::MaxFlipSpeed, LeastFlipSpeed);
    SpinSpeed = bracket(cSpinControlState::MinSpinSpeed, SpinSpeed, cSpinControlState::MaxSpinSpeed);
    FlipSpeed = bracket(cSpinControlState::MinFlipSpeed, FlipSpeed, cSpinControlState::MaxFlipSpeed);

    switch (cSpinControlState::SpinState) {
    case 0:
        if (isClipType(RiderAnim->CurrentAnimID, kAnimCategory_SpinCycle)) {
            cSpinControlState::SpinState = 1;
        }
        break;
    case 2:
        if (EA::Math::fAbs(SpinSpeed) < 0.7f && EA::Math::fAbs(FlipSpeed) < 0.7f) {
            cRiderAnim* player = RiderAnim;
            if (player->CurrentAnimID == kAID_A_OUTOFSPINBS || player->CurrentAnimID == kAID_A_OUTOFSPINFS) {
                if (!player->isClipFinished()) {
                    break;
                }
            }
            if (isClipType(RiderAnim->CurrentAnimID, kAnimCategory_SpinChange) ||
                isClipType(RiderAnim->CurrentAnimID, kAnimCategory_SpinCycle)) {
                RiderAnim->play(kAID_J_AIRT2S, 0, kClipPoint_Start);
            }
            getScoring()->evSpinEnd();
            AirCycle.clear();
            setControlState(CS_Air);
        }
        // fall through
    case 1:
        if (updateTweak(cmd.SpinCmd.getTweak(), cmd.SpinCmd.GrabID)) {
            AirCycle.clear();
        }
        break;
    }
    if (cmd.SpinCmd.Reset) {
        resetToPath(101.46069f);
    }
}

// Takes the spin and the flip into the rider's rotation, and moves him so that he turns about his middle.
void cSpinControl::loseFocus(int next)
{
    if (SpinAngle == 0.0f && FlipAngle == 0.0f) {
        return;
    }
    float sine;
    float cosine;
    fSinCos(SpinAngle * -0.5f, &sine, &cosine);
    tquat rotation(cosine, 0.0f, 0.0f, sine);
    fSinCos(FlipAngle * -0.5f, &sine, &cosine);
    rotation *= tquat(cosine, sine, 0.0f, 0.0f);
    Rotation *= rotation;
    updateOrientationImplicit();
    const tBlendedPose* body = &Model.Poses[kModelPart_Body];
    t4Vector pivot(0.0f, 0.0f, (body->Scale.Vector.X * body->Position).Vector.Z, 0.0f);
    Position += Rotation.xform(unrotate(rotation, pivot) - pivot);
    SpinAngle = 0.0f;
    FlipAngle = 0.0f;
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// Works out how he has to turn to land well.
void cAirControl::gainFocus(int previous)
{
    cAirControlState::TurnDirection = 0.0f;
    cAirControlState::IsWaitingForStick = 1;
    cAirControlState::TiltDirection = 0.0f;
    cAirControlState::IsAdjusting = 0.0f;
    cAirControlState::IsTiltReversed = cAirControlState::TurnDirection < Velocity * Forward || Up.Vector.Z < cAirControlState::TurnDirection;
    AirTurn.clear();
    AirTilt.clear();
    getAirTurn(&this->cAirControlState::LandTurnAxisX, &this->cAirControlState::LandTurnLeft);
}

// Holds the rider's pose while the sticks move him, starts a flip or a spin from it and turns him back.
void cAirControl::update(const tControlCmd& cmd)
{
    int animation = RiderAnim->CurrentAnimID;
    if (animation != kAID_J_AIRT2S && animation != kAID_A_LANDBOBBLE) {
        AirCycle.clear();
        if (animation == kAID_A_FAKIETOAIR) {
            if (cmd.AirCmd.Reset) {
                resetToPath(101.46069f);
            }
            return;
        }
        if (animation == kAID_AA_BWD) {
            playLandBobble();
        }
    } else if (Velocity * Forward < 0.0f && !cAirControlState::IsAdjusting && BoardKind != kBoard_Alpine) {
        cAirControlState::IsTiltReversed ^= 1;
        IsRidingFakie ^= 1;
        rotateOrientation(Up, 3.1415927f);
        RiderAnim->changeHeadingOffset(-3.1415927f); // ONLINE: as in cruisecontrol.cpp
        RiderAnim->setHeadingOffset(IsRidingFakie ? 3.1415927f : 0.0f);
        RiderAnim->IsFlipped = IsRidingFakie ? kTrue : kFalse;
        RiderAnim->play(kAID_A_FAKIETOAIR, 0, kClipPoint_Start);
    } else {
        playLandBobble();
        if (0.0f < Velocity.Vector.Z) {
            AirCycle.RateSlide(0.0f, 2.16666675f);
        } else {
            float left = AirPredictor.getAirTimeLeft() - 0.25f;
            if (0.0f < left) {
                AirCycle.RateSlide(1.0f - left / (left + EA::Math::fAbs(AirPredictor.getApexTimeLeft())), 3.33333325f);
            } else {
                AirCycle.RateSlide(1.0f, 3.33333325f);
            }
        }
    }

    bool moving = cmd.AirCmd.getAirTurn() != 0.0f || cmd.AirCmd.getAirTilt() != 0.0f;
    bool free = !updateTweak(cmd.AirCmd.getTweak(), cmd.AirCmd.GrabID);
    if (free) {
        playPunchAnim(cmd.AirCmd.getShoveLeft(), cmd.AirCmd.getShoveRight());
        if (cAirControlState::IsWaitingForStick) {
            if (moving) {
                RiderAnim->play(kAID_AA_BWD, 0, kClipPoint_Start);
                cAirControlState::IsWaitingForStick = 0;
            } else {
                free = false;
            }
        } else if (!cAirControlState::IsAdjusting) {
            RiderAnim->play(kAID_AA_BWD, 0, kClipPoint_Start);
        }
        float x;
        float y;
        if (cmd.AirCmd.LateSpinMode) {
            x = cmd.AirCmd.getAirTurn();
            y = -cmd.AirCmd.getAirTilt();
        } else if (static_cast<float>(cmd.AirCmd.LateSpin) != 0.0f ||
                   static_cast<float>(cmd.AirCmd.LateFlip) != 0.0f) {
            x = cmd.AirCmd.LateSpin;
            y = -static_cast<float>(cmd.AirCmd.LateFlip);
        } else {
            goto still;
        }
        if (x != 0.0f || y != 0.0f) {
            float angle = arcTangent(EA::Math::fAbs(y), EA::Math::fAbs(x));
            if (1.39622557f < angle) {
                x = 0.0f;
            } else if (angle < 0.174570724f) {
                y = 0.0f;
            }
            if (IsRidingFakie) {
                y = -y;
            }
            float scale = Entry->Stats[kAbility_Spin] * 0.674178123f * (1.0f / 255.0f) + 0.544913888f;
            float spin = scale * x * 5.25308037f;
            float flip = scale * y * 5.25308037f;
            if (IsRidingFakie) {
                flip = -flip;
            }
            Handler->setSpeeds(spin, flip);
            Handler->cSpinControl::IsLateSpin = 1;

            if (IsRidingFakie) {
                angle = arcTangent(-y, -x);
            } else {
                angle = arcTangent(y, x);
            }
            if (2.3561945f < angle || angle < -2.3561945f) {
                RiderAnim->play(kAID_A_INTOSPINFS, 0, kClipPoint_Start);
            } else if (1.57079637f < angle && angle < 3.1415927f) {
                RiderAnim->play(kAID_A_INTOMISTYFS, 0, kClipPoint_Start);
            } else if (0.785398185f < angle && angle < 2.3561945f) {
                RiderAnim->play(kAID_A_INTOFLIPFWD, 0, kClipPoint_Start);
            } else if (0.0f < angle && angle < 1.57079637f) {
                RiderAnim->play(kAID_A_INTOMISTYBS, 0, kClipPoint_Start);
            } else if (-0.785398185f < angle && angle < 0.785398185f) {
                RiderAnim->play(kAID_A_INTOSPINBS, 0, kClipPoint_Start);
            } else if (-1.57079637f < angle && angle < 0.0f) {
                RiderAnim->play(kAID_A_INTORODEOBS, 0, kClipPoint_Start);
            } else if (-2.3561945f < angle && angle < -0.785398185f) {
                RiderAnim->play(kAID_A_INTOFLIPBWD, 0, kClipPoint_Start);
            } else if (-3.1415927f < angle && angle < -1.57079637f) {
                RiderAnim->play(kAID_A_INTORODEOFS, 0, kClipPoint_Start);
            }
            flagEventBoostPowerUp(getScoring()->evLateSpin(IsRidingFakie));
            setControlState(CS_Spin);
            return;
        }
    still:;
    } else if (cAirControlState::LandTurnLeft != 0.0f) {
        float limit = 0.0261799414f;
        float left = cAirControlState::LandTurnLeft;
        float step = limit;
        if (left < -limit) {
            step = -limit;
        } else if (left < limit) {
            step = left;
        }
        float sine;
        float cosine;
        fSinCos(step * 0.5f, &sine, &cosine);
        tquat turn(cosine, sine * cAirControlState::LandTurnAxisX, sine * cAirControlState::LandTurnAxisY,
                   sine * cAirControlState::LandTurnAxisZ);
        Rotation *= turn;
        updateOrientationImplicit();
        cAirControlState::LandTurnLeft -= step;
        AirCycle.clear();
    }
    cAirControlState::IsAdjusting = free;
    if (!moving && AirPredictor.getAirTimeLeft() < 0.25f) {
        free = false;
    }
    turnBoardBySticks(this, cmd, free);
    if (cmd.AirCmd.Reset) {
        resetToPath(101.46069f);
    }
}

// Turns the board by the two sticks while they are held, and lets it swing back when they aren't.
void turnBoardBySticks(cAirControl* control, const tControlCmd& cmd, int active)
{
    float rate = (control->Entry->Stats[kAbility_AirAdjust] * 0.654503107f * (1.0f / 255.0f) + 0.54741764f) * 1.50271153f;
    float first = control->AirTurn.X;
    float second = control->AirTilt.X;
    control->AirTurn.update();
    control->AirTilt.update();
    if (active) {
        float b = cmd.AirCmd.getAirTilt();
        float a = cmd.AirCmd.getAirTurn();
        if (control->cAirControlState::IsTiltReversed) {
            b = -b;
        }
        control->updateAxisInput(b, rate, control->cAirControlState::TiltDirection, control->AirTilt);
        control->updateAxisInput(a, rate, control->cAirControlState::TurnDirection, control->AirTurn);
        if (second != control->AirTilt.X) {
            control->rotateOrientation(control->Side, (second - control->AirTilt.X) * 1.74532926f);
        }
        if (first != control->AirTurn.X) {
            control->rotateOrientation(control->Up, (first - control->AirTurn.X) * 1.74532926f);
            control->rotateOrientation(control->Forward, (first - control->AirTurn.X) * -0.34906584f);
        }
    } else {
        control->AirTurn.RateSlide(0.0f, rate);
        control->AirTilt.RateSlide(0.0f, rate);
    }
}

// Moves one axis with the stick: on in the direction it began, and back to the middle first for the other one.
void cAirControl::updateAxisInput(float input, float rate, float& direction, tBoarderValue& value)
{
    float current = direction;
    if (input * current > 0.0f) {
        value.Z = current;
        value.Y = rate;
    } else if (input * current < 0.0f) {
        value.Z = 0.0f;
        value.Y = rate;
        direction = value.X;
    } else if (input < 0.0f) {
        direction = -1.0f;
    } else if (0.0f < input) {
        direction = 1.0f;
    } else {
        value.Y = 0.0f;
        value.Z = value.X;
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// The quaternion product, out of line (a header inline's copy).
tquat spinControlMultiply(const tquat& a, const tquat& b)
{
    return multiply(a, b);
}
} // namespace ssx::online::ssx1::ride
