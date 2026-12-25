// Copied from SSX Tricky's decomp (ai/control/spincontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "math/eamath.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void cNaturalAirControl::gainFocus(int previous)
{
    cBoarder* rider = this;
    rider->Brake.RateSlide(0.0f, 4.0f);
    StartLean = rider->Lean.X;
}

void cNaturalAirControl::update(const tControlCmd& cmd)
{
    int id = RiderAnim.getCurrentAnimID(kSEQR_Body);
    if (id == kAID_A_FALLRECOVER) {
        cBoarder* rider = this;
        rider->Crouch.set(1.0f);
    } else {
        moveCrouch(cmd.NaturalAirCmd.getCruiseCrouch());
    }
    playPunchAnim(cmd.NaturalAirCmd.getShoveSide(), cmd.NaturalAirCmd.getShoveFwd());
    playLandBobble();
    int isPressed = cmd.NaturalAirCmd.GrabPressed;
    if (id == kAID_A_FALLRECOVER) {
        cBoarder* rider = this;
        rider->AirCycle.clear();
    } else if (Brake.X == 0.0f && Lean.X == 0.0f && AnimLean.X == 0.0f &&
               PrewindSpin.X == 0.0f && PrewindFlip.X == 0.0f) {
        if (cmd.NaturalAirCmd.getCruiseTurn() != 0.0f || Crouch.X < 0.5f || isPressed) {
            AirCycle.set(1.0f - Crouch.X);
            if (AirPredictor.getTotalAirTime() > 0.35f) {
                playJumpAnim();
            }
            cSpinControl& control = *Handler;
            control.SpinSpeed = 0.0f;
            control.FlipSpeed = 0.0f;
            control.IsLateSpin = false;
            setControlState(CS_Spin);
        }
    } else if (isPressed) {
        Lean.RateSlide(0.0f, 4.0f);
        AnimLean.RateSlide(0.0f, 4.0f);
        PrewindSpin.RateSlide(0.0f, 4.0f);
        PrewindFlip.RateSlide(0.0f, 4.0f);
    } else if (Lean.Z == 0.0f) {
        Lean.RateSlide(0.0f, 4.0f);
        AnimLean.RateSlide(0.0f, 4.0f);
        if (PrewindSpin.X != 0.0f && cmd.NaturalAirCmd.getPrewindSpin() == 0.0f) {
            PrewindSpin.RateSlide(0.0f, 4.0f);
        }
        if (PrewindFlip.X != 0.0f && cmd.NaturalAirCmd.getPrewindFlip() == 0.0f) {
            PrewindFlip.RateSlide(0.0f, 4.0f);
        }
    } else {
        setupLean(cmd.NaturalAirCmd.getCruiseTurn());
        if (EA::Math::fAbs(StartLean) <= EA::Math::fAbs(Lean.X)) {
            Lean.X = StartLean;
        } else {
            Lean.RateSlide(0.0f, 4.0f);
        }
        if (id == kAID_RL_BASECYCLEFAST) {
            AnimLean.RateSlide(Lean.X, 2.0f);
        } else {
            AnimLean.RateSlide(0.0f, 2.0f);
        }
    }
    if (cmd.NaturalAirCmd.Reset) {
        resetToPath(kResetHeight);
    }
}

void cSpinControl::gainFocus(int previous)
{
    if (TrickBoostSec > 0.0f) {
        SpinSpeed *= 1.6f;
        FlipSpeed *= 1.6f;
    }
    if (IsRidingFakie != Entry->IsGoofy) {
        SpinSpeed *= 0.8f;
        FlipSpeed *= 0.8f;
    }
    if (SpinSpeed > 0.0f) {
        MaxSpinSpeed = SpinSpeed;
        MinSpinSpeed = SpinSpeed * 0.3f;
        LeastSpinSpeed = SpinSpeed < deg2rad(80.0f) ? SpinSpeed : deg2rad(80.0f);
    } else if (SpinSpeed < 0.0f) {
        MinSpinSpeed = SpinSpeed;
        MaxSpinSpeed = SpinSpeed * 0.3f;
        LeastSpinSpeed = -SpinSpeed < deg2rad(80.0f) ? -SpinSpeed : deg2rad(80.0f);
    } else {
        MinSpinSpeed = MaxSpinSpeed = LeastSpinSpeed = 0.0f;
    }
    if (FlipSpeed > 0.0f) {
        MaxFlipSpeed = FlipSpeed;
        MinFlipSpeed = FlipSpeed * 0.3f;
        LeastFlipSpeed = FlipSpeed < deg2rad(80.0f) ? FlipSpeed : deg2rad(80.0f);
    } else if (FlipSpeed < 0.0f) {
        MinFlipSpeed = FlipSpeed;
        MaxFlipSpeed = FlipSpeed * 0.3f;
        LeastFlipSpeed = -FlipSpeed < deg2rad(80.0f) ? -FlipSpeed : deg2rad(80.0f);
    } else {
        MinFlipSpeed = MaxFlipSpeed = LeastFlipSpeed = 0.0f;
    }
    OutOfSpinPercent = 0.0f;
    OutOfSpinAngle = 0.0f;
    IsAirAdjusting = 0;
    HasChangedFakie = 0;
    IsAirAdjFlipped = 0;
    AirAdjTargetFB = 0.0f;
    AirAdjTargetLR = 0.0f;
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_SpinChange) {
        SpinState = kSS_Into;
    } else {
        SpinState = kSS_OutOf;
    }
    getAirTurn(LandTurnAxis, LandTurnAngle);
    if (!RailslideMode || Up.Vector.Z > 0.0f) {
        t4Vector up =
            !(AirPredictor.GuessLandNormal + t4Vector(0.0f, 0.0f, AirPredictor.GuessLandNormal.Vector.Z * 0.5f, 0.0f));
        float angle = EA::Math::fAbs(LandTurnAngle);
        float limit = up.Vector.Z * deg2rad(120.0f);
        if (angle > (limit < deg2rad(80.0f) ? deg2rad(80.0f) : limit)) {
            LandTurnAngle = 0.0f;
        }
    }
    cBoarder* rider = this;
    rider->Lean.RateSlide(0.0f, 4.0f);
    rider->AnimLean.clear();
    SpinStepLimit = 0.0f;
    FlipStepLimit = 0.0f;
}

// Descriptive name: keeps a speed range at least least wide on its larger side.
static inline void keepRange(float& low, float& high, float least)
{
    if (low < 0.0f) {
        if (-least < high) {
            high = -least;
            if (-least < low) {
                low = -least;
            }
        }
    } else if (low < least) {
        low = least;
        if (high < least) {
            high = least;
        }
    }
}

void cSpinControl::update(const tControlCmd& cmd)
{
    float time = TimeWarp * TICK_DT;
    float left = AirPredictor.AirTimeLeft;
    // Turns the rider towards the slope they will land on, over the time left in the air.
    if (left > 0.0f && LandTurnAngle != 0.0f) {
        float turn = bracket(left * deg2rad(-80.0f), LandTurnAngle, left * deg2rad(80.0f));
        float share = time / (left < time ? time : left);
        turn *= share;
        LandTurnAngle -= turn;
        float sine;
        float cosine;
        fSinCos(turn * 0.5f, &sine, &cosine);
        Rotation *= tquat(cosine, sine * LandTurnAxis.Vector.X, sine * LandTurnAxis.Vector.Y,
                          sine * LandTurnAxis.Vector.Z);
        updateOrientationImplicit();
    }
    SpinAngle += SpinSpeed * time;
    FlipAngle += FlipSpeed * time;
    RiderMetrix.evSpin(static_cast<int>(Entry->IsGoofy ? -SpinAngle * (180.0f / EA::Math::kPi)
                                                 : SpinAngle * (180.0f / EA::Math::kPi)));
    RiderMetrix.evFlip(static_cast<int>(FlipAngle * (180.0f / EA::Math::kPi)));

    // Goes on spinning while the stick asks for it. Without it the spin runs out to the nearest upright angle.
    float spin = cmd.SpinCmd.getSpin();
    float flip = cmd.SpinCmd.getFlip();
    if (IsLateSpin && !cmd.SpinCmd.LateSpinMode) {
        spin = cmd.SpinCmd.getLateSpin();
        flip = cmd.SpinCmd.getLateFlip();
    }
    if ((spin == 0.0f && flip == 0.0f) || SpinState == kSS_OutOf) {
        if (SpinState != kSS_OutOf) {
            playOutOfSpinAnim();
            SpinState = kSS_OutOf;
            IsAirAdjusting = 0;
            AirCycle.clear();
            if (MaxSpinSpeed < 0.0f) {
                MaxSpinSpeed = 0.0f;
            } else {
                MinSpinSpeed = 0.0f;
            }
            LeastSpinSpeed = 0.0f;
            if (MaxFlipSpeed < 0.0f) {
                MaxFlipSpeed = 0.0f;
            } else {
                MinFlipSpeed = 0.0f;
            }
            LeastFlipSpeed = 0.0f;
            int id = RiderAnim.getCurrentAnimID(kSEQR_Body);
            if (id == kAID_A_OUTOFSPINBS || id == kAID_A_OUTOFSPINFS) {
                OutOfSpinPercent = 0.0f;
                OutOfSpinAngle = EA::Math::kPi;
                if (IsRidingFakie) {
                    OutOfSpinAngle = -OutOfSpinAngle;
                }
                if (id == kAID_A_OUTOFSPINFS) {
                    OutOfSpinAngle = -OutOfSpinAngle;
                }
            } else {
                OutOfSpinAngle = 0.0f;
            }
            FlipStepLimit = SpinStepLimit = 2.0f * EA::Math::kPi;
        } else {
            int id = RiderAnim.getCurrentAnimID(kSEQR_Body);
            if (id == kAID_A_OUTOFSPINBS || id == kAID_A_OUTOFSPINFS) {
                float progress = RiderAnim.getCurrentAnimFramePercent(kSEQR_Body);
                float turn = (progress - OutOfSpinPercent) * EA::Math::kPi;
                OutOfSpinPercent = progress;
                if (IsRidingFakie) {
                    turn = -turn;
                }
                if (id == kAID_A_OUTOFSPINFS) {
                    turn = -turn;
                }
                SpinAngle += turn;
                OutOfSpinAngle -= turn;
            }
        }
        // What is left to turn until the rider points forwards or backwards, or where the air adjustment points them.
        float angle = SpinAngle + OutOfSpinAngle;
        float spinLeft = minradian(angle);
        float difference = EA::Math::fAbs(minradian(angle - AirAdjTargetLR * (120.0f * (EA::Math::kPi / 180.0f))));
        if (difference < deg2rad(40.0f)) {
            spinLeft = -spinLeft;
        } else if (difference > deg2rad(140.0f)) {
            spinLeft = -minradian(spinLeft - EA::Math::kPi);
        } else if (MaxSpinSpeed > 0.0f) {
            if (spinLeft < 0.0f) {
                spinLeft += EA::Math::kPi;
            }
        } else if (spinLeft > 0.0f) {
            spinLeft -= EA::Math::kPi;
        }
        // The same for the flip, but only the right way up will do.
        float flipLeft = minradian(FlipAngle);
        if (EA::Math::fAbs(minradian(FlipAngle - AirAdjTargetFB * (120.0f * (EA::Math::kPi / 180.0f)))) <
            deg2rad(40.0f)) {
            flipLeft = -flipLeft;
        } else if (MaxFlipSpeed > 0.0f) {
            if (flipLeft < 0.0f) {
                flipLeft += 2.0f * EA::Math::kPi;
            }
        } else if (flipLeft > 0.0f) {
            flipLeft -= 2.0f * EA::Math::kPi;
        }
        if (EA::Math::fAbs(spinLeft) < SpinStepLimit) {
            SpinStepLimit = EA::Math::fAbs(spinLeft);
        }
        float spinStep = bracket(-SpinStepLimit, spinLeft, SpinStepLimit);
        if (EA::Math::fAbs(flipLeft) < FlipStepLimit) {
            FlipStepLimit = EA::Math::fAbs(flipLeft);
        }
        float flipStep = bracket(-FlipStepLimit, flipLeft, FlipStepLimit);
        float rate = scaleAbility(Entry->Stats[kAbility_Spin], 0.6741781f, 0.5449139f) * 150.53665f;
        // PORT: speeds, so by the original's step whatever the update rate.
        SpinSpeed = rate * spinStep * (TimeWarp * (1.0f / 60.0f));
        FlipSpeed = rate * flipStep * (TimeWarp * (1.0f / 60.0f));
    } else {
        spin *= EA::Math::fAbs(MinSpinSpeed + MaxSpinSpeed);
        flip *= -EA::Math::fAbs(MinFlipSpeed + MaxFlipSpeed);
        SpinSpeed = rateslide(SpinSpeed, spin, time * 75.0f);
        FlipSpeed = rateslide(FlipSpeed, flip, time * 75.0f);
    }

    // The speeds that the spin can have shrink with time; the ability makes them shrink less.
    float damping = tickKeep(scaleAbility(Entry->Stats[kAbility_Spin], 0.002014339f, 0.9930117f));
    MinSpinSpeed *= damping;
    MaxSpinSpeed *= damping;
    MaxFlipSpeed *= damping;
    MinFlipSpeed *= damping;
    keepRange(MinSpinSpeed, MaxSpinSpeed, LeastSpinSpeed);
    keepRange(MinFlipSpeed, MaxFlipSpeed, LeastFlipSpeed);
    SpinSpeed = bracket(MinSpinSpeed, SpinSpeed, MaxSpinSpeed);
    FlipSpeed = bracket(MinFlipSpeed, FlipSpeed, MaxFlipSpeed);

    // The animation, and what else the rider can do in the air.
    switch (SpinState) {
    case kSS_Into:
        if (updateTweak(cmd.SpinCmd.Tweak, cmd.SpinCmd.GrabID) ||
            RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_SpinCycle) {
            SpinState = kSS_Cycle;
        } else {
            playPunchAnim(cmd.SpinCmd.getShoveSide(), cmd.SpinCmd.getShoveFwd());
        }
        break;
    case kSS_OutOf: {
        if (updateTweak(cmd.SpinCmd.Tweak, cmd.SpinCmd.GrabID)) {
            IsAirAdjusting = 0;
            AirCycle.RateSlide(0.0f, 3.3333333f);
            break;
        }
        playPunchAnim(cmd.SpinCmd.getShoveSide(), cmd.SpinCmd.getShoveFwd());
        int id = RiderAnim.getCurrentAnimID(kSEQR_Body);
        if (id == kAID_A_OUTOFSPINBS || id == kAID_A_OUTOFSPINFS || id == kAID_A_FAKIETOAIR) {
            break;
        }
        bool isStill = false;
        if (EA::Math::fAbs(SpinSpeed) < 0.7f && EA::Math::fAbs(FlipSpeed) < 0.7f) {
            isStill = true;
        }
        if (isStill) {
            if (startGrabSpin(cmd)) {
                return;
            }
            if (!IsAirAdjusting) {
                if (AirCycle.X == 0.0f && BoardKind != kBoard_Alpine) {
                    // Going backwards at the landing: turns the rider round, so that they land fakie or stop doing so.
                    t4Vector ahead = AirPredictor.GuessLandVelocity;
                    t4Vector up = AirPredictor.GuessLandNormal;
                    t4Vector forward = RiderMatrix.getYAxis();
                    t4Vector flatForward = !(forward - forward * up * up);
                    if (flatForward * ahead < 0.0f && forward * Velocity < kph2cps(10.0f)) {
                        float spinSine;
                        float spinCosine;
                        float flipSine;
                        float flipCosine;
                        fSinCos(SpinAngle * -0.5f, &spinSine, &spinCosine);
                        fSinCos(FlipAngle * -0.5f, &flipSine, &flipCosine);
                        tquat rotation(spinCosine, 0.0f, 0.0f, spinSine);
                        rotation *= tquat(flipCosine, flipSine, 0.0f, 0.0f);
                        rotation *= tquat(0.0f, 0.0f, 0.0f, 1.0f);
                        rotation *= tquat(flipCosine, -flipSine, 0.0f, 0.0f);
                        rotation *= tquat(spinCosine, 0.0f, 0.0f, -spinSine);
                        Rotation *= rotation;
                        updateOrientationImplicit();
                        t4Vector pivot(0.0f, 0.0f, Model.Skeletons[Model.PartSkeletons[0]].getMiddle().Vector.Z,
                            0.0f);
                        Position -= Rotation.xform(pivot - rotation.xform(pivot));
                        IsRidingFakie = !IsRidingFakie;
                        RiderAnim.changeHeadingOffset(EA::Math::kPi);
                        RiderAnim.setHeadingOffset(IsRidingFakie ? EA::Math::kPi : 0.0f);
                        RiderAnim.setIsFlipped(IsRidingFakie);
                        RiderAnim.play(kAID_A_FAKIETOAIR, 0, PLAY_FROM_START);
                        HasChangedFakie ^= 1;
                        if (LandTurnAngle != 0.0f) {
                            getAirTurn(LandTurnAxis, LandTurnAngle);
                        }
                        break;
                    }
                }
                playLandBobble();
                if (id == kAID_J_AIRT2S) {
                    if (Velocity.Vector.Z > 0.0f) {
                        AirCycle.RateSlide(0.0f, 2.1666667f);
                    } else {
                        const cAirPredictor& air = AirPredictor;
                        float rest = air.AirTimeLeft - 0.25f;
                        if (rest > 0.0f) {
                            AirCycle.RateSlide(1.0f - rest / (rest + EA::Math::fAbs(air.ApexTimeLeft)), 3.3333333f);
                        } else {
                            AirCycle.RateSlide(1.0f, 3.3333333f);
                        }
                    }
                }
            }
        }
        // The air adjustment: the stick leans the rider while they don't spin.
        float adjustSpin = cmd.SpinCmd.getAirTurn();
        float adjustFlip = cmd.SpinCmd.getAirTilt();
        if (IsAirAdjusting) {
            float step = scaleAbility(Entry->Stats[kAbility_AirAdjust], 0.6545031f, 0.54741764f) *
                         1.3750083f * time;
            if (adjustSpin != 0.0f) {
                float previous = AirAdjTargetLR;
                float adjusted = rateslide(previous, adjustSpin, step);
                AirAdjTargetLR = adjusted;
                SpinAngle += (adjusted - previous) * deg2rad(120.0f);
            }
            if (adjustFlip != 0.0f) {
                if (IsAirAdjFlipped) {
                    adjustFlip = -adjustFlip;
                }
                float previous = AirAdjTargetFB;
                float adjusted = rateslide(previous, -adjustFlip, step);
                AirAdjTargetFB = adjusted;
                FlipAngle += (adjusted - previous) * deg2rad(120.0f);
            }
            playLandBobble();
        } else if (adjustSpin != 0.0f || adjustFlip != 0.0f) {
            AirAdjTargetLR = 0.0f;
            AirAdjTargetFB = 0.0f;
            RiderAnim.play(kAID_AA_BWD, 0, PLAY_FROM_START);
            playLandBobble();
            IsAirAdjusting = 1;
            IsAirAdjFlipped = isStill && EA::Math::fAbs(minradian(SpinAngle)) > EA::Math::kPi / 2.0f;
            if (HasChangedFakie) {
                IsAirAdjFlipped ^= 1;
            }
        }
        break;
    }
    case kSS_Cycle:
        if (updateTweak(cmd.SpinCmd.Tweak, cmd.SpinCmd.GrabID)) {
            AirCycle.RateSlide(0.0f, 3.3333333f);
            AirAdjTargetLR = 0.0f;
            AirAdjTargetFB = 0.0f;
        } else {
            playPunchAnim(cmd.SpinCmd.getShoveSide(), cmd.SpinCmd.getShoveFwd());
        }
        break;
    }
    if (cmd.SpinCmd.Reset) {
        resetToPath(kResetHeight);
    }
}

// Starts a grab spin in the direction of the stick, if there is one. The animation goes by the eighth it points to.
int cSpinControl::startGrabSpin(const tControlCmd& cmd)
{
    float spin = 0.0f;
    float flip = 0.0f;
    if (cmd.SpinCmd.LateSpinMode) {
        spin = cmd.SpinCmd.getSpin();
        flip = -cmd.SpinCmd.getFlip();
    } else {
        spin = cmd.SpinCmd.getLateSpin();
        flip = -cmd.SpinCmd.getLateFlip();
    }
    if (spin != 0.0f || flip != 0.0f) {
        float axisAngle = EA::Math::fATan2(EA::Math::fAbs(flip), EA::Math::fAbs(spin));
        // Within about ten degrees of one of the axes only that one counts.
        if (axisAngle > 1.3962256f) {
            spin = 0.0f;
        } else if (axisAngle < 0.17457072f) {
            flip = 0.0f;
        }
        if (IsRidingFakie) {
            flip = -flip;
        }
        float rate = scaleAbility(Entry->Stats[kAbility_Spin], 0.6741781f, 0.5449139f);
        float spinRate = rate * spin * 5.2530804f;
        float flipRate = rate * flip * 5.2530804f;
        if (IsRidingFakie) {
            flipRate = -flipRate;
        }
        SpinSpeed = spinRate;
        FlipSpeed = flipRate;
        IsLateSpin = true;
        float angle;
        if (IsRidingFakie) {
            angle = EA::Math::fATan2(-flip, -spin);
        } else {
            angle = EA::Math::fATan2(flip, spin);
        }
        RiderAnim.blendOutAll();
        if (angle > deg2rad(135.0f) || angle < deg2rad(-135.0f)) {
            RiderAnim.play(kAID_A_INTOSPINFS, 0, PLAY_FROM_START);
        } else if (angle > deg2rad(90.0f) && angle < deg2rad(180.0f)) {
            RiderAnim.play(kAID_A_INTOMISTYFS, 0, PLAY_FROM_START);
        } else if (angle > deg2rad(45.0f) && angle < deg2rad(135.0f)) {
            RiderAnim.play(kAID_A_INTOFLIPFWD, 0, PLAY_FROM_START);
        } else if (angle > 0.0f && angle < deg2rad(90.0f)) {
            RiderAnim.play(kAID_A_INTOMISTYBS, 0, PLAY_FROM_START);
        } else if (angle > deg2rad(-45.0f) && angle < deg2rad(45.0f)) {
            RiderAnim.play(kAID_A_INTOSPINBS, 0, PLAY_FROM_START);
        } else if (angle > deg2rad(-90.0f) && angle < 0.0f) {
            RiderAnim.play(kAID_A_INTORODEOBS, 0, PLAY_FROM_START);
        } else if (angle > deg2rad(-135.0f) && angle < deg2rad(-45.0f)) {
            RiderAnim.play(kAID_A_INTOFLIPBWD, 0, PLAY_FROM_START);
        } else if (angle > deg2rad(-180.0f) && angle < deg2rad(-90.0f)) {
            RiderAnim.play(kAID_A_INTORODEOFS, 0, PLAY_FROM_START);
        }
        flagEventBoostPowerUp(RiderMetrix.evLateSpin(IsRidingFakie));
        setControlState(CS_Void);
        setControlState(CS_Spin);
        return 1;
    }
    return 0;
}

void cSpinControl::playOutOfSpinAnim()
{
    cBoarderAnim* animation = &RiderAnim;
    animation->FrameRateFactor = scaleAbility(Entry->Stats[kAbility_Spin], 0.6741781f, 0.5449139f);
    switch (animation->getCurrentAnimID(kSEQR_Body)) {
    case kAID_A_INTOFLIPFWD: RiderAnim.play(kAID_A_OUTOFFLIPFWD, 0, PLAY_FROM_START); break;
    case kAID_A_INTOFLIPBWD: RiderAnim.play(kAID_A_OUTOFFLIPBWD, 0, PLAY_FROM_START); break;
    case kAID_A_INTOMISTYBS: RiderAnim.play(kAID_A_OUTOFMISTYBS, 0, PLAY_FROM_START); break;
    case kAID_A_INTOMISTYFS: RiderAnim.play(kAID_A_OUTOFMISTYFS, 0, PLAY_FROM_START); break;
    case kAID_A_INTORODEOBS: RiderAnim.play(kAID_A_OUTOFRODEOBS, 0, PLAY_FROM_START); break;
    case kAID_A_INTORODEOFS: RiderAnim.play(kAID_A_OUTOFRODEOFS, 0, PLAY_FROM_START); break;
    case kAID_A_INTOSPINFS: RiderAnim.play(kAID_A_OUTOFSPINFS, 0, PLAY_FROM_START); break;
    case kAID_RSA_FS_INTOFSROT: RiderAnim.play(kAID_A_OUTOFSPINFS, 0, PLAY_FROM_START); break;
    case kAID_RSA_FS_INTOFLIPFWD: RiderAnim.play(kAID_A_OUTOFFLIPFWD, 0, PLAY_FROM_START); break;
    case kAID_RSA_FS_INTOFLIPBWD: RiderAnim.play(kAID_A_OUTOFFLIPBWD, 0, PLAY_FROM_START); break;
    case kAID_RSA_BS_INTOFSROT: RiderAnim.play(kAID_A_OUTOFSPINFS, 0, PLAY_FROM_START); break;
    case kAID_RSA_BS_INTOFLIPFWD: RiderAnim.play(kAID_A_OUTOFFLIPFWD, 0, PLAY_FROM_START); break;
    case kAID_RSA_BS_INTOFLIPBWD: RiderAnim.play(kAID_A_OUTOFFLIPBWD, 0, PLAY_FROM_START); break;
    case kAID_A_FLIPCYCLEFWD: RiderAnim.play(kAID_A_OUTOFFLIPFWD, 0, PLAY_FROM_START); break;
    case kAID_A_FLIPCYCLEBWD: RiderAnim.play(kAID_A_OUTOFFLIPBWD, 0, PLAY_FROM_START); break;
    case kAID_A_MISTYCYCLEBS: RiderAnim.play(kAID_A_OUTOFMISTYBS, 0, PLAY_FROM_START); break;
    case kAID_A_MISTYCYCLEFS: RiderAnim.play(kAID_A_OUTOFMISTYFS, 0, PLAY_FROM_START); break;
    case kAID_A_RODEOCYCLEBS: RiderAnim.play(kAID_A_OUTOFRODEOBS, 0, PLAY_FROM_START); break;
    case kAID_A_RODEOCYCLEFS: RiderAnim.play(kAID_A_OUTOFRODEOFS, 0, PLAY_FROM_START); break;
    case kAID_A_INTOSPINBS:
    case kAID_A_SPINCYCLEBS:
    case kAID_RSA_FS_INTOBSROT:
    case kAID_RSA_BS_INTOBSROT: RiderAnim.play(kAID_A_OUTOFSPINBS, 0, PLAY_FROM_START); break;
    case kAID_A_SPINCYCLEFS: RiderAnim.play(kAID_A_OUTOFSPINFS, 0, PLAY_FROM_START); break;
    }
    RiderAnim.FrameRateFactor = 1.0f;
}

// Takes the spin and the flip into the rider's own rotation, about the bone's height.
void cSpinControl::loseFocus(int next)
{
    if (SpinAngle != 0.0f || FlipAngle != 0.0f) {
        float sine;
        float cosine;
        fSinCos(SpinAngle * -0.5f, &sine, &cosine);
        tquat rotation(cosine, 0.0f, 0.0f, sine);
        fSinCos(FlipAngle * -0.5f, &sine, &cosine);
        rotation *= tquat(cosine, sine, 0.0f, 0.0f);
        Rotation *= rotation;
        updateOrientationImplicit();
        t4Vector pivot(0.0f, 0.0f, Model.Skeletons[Model.PartSkeletons[0]].getMiddle().Vector.Z, 0.0f);
        Position += Rotation.xform(rotation.invxform(pivot) - pivot);
        SpinAngle = 0.0f;
        FlipAngle = 0.0f;
    }
}

// Retail's copy of multiplyQuats (math/quat.h).

// A copy of the inline operator (math/vector.h).

} // namespace ssx::online::tricky::ride
