// Copied from SSX 3 (the decomp's src/ai/control/spincontrol.cpp).
#include "common.h"
#include "outside.h"
#include "eamath.h"
#include "ai/control/spincontrol.h"
#include "ai/rideranim.h"
#include "animation/animmodel.h"
#include "animation/animsequencer.h"
#include "be/beintbagt.h"
#include "ai/ridermetrix.h"
#include "ai/airpredictor.h"
#include "confman/cmphysics.h"

namespace ssx::online::ssx3::game {

// Takes over from the prewind: without prewind there is no spin; otherwise the wound-up inputs set the top
// speeds, the desired spin and how fast the current animation plays.
void cSpinControl::gainFocus(eControlState prev)
{
    CurrentGrab = -1;
    GrabState = kGS_Start;
    CurFlip = 0.0f;
    CurSpin = 0.0f;
    DesFlip = 0.0f;
    DesSpin = 0.0f;
    TrickSpin = 0.0f;
    TrickFlip = 0.0f;
    AirAdjSpin = 0.0f;
    AirAdjFlip = 0.0f;
    TotalSpinAng = 0.0f;
    TotalFlipAng = 0.0f;
    MaxSpinAngVel = cfm_sav::Physics_Air_kMaxLateSpinAngVel;
    MaxFlipAngVel = cfm_sav::Physics_Air_kMaxLateSpinAngVel;
    FlipAxisWeight = 0.0f;
    IsPartialLateSpin = false;
    SpinAngVel = 0.0f;
    FlipAngVel = 0.0f;
    DesSpinInputSec = 0.0f;
    FlipSpinInputAng = 1e30f; // no input
    DesFlipInputSec = 0.0f;
    NullFlipSpinInputSec = 0.0f;

    if (PrewindSpin.Value != 0.0f || PrewindFlip.Value != 0.0f) {
        SpinState = kSS_Into;
        float absSpin = EA::Math::fAbs(PrewindSpin.Value);
        float absFlip = EA::Math::fAbs(PrewindFlip.Value);
        float prewind = absFlip < absSpin ? absSpin : absFlip;
        if (PrewindSpin.Value != 0.0f) {
            SpinAngVel = MaxSpinAngVel = EA::Math::fMax(prewind * cfm_sav::Physics_Air_kMaxSpinAngVel, cfm_sav::Physics_Air_kMaxLateSpinAngVel);
        }
        if (PrewindFlip.Value != 0.0f) {
            FlipAngVel = MaxFlipAngVel = EA::Math::fMax(prewind * cfm_sav::Physics_Air_kMaxSpinAngVel, cfm_sav::Physics_Air_kMaxLateSpinAngVel) * (2.0f / 3.0f);
        }
        FlipAxisWeight = calcFlipAxisWeight();
        initDesSpin(PrewindFlip.Value, PrewindSpin.Value);
        float attrib = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                           ->getSpinAttrib(AIIndex, mForcedAttribLevel);
        float speed = (attrib * 0.50025916f + 1.0f) * (ps2_max(FlipAngVel, SpinAngVel)) * 0.1428493f;
        RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(speed);
        AirAdjState = kAS_Spin;
    } else {
        AirAdjState = kAS_AirAdj;
        SpinState = kSS_None;
    }
}

// The rate a spin or flip slows to over its last stretch: from 7.5 at a standstill to 5 a full turn out, but
// never below base (no PSP counterpart; cSpinControl::update uses it four times).
static inline float spinSettleRate(float dist, float base)
{
    float t = dist * 0.15915492177009583f;
    float rate = t * cfm_sav::Physics_Air_kMinOutOf360SpinAngVel + (1.0f - t) * cfm_sav::Physics_Air_kMinOutOf0SpinAngVel;
    return ps2_max(rate, base);
}

// How close to the target turn the into state counts as reached (no PSP counterpart).
static inline float spinIntoLimit(float turn)
{
    return turn - kIntoSpinAbortAng;
}

// Sets a spin or flip speed that eases off over the last kSpinOutOfAng of the turn (no PSP counterpart).
static inline void setSettleAngVel(float& angVel, float left, float rate)
{
    float vel;
    if (left <= 1.0f) {
        vel = rate * (left * 0.8f + (1.0f - 0.8f));
    } else {
        vel = rate;
    }
    angVel = vel;
}

// Points a slider at target at rate, rate first (no PSP counterpart; cSlider::RateSlide sets the target first).
static inline void slideSlider(cSlider& slider, float rate, float target)
{
    slider.Rate = rate;
    slider.Terminus = target;
}

// One of eight animations by the direction of angle: behind, then right from behind round to the front, then
// left (no PSP counterpart; cSpinControl::update uses it three times).
static inline int spinAnimForAngle(float angle, int back, int backRight, int right, int frontRight, int backLeft,
                                   int left, int frontLeft, int front)
{
    if (EA::Math::fAbs(angle) > 2.7488937377929688f) {
        return back;
    }
    if (angle > 1.9634956121444702f) {
        return backRight;
    }
    if (angle > 1.1780973672866821f) {
        return right;
    }
    if (angle > 0.39269912242889404f) {
        return frontRight;
    }
    if (angle < -1.9634956121444702f) {
        return backLeft;
    }
    if (angle < -1.1780973672866821f) {
        return left;
    }
    if (angle < -0.39269912242889404f) {
        return frontLeft;
    }
    return front;
}

// Runs one frame of spin and grab control in the air: turns the sticks into target spins and flips, moves the
// rotation toward them, scores it and picks the air animation. Leaves early on a reset, a handplant (while not
// spinning) or a rail collision. SpinState goes none, into (new input, snapped to 45 degrees), cycle (holding
// adds half spins and full flips), out of; AirAdjState covers air adjust and late spin, isGrabPlaying the grab,
// and BoardPress the nose or tail press.
void cSpinControl::update(const tSpinCmd& cmd)
{
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (cmd.Handplant && SpinState == kSS_None
        && checkHandplantCollisions(cmd.AirAdjRotFB * 0.032258063554763794f > 0.5f)) {
        return;
    }
    if (checkRailBoardCollisions()) {
        return;
    }

    float flip = cmd.FlipAdjust * 0.032258063554763794f;
    float spin = cmd.SpinAdjust * 0.032258063554763794f;
    int grab = cmd.GrabID;
    float flipAdj = cmd.AirAdjRotFB * 0.032258063554763794f;
    float spinAdj = cmd.AirAdjRotLR * 0.032258063554763794f;

    if (AirAdjState == kAS_AirAdj) {
        if (cmd.LateSpin) {
            if (spinAdj != 0.0f || flipAdj != 0.0f) {
                AirAdjState = kAS_LateSpin;
            }
        }
    } else if (spin != 0.0f || flip != 0.0f) {
        AirAdjState = kAS_AirAdj;
    }
    if (AirAdjState == kAS_LateSpin) {
        if (cmd.LateSpin) {
            grab = -1; // no grab
        } else {
            AirAdjState = kAS_Spin;
        }
    }
    if (AirAdjState == kAS_Spin || AirAdjState == kAS_LateSpin) {
        if (spinAdj == 0.0f && flipAdj == 0.0f && NullFlipSpinInputSec > 0.3f) {
            AirAdjState = kAS_AirAdj;
        }
        if (spin == 0.0f) {
            spin = spinAdj;
        }
        if (flip == 0.0f) {
            flip = flipAdj;
        }
        spinAdj = flipAdj = 0.0f;
    }

    bool grabbing = isGrabPlaying(grab, cmd.Tweak);
    if (!grabbing && AirAdjState == kAS_None) {
        AirAdjState = kAS_AirAdj;
    }

    PressMode = kPM_None;
    float maxFlip = kMaxAdjFlipAng;
    float press;
    switch (cmd.BoardPress) {
    case 1:
        press = 1.0f;
        break;
    default:
        press = 0.0f;
        break;
    case -1:
        press = -1.0f;
        break;
    }
    if (press != 0.0f) {
        flipAdj = press;
        maxFlip = kMaxPressFlipAng;
        if (AirAdjFlip < 0.0f || (AirAdjFlip == 0.0f && flipAdj < 0.0f)) {
            PressMode = kPM_Tail;
        } else {
            PressMode = kPM_Nose;
        }
    }
    setupBoostWarp(false, false);

    int prevSpinState = SpinState;
    if (grabbing) {
        spinAdj = flipAdj = 0.0f;
        if (AirAdjState == kAS_AirAdj) {
            AirAdjState = kAS_None;
        }
    } else if (prevSpinState == kSS_None) {
        if (RiderAnim->getCurrentAnimID(kSEQR_Body) != kAID_ChangeFakieAir && !checkChangeFakieAir()
            && (spin != 0.0f || flip != 0.0f)) {
            snapAxisIncrement(flip, spin, 0.7853982448577881f, 0.0f);
            initDesSpin(flip, spin);
            TotalSpinAng = 0.0f;
            TotalFlipAng = 0.0f;
            MaxSpinAngVel = cfm_sav::Physics_Air_kMaxLateSpinAngVel;
            SpinAngVel = cfm_sav::Physics_Air_kMaxLateSpinAngVel;
            MaxFlipAngVel = 2.99977445602417f;
            FlipAngVel = 2.99977445602417f;
            SpinState = kSS_Into;
            flagEventBoostPowerUp(RiderMetrix->evLateSpin(IsRidingFakie != IsGoofyStance), 1);
        }
    }

    if (SpinState == kSS_Into) {
        if (DesSpin == 0.0f && DesFlip == 0.0f) {
            spin = 0.0f;
            flip = 0.0f;
            if (CurSpin == 0.0f && CurFlip == 0.0f) {
                SpinState = kSS_None;
            }
        } else if (EA::Math::fAbs(CurSpin - DesSpin) < spinIntoLimit(3.1415929794311523f)
                   && EA::Math::fAbs(CurFlip - DesFlip) < spinIntoLimit(6.283185958862305f)) {
            SpinState = kSS_Cycle;
        } else if (spin == 0.0f && flip == 0.0f) {
            DesSpin = 0.0f;
            DesFlip = 0.0f;
        }
    } else if (SpinState == kSS_Cycle) {
        if (spin == 0.0f && flip == 0.0f) {
            NullFlipSpinInputSec += TICK_DT;
            float desSpin = DesSpin;
            if (EA::Math::fAbs(desSpin - CurSpin) > 3.1415929794311523f) {
                if (desSpin < 0.0f) {
                    desSpin += 3.1415929794311523f;
                } else {
                    desSpin -= 3.1415929794311523f;
                }
            }
            float desFlip = DesFlip;
            if (EA::Math::fAbs(desFlip - CurFlip) > 6.283185958862305f) {
                if (desFlip < 0.0f) {
                    desFlip += 6.283185958862305f;
                } else {
                    desFlip -= 6.283185958862305f;
                }
            }
            float tolerance = 0.0f;
            if (NullFlipSpinInputSec > 0.3f) {
                DesSpin = desSpin;
                DesFlip = desFlip;
                tolerance = kSpinOutOfAng;
            }
            if (EA::Math::fAbs(desSpin - CurSpin) <= tolerance && EA::Math::fAbs(desFlip - CurFlip) <= tolerance) {
                SpinState = kSS_OutOf;
            }
        } else {
            NullFlipSpinInputSec = 0.0f;
            if (spin == 0.0f) {
                DesSpinInputSec = 0.0f;
            } else {
                DesSpinInputSec += TICK_DT;
            }
            if (flip == 0.0f) {
                DesFlipInputSec = 0.0f;
            } else {
                DesFlipInputSec += TICK_DT;
            }
            {
                float& des = DesSpin;
                if (EA::Math::fAbs(CurSpin - des) <= kSpinOutOfAng) {
                    float hold = des == 0.0f ? 0.2f : 0.0f;
                    if (DesSpinInputSec > hold) {
                        float next;
                        if (des == 0.0f) {
                            IsPartialLateSpin = true;
                            next = spin < 0.0f ? -3.1415929794311523f : 3.1415929794311523f;
                        } else {
                            next = des < 0.0f ? des - 3.1415929794311523f : des + 3.1415929794311523f;
                        }
                        des = next;
                        if (EA::Math::fAbs(DesSpin) > kSpinNoDecayThresh) {
                            MaxSpinAngVel = ps2_max(MaxSpinAngVel * cfm_sav::Physics_Air_kSpinAngVelDecay, cfm_sav::Physics_Air_kMinSpinAngVel);
                        }
                    }
                }
            }
            {
                float& des = DesFlip;
                if (EA::Math::fAbs(CurFlip - des) <= kSpinOutOfAng) {
                    float hold = des == 0.0f ? 0.2f : 0.0f;
                    if (DesFlipInputSec > hold) {
                        float next;
                        if (des == 0.0f) {
                            IsPartialLateSpin = true;
                            next = flip < 0.0f ? -6.283185958862305f : 6.283185958862305f;
                        } else {
                            next = des < 0.0f ? des - 6.283185958862305f : des + 6.283185958862305f;
                        }
                        des = next;
                        if (EA::Math::fAbs(DesFlip) > kFlipNoDecayThresh) {
                            MaxFlipAngVel = ps2_max(MaxFlipAngVel * 0.6399227976799011f, cfm_sav::Physics_Air_kMinSpinAngVel);
                        }
                    }
                }
            }
            if (grabbing) {
                IsPartialLateSpin = true;
            }
        }
    } else if (SpinState == kSS_OutOf) {
        AirAdjState = kAS_AirAdj;
        spin = 0.0f;
        flip = 0.0f;
        if (CurSpin == DesSpin && CurFlip == DesFlip) {
            CurSpin = 0.0f;
            SpinState = kSS_None;
            DesSpin = 0.0f;
            CurFlip = 0.0f;
            DesFlip = 0.0f;
            IsPartialLateSpin = false;
        } else if (!grabbing && RiderAnim->getCurrentAnimID(kSEQR_Body) != kAID_ChangeFakieAir) {
            checkChangeFakieAir();
        } else if (DesFlip != CurFlip) {
            if ((CurFlip < 0.0f && flipAdj > 0.0f) || (CurFlip > 0.0f && flipAdj < 0.0f)) {
                flipAdj = -flipAdj;
            }
        }
    }

    float invSpinAttrib = 1.0f
        / (static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                   ->getSpinAttrib(AIIndex, mForcedAttribLevel)
               * 0.349495530128479f
           + 1.0f);
    float spinAttrib = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                           ->getSpinAttrib(AIIndex, mForcedAttribLevel)
            * 0.5002591609954834f
        + 1.0f;
    if (flip == 0.0f && spin == 0.0f) {
        FlipSpinInputAng = 1e30f;
    } else {
        FlipSpinInputAng = EA::Math::fATan2(flip, spin);
    }

    if (DesSpin == CurSpin) {
        SpinAngVel = 0.0f;
    } else if (spin * DesSpin < 0.0f) {
        SpinAngVel = ps2_min(MaxSpinAngVel, invSpinAttrib * cfm_sav::Physics_Air_kStallSpinAngVel);
    } else {
        if (spin != 0.0f) {
            SpinAngVel = MaxSpinAngVel;
        } else {
            float diff = CurSpin - DesSpin;
            float rate = MaxSpinAngVel;
            if (flip == 0.0f) {
                rate = spinSettleRate(EA::Math::fAbs(diff), rate);
            }
            float left = EA::Math::fAbs(diff) / kSpinOutOfAng;
            setSettleAngVel(SpinAngVel, left, rate);
        }
        SpinAngVel *= spinAttrib;
        if (TrickBoostSec > 0.0f) {
            SpinAngVel *= cfm_sav::Physics_Air_kTrickBoostFactor;
        }
    }

    if (DesFlip == CurFlip) {
        FlipAngVel = 0.0f;
    } else if (flip * DesFlip < 0.0f) {
        FlipAngVel = ps2_min(MaxFlipAngVel, invSpinAttrib * cfm_sav::Physics_Air_kStallSpinAngVel);
    } else {
        if (flip != 0.0f) {
            FlipAngVel = MaxFlipAngVel;
        } else {
            float diff = CurFlip - DesFlip;
            float rate = MaxFlipAngVel;
            if (spin == 0.0f) {
                rate = spinSettleRate(EA::Math::fAbs(diff), rate);
            }
            float left = EA::Math::fAbs(diff) / kSpinOutOfAng;
            setSettleAngVel(FlipAngVel, left, rate);
        }
        FlipAngVel *= spinAttrib;
        if (TrickBoostSec > 0.0f) {
            FlipAngVel *= cfm_sav::Physics_Air_kTrickBoostFactor;
        }
    }

    if (EA::Math::fAbs(spinAdj) < 0.2f) {
        spinAdj = 0.0f;
    }
    if (EA::Math::fAbs(flipAdj) < 0.2f) {
        flipAdj = 0.0f;
    }

    float startSpin = CurSpin;
    float startFlip = CurFlip;
    {
        float target;
        if (spinAdj < 0.0f) {
            target = -kMaxAdjSpinAng;
        } else if (spinAdj <= 0.0f) {
            target = AirAdjSpin;
        } else {
            target = kMaxAdjSpinAng;
        }
        float was = AirAdjSpin;
        AirAdjSpin = rateslide(was, target,
                               (EA::Math::fAbs(spinAdj) * 0.5f + 0.5f)
                                   * (bracket(0.1f, EA::Math::fAbs(target - was) * 10.0f / kMaxAdjSpinAng, 1.0f)
                                      * tickStep(0.04999711737036705f)));
        float cur = CurSpin;
        float des = DesSpin;
        if (cur < des) {
            CurSpin = ps2_min(des, cur + AirAdjSpin - was);
        } else if (des < cur) {
            CurSpin = ps2_max(des, cur + AirAdjSpin - was);
        }
        float old = CurSpin;
        float now = rateslide(old, DesSpin, SpinAngVel * TICK_DT);
        CurSpin = now;
        TrickSpin += now - old;
    }
    {
        float target;
        if (flipAdj < 0.0f) {
            target = -maxFlip;
        } else if (flipAdj <= 0.0f) {
            target = AirAdjFlip;
        } else {
            target = maxFlip;
        }
        if (target > 0.0f) {
            target = ps2_min(kAirAdjFwdMaxAng, target);
        }
        float was = AirAdjFlip;
        AirAdjFlip = rateslide(was, target,
                               (EA::Math::fAbs(flipAdj) * 0.5f + 0.5f)
                                   * (bracket(0.1f, EA::Math::fAbs(target - was) * 10.0f / kMaxAdjFlipAng, 1.0f)
                                      * tickStep(0.05000609531998634f)));
        float cur = CurFlip;
        float des = DesFlip;
        if (cur < des) {
            CurFlip = ps2_min(des, cur + AirAdjFlip - was);
        } else if (des < cur) {
            CurFlip = ps2_max(des, cur + AirAdjFlip - was);
        }
        float old = CurFlip;
        float now = rateslide(old, DesFlip, FlipAngVel * TICK_DT);
        CurFlip = now;
        TrickFlip += now - old;
    }
    TotalSpinAng += CurSpin - startSpin;
    TotalFlipAng += CurFlip - startFlip;

    float stanceSpin = TotalSpinAng;
    if (IsGoofyStance) {
        stanceSpin = -stanceSpin;
    }
    flagEventBoostPowerUp(RiderMetrix->evSpin(stanceSpin), 1);
    flagEventBoostPowerUp(RiderMetrix->evFlip(TotalFlipAng), 1);

    int current = RiderAnim->getCurrentAnimID(kSEQR_Body);
    int anim = current;
    slideSlider(AirAdjRotLR, 1.0f / 6.0f, AirAdjSpin * (1.0f / kMaxAdjSpinAng));
    slideSlider(AirAdjRotFB, 1.0f / 6.0f, AirAdjFlip * (1.0f / kMaxAdjFlipAng));

    if (!grabbing && current != kAID_ChangeFakieAir) {
        if (AirAdjSpin != 0.0f || AirAdjFlip != 0.0f) {
            if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) != kANCAT_IntoAir) {
                float side = AirAdjRotLR.Value;
                if (IsRidingFakie) {
                    side = -side;
                }
                float angle = EA::Math::fATan2(AirAdjRotFB.Value, side);
                anim = spinAnimForAngle(angle, kAID_IntoAirAdjL, kAID_IntoAirAdjFwdL, kAID_IntoAirAdjFwd,
                                        kAID_IntoAirAdjFwdR, kAID_IntoAirAdjBwdL, kAID_IntoAirAdjBwd,
                                        kAID_IntoAirAdjBwdR, kAID_IntoAirAdjR);
            }
        } else if (prevSpinState == kSS_None && (SpinState == kSS_Into || SpinState == kSS_Cycle)) {
            float angle;
            if (IsRidingFakie) {
                angle = EA::Math::fATan2(flip, -spin);
            } else {
                angle = EA::Math::fATan2(flip, spin);
            }
            anim = spinAnimForAngle(angle, kAID_IntoSpinFS, kAID_IntoMistyFS, kAID_IntoFlipFwd, kAID_IntoMistyBS,
                                    kAID_IntoRodeoFS, kAID_IntoFlipBwd, kAID_IntoRodeoBS, kAID_IntoSpinBS);
            float attrib = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                               ->getSpinAttrib(AIIndex, mForcedAttribLevel);
            float speed = (attrib * 0.5002591609954834f + 1.0f) * (ps2_max(FlipAngVel, SpinAngVel)) * 0.14284929633140564f;
            RiderAnim->FrameRateFactor = speed;
        } else if (SpinState == kSS_Into && DesSpin == 0.0f && DesFlip == 0.0f) {
            anim = kAID_AirCycle;
        } else if (SpinState == kSS_Cycle) {
            if (IsPartialLateSpin && RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_AirCycle
                && !(CurSpin == DesSpin && CurFlip == DesFlip)
                && (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body) || anim == kAID_AirCycle)) {
                float up;
                if (DesFlip >= CurFlip) {
                    up = DesFlip > CurFlip ? 1.0f : 0.0f;
                } else {
                    up = -1.0f;
                }
                float right;
                if (DesSpin >= CurSpin) {
                    right = DesSpin > CurSpin ? 1.0f : 0.0f;
                } else {
                    right = -1.0f;
                }
                float angle;
                if (IsRidingFakie) {
                    angle = EA::Math::fATan2(up, -right);
                } else {
                    angle = EA::Math::fATan2(up, right);
                }
                anim = spinAnimForAngle(angle, kAID_MistyFSCycle, kAID_MistyFSCycle, kAID_MistyBSCycle,
                                        kAID_MistyBSCycle, kAID_RodeoFSCycle, kAID_RodeoFSCycle,
                                        kAID_RodeoBSCycle, kAID_RodeoBSCycle);
            }
        } else if (prevSpinState != kSS_OutOf && SpinState == kSS_OutOf) {
            switch (anim) {
            case kAID_IntoSpinBS:
            case kAID_RSBSIntoSpinBS:
            case kAID_RSFSIntoSpinBS:
            case kAID_SpinBSCycle:
                anim = kAID_OutOfSpinBS;
                break;
            case kAID_IntoSpinFS:
            case kAID_RSBSIntoSpinFS:
            case kAID_RSFSIntoSpinFS:
            case kAID_SpinFSCycle:
                anim = kAID_OutOfSpinFS;
                break;
            case kAID_IntoFlipBwd:
            case kAID_RSFSIntoFlipBwd:
            case kAID_FlipBwdCycle:
                anim = kAID_OutOfFlipBwd;
                break;
            case kAID_IntoFlipFwd:
            case kAID_RSBSIntoFlipBwd:
            case kAID_RSBSIntoFlipFwd:
            case kAID_RSFSIntoFlipFwd:
            case kAID_FlipFwdCycle:
                anim = kAID_OutOfFlipFwd;
                break;
            case kAID_IntoMistyBS:
            case kAID_MistyBSCycle:
                anim = kAID_OutOfMistyBS;
                break;
            case kAID_IntoMistyFS:
            case kAID_MistyFSCycle:
                anim = kAID_OutOfMistyFS;
                break;
            case kAID_IntoRodeoBS:
            case kAID_RodeoBSCycle:
                anim = kAID_OutOfRodeoBS;
                break;
            case kAID_IntoRodeoFS:
            case kAID_RodeoFSCycle:
                anim = kAID_OutOfRodeoFS;
                break;
            default:
                anim = kAID_AirCycle;
                break;
            }
            if (anim == current) {
                return;
            }
            float length = RiderAnim->getAIAnimDuration(static_cast<tAIAnimID>(anim));
            float spinLeft = EA::Math::fAbs(CurSpin - DesSpin);
            float flipLeft = EA::Math::fAbs(CurFlip - DesFlip);
            float time = spinLeft / spinSettleRate(spinLeft, MaxSpinAngVel);
            float flipTime = flipLeft / spinSettleRate(flipLeft, MaxFlipAngVel);
            if (time < flipTime) {
                time = flipTime;
            }
            if (TrickBoostSec > 0.0f) {
                time *= 0.5000624656677246f;
            }
            time *= 1.0f
                / (static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                           ->getSpinAttrib(AIIndex, mForcedAttribLevel)
                       * 0.5002591609954834f
                   + 1.0f);
            float rate = 2.0f;
            if (time > 0.001f) {
                rate = length / time;
            }
            RiderAnim->FrameRateFactor = ps2_min(rate, 2.0f);
        } else if (AirPredictor->isSimDone()) {
            float airLeft = AirPredictor->getAirTimeLeft();
            float length = RiderAnim->getAIAnimDuration(kAID_OutOfAir);
            if (anim == kAID_AirCycle && length >= airLeft) {
                float rate = 1.0f;
                if (airLeft > 0.001f) {
                    rate = length / airLeft;
                }
                anim = kAID_OutOfAir;
                RiderAnim->FrameRateFactor = ps2_min(rate, 2.0f);
            } else if (anim == kAID_OutOfAir && length < airLeft) {
                anim = kAID_AirCycle;
            }
        }
    }
    if (anim != current) {
        RiderAnim->play(static_cast<tAIAnimID>(anim), false, -1.0f);
        RiderAnim->FrameRateFactor = 1.0f;
    }
}

void cSpinControl::loseFocus(eControlState next)
{
    RiderAnim->blendOutAll(kSEQR_Graft, 0.33f);
    {
        cRider* rider = this;
        rider->PrewindSpin.Terminus = 0.0f;
        rider->PrewindSpin.Value = 0.0f;
        rider->PrewindSpin.Rate = 0.0f;
    }
    {
        cRider* rider = this;
        rider->PrewindFlip.Terminus = 0.0f;
        rider->PrewindFlip.Value = 0.0f;
        rider->PrewindFlip.Rate = 0.0f;
    }
    {
        cRider* rider = this;
        rider->AirAdjRotFB.Terminus = 0.0f;
        rider->AirAdjRotFB.Rate = TICK_DT;
    }
    {
        cRider* rider = this;
        rider->AirAdjRotLR.Terminus = 0.0f;
        rider->AirAdjRotLR.Rate = TICK_DT;
    }
    cRider* rider = this;
    applyFlipSpinAngle(rider->Orientation);
    updateOrientationImplicit();
    SpinAngVel *= cfm_sav::Physics_Air_kLandSpinoutScale;
    if (SpinAngVel > deg2rad(270.0f)) {
        SpinAngVel = deg2rad(450.0f);
    } else if (SpinAngVel > deg2rad(180.0f)) {
        SpinAngVel = deg2rad(270.0f);
    } else if (SpinAngVel > 0.0f) {
        SpinAngVel = deg2rad(90.0f);
    } else {
        SpinAngVel = 0.0f;
    }
    FlipAngVel = 0.0f;
    if (CurSpin > DesSpin) {
        SpinAngVel = -SpinAngVel;
    }
}

// Turns the pose about the hip bone: the spin about the z axis, then the flip about an axis blended from x and
// y, which slides towards calcFlipAxisWeight.
void cSpinControl::applyFlipSpinAngle(tPose& pose)
{
    float spin = TrickSpin + AirAdjSpin;
    float flip = TrickFlip + AirAdjFlip;
    t4Vector offset = AnimModel->getBoneOffset(HipSkelIndex) - t4Vector::Origin;
    pose.translate(offset);
    pose.rotate(t4Vector::ZAxis, -spin);
    float weight = calcFlipAxisWeight();
    FlipAxisWeight = rateslide(FlipAxisWeight, weight, EA::Math::fAbs(FlipAxisWeight - weight) * (2.0f * TICK_DT));
    t4Vector axis = !(FlipAxisWeight * t4Vector::YAxis - (1.0f - FlipAxisWeight) * t4Vector::XAxis);
    pose.rotate(axis, flip);
    t4Vector back = -offset;
    pose.translate(back);
}

// How much the spin and flip axes are blended: none below a combined speed of 0.3, and most when the two
// speeds are equal.
float cSpinControl::calcFlipAxisWeight() const
{
    const float kStartSpeed = 0.3f;
    float speed = EA::Math::fSqrt(SpinAngVel * SpinAngVel + FlipAngVel * FlipAngVel) * 0.1428493f;
    float angle = EA::Math::fATan2(EA::Math::fAbs(FlipAngVel), EA::Math::fAbs(SpinAngVel));
    float weight = bracket(0.0f, speed - kStartSpeed, 1.0f - kStartSpeed) * (1.0f / (1.0f - kStartSpeed));
    float offDiagonal = 1.0f - EA::Math::fAbs(angle - deg2rad(45.0f)) / deg2rad(45.0f);
    return weight * offDiagonal;
}

// Steps the grab, tweak and uber animations through their states for the grab the input asks for (-1 for none),
// scoring the holds and releases; true while a grab, tweak or uber animation is playing.
bool cSpinControl::isGrabPlaying(int grab, bool unknown)
{
    // PORT: a replay that has drifted from its race can ask for any number; the grab tables have 15 entries.
    if (grab < -1 || grab > 14) grab = -1;
    float speedScale = getGrabAnimSpeedScale();
    cBEBAGTInterface* bagt = static_cast<cBEBAGTInterface*>(cBE::getBE()->getInterface(kInt_BAGT));
    bool secondUber = UberState >= eUS_SuperUberCapable;

    if (GrabState == kGS_Start) {
        if (grab == -1) {
            if (CurrentGrab != grab) {
                RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(-1.0f);
                RiderAnim->play(kAID_AirCycle, false, -1.0f);
                CurrentGrab = grab;
            }
        } else if (CurrentGrab != grab) {
            CurrentGrab = grab;
            if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab) {
                RiderAnim->play(bagt->getGrabAnim(AIIndex, CurrentGrab), true, -1.0f);
            } else {
                RiderAnim->play(bagt->getGrabAnim(AIIndex, CurrentGrab), false, -1.0f);
            }
            RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(speedScale);
        } else if (RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(0)) {
            GrabState = kGS_Locked;
        }
    }

    if (GrabState == kGS_Locked && RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(1)) {
        flagEventBoostPowerUp(
            RiderMetrix->evGrabHold(static_cast<eTrickNameGrab>(bagt->getGrabName(AIIndex, CurrentGrab))), 1);
        RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(0.0f);
        if (bagt->getGrabCycleAnim(AIIndex, CurrentGrab) != kAID_Invalid) {
            RiderAnim->play(static_cast<tAIAnimID>(bagt->getGrabCycleAnim(AIIndex, CurrentGrab)), false, -1.0f);
            RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(speedScale);
        }
        GrabState = kGS_Hold;
    }

    if (GrabState == kGS_Hold) {
        if (grab != CurrentGrab) {
            flagEventBoostPowerUp(
                RiderMetrix->evReleaseGrab(static_cast<eTrickNameGrab>(bagt->getGrabName(AIIndex, CurrentGrab))), 1);
            RiderAnim->blendOutAll(kSEQR_Graft, 0.33f);
            RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(speedScale);
            GrabState = kGS_Over;
        } else if (unknown) {
            RiderAnim->blendOutAll(kSEQR_Graft, 0.1f);
            RiderAnim->blendOutAll(kSEQR_Body, 0.1f);
            if (UberStateSec == 0.0f || (UbersAllowed & 1) == 0 ||
                bagt->getUberAnim(AIIndex, CurrentGrab, secondUber) == kAID_Invalid) {
                RiderAnim->play(bagt->getTweakAnim(AIIndex, CurrentGrab), false, -1.0f);
            } else {
                RiderAnim->play(bagt->getUberAnim(AIIndex, CurrentGrab, secondUber), false, -1.0f);
            }
            cAudioInterface::bxAudio()->Tweak(this);
            RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(speedScale);
            GrabState = kGS_TweakLocked;
        }
    }

    if (GrabState == kGS_TweakLocked) {
        if (grab == CurrentGrab && unknown && RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(1)) {
            RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(0.0f);
            if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak) {
                flagEventBoostPowerUp(
                    RiderMetrix->evGrabHold(static_cast<eTrickNameGrab>(bagt->getTweakName(AIIndex, CurrentGrab))), 1);
                if (bagt->getTweakCycleAnim(AIIndex, CurrentGrab) != kAID_Invalid) {
                    RiderAnim->play(static_cast<tAIAnimID>(bagt->getTweakCycleAnim(AIIndex, CurrentGrab)), false,
                                    -1.0f);
                    RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(speedScale);
                }
            } else {
                flagEventBoostPowerUp(RiderMetrix->evGrabHold(bagt->getUberName(AIIndex, CurrentGrab, secondUber)), 1);
                if (bagt->getUberCycleAnim(AIIndex, CurrentGrab, secondUber) != kAID_Invalid) {
                    RiderAnim->play(bagt->getUberCycleAnim(AIIndex, CurrentGrab, secondUber), false, -1.0f);
                    RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(speedScale);
                }
            }
            GrabState = kGS_TweakHold;
        } else if (RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(1) ||
                   RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(3) ||
                   RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(2)) {
            if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak) {
                flagEventBoostPowerUp(
                    RiderMetrix->evGrabHold(static_cast<eTrickNameGrab>(bagt->getTweakName(AIIndex, CurrentGrab))), 1);
                flagEventBoostPowerUp(
                    RiderMetrix->evReleaseGrab(static_cast<eTrickNameGrab>(bagt->getTweakName(AIIndex, CurrentGrab))),
                    1);
            } else {
                flagEventBoostPowerUp(RiderMetrix->evGrabHold(bagt->getUberName(AIIndex, CurrentGrab, secondUber)), 1);
                flagEventBoostPowerUp(RiderMetrix->evReleaseGrab(bagt->getUberName(AIIndex, CurrentGrab, secondUber)),
                                      1);
            }
            GrabState = kGS_Over;
        }
    }

    if (GrabState == kGS_TweakHold && (grab != CurrentGrab || !unknown)) {
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak) {
            flagEventBoostPowerUp(
                RiderMetrix->evReleaseGrab(static_cast<eTrickNameGrab>(bagt->getTweakName(AIIndex, CurrentGrab))), 1);
        } else {
            flagEventBoostPowerUp(RiderMetrix->evReleaseGrab(bagt->getUberName(AIIndex, CurrentGrab, secondUber)), 1);
        }
        RiderAnim->blendOutAll(kSEQR_Graft, 0.33f);
        RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(speedScale);
        GrabState = kGS_Over;
    }

    tAIAnimCategoryID category = RiderAnim->getCurrentAnimCategory(kSEQR_Body);
    if (GrabState == kGS_Over &&
        (category == kANCAT_AirCycle || RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(3))) {
        if (category == kANCAT_Uber && unknown && grab != -1 &&
            bagt->getUberAnim(AIIndex, grab, secondUber) != kAID_Invalid) {
            CurrentGrab = grab;
            RiderAnim->blendOutAll(kSEQR_Graft, 0.33f);
            RiderAnim->play(bagt->getUberAnim(AIIndex, CurrentGrab, secondUber), true, -1.0f);
            RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(speedScale);
            GrabState = kGS_TweakLocked;
        } else {
            GrabState = kGS_Start;
            CurrentGrab = -1;
        }
    }
    return category >= kANCAT_Grab && category <= kANCAT_Uber;
}

void cSpinControl::initDesSpin(float flipInput, float spinInput)
{
    if (spinInput > 0.0f) {
        DesSpin = deg2rad(180.0f);
    } else if (spinInput < 0.0f) {
        DesSpin = -deg2rad(180.0f);
    } else {
        DesSpin = 0.0f;
    }
    if (flipInput > 0.0f) {
        DesFlip = deg2rad(360.0f);
    } else if (flipInput < 0.0f) {
        DesFlip = -deg2rad(360.0f);
    } else {
        DesFlip = 0.0f;
    }
    CurSpin += AirAdjSpin;
    CurFlip += AirAdjFlip;
    TrickSpin += AirAdjSpin;
    TrickFlip += AirAdjFlip;
    AirAdjSpin = 0.0f;
    AirAdjFlip = 0.0f;
}

bool cSpinControl::checkChangeFakieAir()
{
    if (isChangeFakieAir()) {
        TrickSpin = minradian(TrickSpin + EA::Math::kPi);
        TrickFlip = -TrickFlip;
        AirAdjFlip = -AirAdjFlip;
        CurFlip = -CurFlip;
        DesFlip = -DesFlip;
        RiderAnim->play(kAID_ChangeFakieAir, false, -1.0f);
        return true;
    }
    return false;
}

// How long the rest of the current half spin takes (spinSec) and a whole half spin (halfSpinSec), shortened
// by a trick boost and by the rider spin attribute.
void cSpinControl::predictSpinSec(float& spinSec, float& halfSpinSec)
{
    float angle = EA::Math::fAbs(CurSpin - DesSpin);
    if (angle > deg2rad(180.0f)) {
        angle -= deg2rad(180.0f);
    }
    spinSec = angle / MaxSpinAngVel;
    halfSpinSec = deg2rad(180.0f) / MaxSpinAngVel;
    if (TrickBoostSec > 0.0f) {
        halfSpinSec *= 0.50006247f;
        spinSec *= 0.50006247f;
    }
    cBEStatInterface* stats = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat));
    float scale = 1.0f / (stats->getSpinAttrib(AIIndex, mForcedAttribLevel) * 0.50025916f + 1.0f);
    halfSpinSec *= scale;
    spinSec *= scale;
}

// How long the rest of the current flip takes (flipSec) and a whole flip (fullFlipSec), shortened by a trick
// boost and by the rider spin attribute.
void cSpinControl::predictFlipSec(float& flipSec, float& fullFlipSec)
{
    float angle = EA::Math::fAbs(CurFlip - DesFlip);
    if (angle > deg2rad(360.0f)) {
        angle -= deg2rad(360.0f);
    }
    flipSec = angle / MaxFlipAngVel;
    fullFlipSec = deg2rad(360.0f) / MaxFlipAngVel;
    if (TrickBoostSec > 0.0f) {
        fullFlipSec *= 0.50006247f;
        flipSec *= 0.50006247f;
    }
    cBEStatInterface* stats = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat));
    float scale = 1.0f / (stats->getSpinAttrib(AIIndex, mForcedAttribLevel) * 0.50025916f + 1.0f);
    fullFlipSec *= scale;
    flipSec *= scale;
}

bool cSpinControl::isGrabHeld() const
{
    return GrabState == kGS_Hold && RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab;
}

bool cSpinControl::isTweakHeld() const
{
    return GrabState == kGS_TweakHold && RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak;
}

bool cSpinControl::isUberHeld() const
{
    return GrabState == kGS_TweakHold && RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Uber;
}

// The direction of the current flip and spin as an angle, taking only the sign of each. noInput is set when
// there is neither.
float cSpinControl::getFlipSpinAng(bool& noInput) const
{
    float flip = CurFlip >= 0.0f ? (CurFlip > 0.0f ? 1.0f : 0.0f) : -1.0f;
    float spin = CurSpin >= 0.0f ? (CurSpin > 0.0f ? 1.0f : 0.0f) : -1.0f;
    noInput = flip == 0.0f && spin == 0.0f;
    return noInput ? 0.0f : EA::Math::fATan2(flip, spin);
}

float cSpinControl::getFlipSpinInputAng(bool& noInput) const
{
    noInput = FlipSpinInputAng == 1e30f;
    return noInput ? 0.0f : FlipSpinInputAng;
}

float cSpinControl::getInvertScale() const
{
    float scale = EA::Math::fAbs(minradian(CurFlip)) * (1.0f / EA::Math::kPi);
    return (ps2_max((scale - 0.5f), 0.0f)) * 2.0f; // >? because EA::Math::fMax does not match
}

float cSpinControl::getOffAxisScale() const
{
    float scale = EA::Math::fAbs(minradian(CurSpin)) * (2.0f / EA::Math::kPi);
    if (scale > 1.0f) {
        scale = 2.0f - scale;
    }
    scale = ps2_max((scale - 0.25f), 0.0f); // >? because EA::Math::fMax does not match
    return scale * (1.0f / 0.75f);
}

} // namespace ssx::online::ssx3::game
