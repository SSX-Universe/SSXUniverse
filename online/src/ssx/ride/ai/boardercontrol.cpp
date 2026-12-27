// Copied from SSX (2000)'s decomp (ai/boardercontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/riderplayer.h"
#include "input/input.h"
#include "ai/boarderhandler.h"
#include "intersect/worldboarder.h"
#include "ai/computer.h"
#include "ai/riderscore.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
static inline bool isClipType(int clip, int type) { return gRiderSequenceInfo[clip].AnimCategory == type; }

// Leans towards a turn: less at low speed, and more slowly in powder.
static inline float Clamp(float value, float low, float high)
{
    return value < low ? low : (high < value ? high : value);
}

void cBoarder::setupLean(float turn)
{
    if (BoostWarp == 0.0f) {
        turn = Clamp(turn, -0.9051856f, 0.9051856f);
    }
    float full = 1138.2727f;
    if (BoardKind != kBoard_Alpine) {
        full = 1119.0095f;
        if (BoardKind == kBoard_BX) {
            full = 1134.9739f;
        }
    }
    float scale = Speed;
    scale /= full;
    if (scale < 1.0f) {
        turn *= scale;
    }
    float rate = bracket(0.1f, EA::Math::fAbs(turn - Lean.X) * 7.0173593f, 8.018349f);
    if (static_cast<unsigned int>(SurfaceType - eST_Snow_Powder) < 2) {
        rate *= 0.5999726f;
    }
    Lean.RateSlide(turn, rate);
}

// Leans towards the turn on a rail, the faster the further there is to go.
void cBoarder::setupRailBalance(float turn)
{
    Lean.RateSlide(turn, bracket(0.1f, EA::Math::fAbs(turn - Lean.X) * 7.0173593f, 8.018349f));
}

// Crouches or brakes, not both: the one that is on is let go of before the other starts.
void cBoarder::setupCrouchBrake(float first, float second)
{
    if (first > 0.0f && Brake.X != 0.0f) {
        Brake.RateSlide(0.0f, 5.0353317f);
    } else if (second != 0.0f && Crouch.X > 0.0f) {
        Crouch.RateSlide(0.0f, 5.002488f);
    } else {
        moveCrouch(first);
        moveBrake(second);
    }
}

// Moves the crouch towards a value, the faster the further it is.
void cBoarder::moveCrouch(float value)
{
    if (value > 0.0f && Brake.X != 0.0f) {
        value = 0.0f;
    }
    float rate = fabsf(value - Crouch.X);
    rate = rate < 0.1f ? 0.1f : rate;
    Crouch.RateSlide(value, rate * 5.002488f);
}

static inline float atLeast(float value, float least) { return value < least ? least : value; }
// Moves the brake towards a value. Its side goes with the lean's.
void cBoarder::moveBrake(float value)
{
    if (BoostWarp == 0.0f && ControlState != CS_FinishLine) {
        value = Clamp(value, -1.0f, 1.0f);
    }
    float target = value;
    float turn = Lean.X;
    float goal = Lean.Z;
    if (target != 0.0f && Crouch.X > 0.0f) {
        target = 0.0f;
    }
    if ((goal < 0.0f && target > 0.0f) || (goal > 0.0f && target < 0.0f)) {
        target = -value;
        if ((turn > 0.0f && goal < 0.0f) || (turn < 0.0f && goal > 0.0f)) {
            float brake = Brake.X;
            brake = fabsf(Lean.Y * brake / turn);
            Brake.RateSlide(target, brake);
        }
    }
    float rate = atLeast(fabsf(target - Brake.X), 0.1f);
    if (target == 0.0f) {
        rate = 1.1f - rate;
    }
    Brake.RateSlide(target, rate * 5.0353317f);
}

// Jumps off: straight up from a plain prewind, or into a spin or flip whose speed goes by the prewind and the rider's
// spin ability.
void cBoarder::releaseJump()
{
    endRailslide();
    switch (RiderAnim->CurrentAnimID) {
    case kAID_J_TAKEOFF:
    case kAID_RSJ_BSTAKEOFF:
    case kAID_RSJ_FSTAKEOFF:
        AirCycle.set(1.0f - Crouch.X);
        RiderAnim->playRailDismount();
        setControlState(CS_Air);
        return;
    case kAID_RSJ_BS_TOFLIPFWD:
    case kAID_RSJ_BS_TOFLIPBWD:
        PrewindFlip.X = -PrewindFlip.X;
        break;
    }
    float scale = (Entry->Stats[kAbility_Spin] * 0.6741781f * (1.0f / 255.0f) +
                   0.5449139f) * 11.5171995f;
    float forward = scale * PrewindSpin.X;
    float side = scale * (2.0f / 3.0f) * PrewindFlip.X;
    if (BoardKind == kBoard_Alpine) {
        forward *= 2.0f / 3.0f;
    }
    if (IsRidingFakie) {
        side = -side;
    }
    Handler->setSpeeds(forward, side);
    Handler->cSpinControl::IsLateSpin = 0;
    PrewindSpin.clear();
    PrewindFlip.clear();
    RiderAnim->playPrewindRelease();
    setControlState(CS_Spin);
}

// Runs the grab trick held on the pad: starts its clip, holds it, lets it go and scores it. Returns whether the clip
// of a trick is still playing.
bool cBoarder::updateTweak(int hold, int trick)
{
    if (TweakState == kTweak_NotRising) {
        if (!(0.0f < Velocity.Vector.Z)) {
            return 0;
        }
        TweakState = kTweak_None;
    }
    cRiderAnim* player;
    if (CurGrab != kIS_NoGrab) {
        if (RiderAnim->isGrabReached()) {
            if (GrabHoldTicks == 0) {
                getScoring()->evGrabHold(RiderAnim->CurrentAnimID);
            }
            if (GrabHoldTicks == 0 || tickFrame60()) { // PORT: the ticks are 60ths of a second (ps2/tick.h)
                GrabHoldTicks++;
                gpBXAudio->Tweak(this);
            }
        }
        if (hold && TweakState == kTweak_None && !RiderAnim->isGrabReached()) {
            TweakState = kTweak_TooEarly;
            return 1;
        }
        if (hold == (TweakState != kTweak_None)) {
            if (CurGrab == trick) {
                return 1;
            }
        }
        if (CurGrab != trick || TweakState != kTweak_None) {
            gpBXAudio->FadeRiderSound(this);
            player = RiderAnim;
            if (isClipType(player->CurrentAnimID, kAnimCategory_Tweak)) {
                player->clearHoldFrame(kAnimCategory_Tweak);
            } else {
                if (!player->isGrabReached()) {
                    if (RiderAnim->play(kAID_J_AIRT2S, 0, kClipPoint_Start) == kAID_None) {
                        getScoring()->evGrabHold(RiderAnim->CurrentAnimID);
                    }
                }
                RiderAnim->clearHoldFrame(kAnimCategory_Grab);
            }
            TweakState = kTweak_None;
            CurGrab = kIS_NoGrab;
            GrabHoldTicks = 0;
        } else {
            player = RiderAnim;
            if (isClipType(player->CurrentAnimID, kAnimCategory_Grab) && player->isGrabReached()) {
                RiderAnim->playTweak();
                getScoring()->setGrabPower(RiderAnim->CurrentAnimID);
                TweakState = kTweak_On;
            }
        }
    } else if (trick != kIS_NoGrab) {
        player = RiderAnim;
        if (!isClipType(player->CurrentAnimID, kAnimCategory_Tweak)) {
            player->FrameRateFactor = Entry->Stats[kAbility_GrabSpeed] * 0.80578339f *
                                        0.003921569f +
                                    0.78212035f;
            int anim = kAID_None;
            switch (trick) {
            case kIS_CanadianBacon:
                anim = RiderAnim->play(kAID_T_CANADIAN, 0, kClipPoint_Start);
                break;
            case kIS_ChickenSalad:
                anim = RiderAnim->play(kAID_T_CHICKENSALAD, 0, kClipPoint_Start);
                break;
            case kIS_Crail:
                anim = RiderAnim->play(kAID_T_CRAIL, 0, kClipPoint_Start);
                break;
            case kIS_Cross:
                anim = RiderAnim->play(kAID_T_CROSS, 0, kClipPoint_Start);
                break;
            case kIS_Experimental:
                anim = RiderAnim->play(kAID_T_EXPERIMENT, 0, kClipPoint_Start);
                break;
            case kIS_FlyingSquirrel:
                anim = RiderAnim->play(kAID_T_FLYINGSQUIRREL, 0, kClipPoint_Start);
                break;
            case kIS_Iguana:
                anim = RiderAnim->play(kAID_T_IGUANA, 0, kClipPoint_Start);
                break;
            case kIS_Indy:
                anim = RiderAnim->play(kAID_T_INDY, 0, kClipPoint_Start);
                break;
            case kIS_Japan:
                anim = RiderAnim->play(kAID_T_JAPAN, 0, kClipPoint_Start);
                break;
            case kIS_Lein:
                anim = RiderAnim->play(kAID_T_LEIN, 0, kClipPoint_Start);
                break;
            case kIS_Melancholy:
                anim = RiderAnim->play(kAID_T_MELANCHOLY, 0, kClipPoint_Start);
                break;
            case kIS_Method:
                anim = RiderAnim->play(kAID_T_METHOD, 0, kClipPoint_Start);
                break;
            case kIS_Mute:
                anim = RiderAnim->play(kAID_T_MUTE, 0, kClipPoint_Start);
                break;
            case kIS_Nosegrab:
                anim = RiderAnim->play(kAID_T_NOSEGRAB, 0, kClipPoint_Start);
                break;
            case kIS_Nuclear:
                anim = RiderAnim->play(kAID_T_NUCLEAR, 0, kClipPoint_Start);
                break;
            case kIS_RoastBeef:
                anim = RiderAnim->play(kAID_T_ROASTBEEF, 0, kClipPoint_Start);
                break;
            case kIS_Rocket:
                anim = RiderAnim->play(kAID_T_ROCKET, 0, kClipPoint_Start);
                break;
            case kIS_Seatbelt:
                anim = RiderAnim->play(kAID_T_SEATBELTAIR, 0, kClipPoint_Start);
                break;
            case kIS_Skunk:
                anim = RiderAnim->play(kAID_T_SKUNK, 0, kClipPoint_Start);
                break;
            case kIS_Slob:
                anim = RiderAnim->play(kAID_T_SLOBAIR, 0, kClipPoint_Start);
                break;
            case kIS_Spaghetti:
                anim = RiderAnim->play(kAID_T_SPAGHETTI, 0, kClipPoint_Start);
                break;
            case kIS_Stiffy:
                anim = RiderAnim->play(kAID_T_STIFFY, 0, kClipPoint_Start);
                break;
            case kIS_Stalefish:
                anim = RiderAnim->play(kAID_T_STALEFISH, 0, kClipPoint_Start);
                break;
            case kIS_Stalemaskey:
                anim = RiderAnim->play(kAID_T_STALEMASKY, 0, kClipPoint_Start);
                break;
            case kIS_SwissCheese:
                anim = RiderAnim->play(kAID_T_SWISSCHEESE, 0, kClipPoint_Start);
                break;
            case kIS_Tailgrab:
                anim = RiderAnim->play(kAID_T_TAILGRAB, 0, kClipPoint_Start);
                break;
            }
            RiderAnim->FrameRateFactor = 1.0f;
            if (anim != kAID_None) {
                CurGrab = trick;
                TweakState = kTweak_None;
                GrabHoldTicks = 0;
                return 1;
            }
        }
    }
    cRiderAnim* current = RiderAnim;
    if (isClipType(current->CurrentAnimID, kAnimCategory_Grab) || isClipType(current->CurrentAnimID, kAnimCategory_Tweak)) {
        if (current->isCurrentAnimEventJustSet(kClipPoint_Event1)) {
            getScoring()->evReleaseGrab(RiderAnim->CurrentAnimID);
        }
        return 1;
    }
    return 0;
}

// Shoves to one side or the other; which arm does it depends on whether he rides fakie.
void cBoarder::playPunchAnim(int left, int right)
{
    if (!left && !right) {
        return;
    }
    int state = ExtraAnim;
    if (state == kExtraAnim_PunchLeft || state == kExtraAnim_PunchRight) {
        return;
    }
    if (state != kExtraAnim_None) {
        cRiderAnim* player = RiderAnim;
        player->CurrentAnimID = removeExtraClips(&player->List);
        ExtraAnim = kExtraAnim_None;
    }
    RiderAnim->GraftingMask = kJoints_UpperBody;
    if (left) {
        if (IsRidingFakie) {
            RiderAnim->play(kAID_R_PUSHTS, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_R_ELBOWHS, 0, kClipPoint_Start);
        }
        ExtraAnim = kExtraAnim_PunchLeft;
    } else if (right) {
        if (IsRidingFakie) {
            RiderAnim->play(kAID_R_ELBOWHS, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_R_PUSHTS, 0, kClipPoint_Start);
        }
        ExtraAnim = kExtraAnim_PunchRight;
    }
    RiderAnim->GraftingMask = ALL_JOINTS;
}

// Now and then makes him wobble while he leans further into a hard turn.
void cBoarder::playLeanAnim()
{
    if (ExtraAnim != kExtraAnim_None) {
        return;
    }
    float turn = Lean.X;
    float size = fabsf(turn);
    if (size > 0.5502836f && turn * Lean.Y > 0.0f) {
        if (tickFrame60() && _AIrand() % 96 == 0) {
            float crouch = Crouch.X;
            ExtraAnim = kExtraAnim_Bobble;
            RiderAnim->GraftingMask = kJoints_Arms;
            if (crouch < 0.2f) {
                RiderAnim->play(size > 0.8000276f ? kAID_R_BOBBLEL : kAID_R_BOBBLEM, 0, kClipPoint_Start);
            } else if (crouch > 0.9f) {
                RiderAnim->play(kAID_R_BOBBLESM, 0, kClipPoint_Start);
            }
            RiderAnim->GraftingMask = ALL_JOINTS;
        }
    }
}

// Cheers when the boost bar is over half and a message shows points that were earned.
void cBoarder::playCheer()
{
    if (ExtraAnim != kExtraAnim_None) {
        return;
    }
    if (BoostPowerBar > 0.5f) {
        if (RiderAnim->CurrentAnimID == kAID_RL_BASECYCLEFAST) {
            int found = 0;
            for (int i = 0; i < 10; i++) {
                if ((getScoring()->Messages + i)->Type == kHFX_EarnPoints) {
                    found = 1;
                    break;
                }
            }
            if (found) {
                RiderAnim->GraftingMask = kJoints_UpperBody;
                RiderAnim->play(kAID_Cheer, 0, kClipPoint_Start);
                RiderAnim->GraftingMask = ALL_JOINTS;
                ExtraAnim = kExtraAnim_Cheer;
                gpBXAudio->SaySuccessfulTrick(this);
            }
        }
    }
}

// Starts the wobble he has in the air (cAirControl), on top of the sequence that plays.
void cBoarder::playLandBobble()
{
    cRiderAnim* player = RiderAnim;
    if (player->CurrentAnimID != kAID_A_LANDBOBBLE && ExtraAnim == kExtraAnim_None) {
        player->GraftingMask = kJoints_LandBobble;
        player->play(kAID_A_LANDBOBBLE, 0, kClipPoint_Start);
        RiderAnim->GraftingMask = ALL_JOINTS;
        ExtraAnim = kExtraAnim_LandBobble;
    }
}

// Forgets the extra sequence once the player has moved on from it.
void cBoarder::updateExtraAnim()
{
    int id = RiderAnim->CurrentAnimID;
    switch (ExtraAnim) {
    case kExtraAnim_Bobble:
        if (static_cast<unsigned int>(id - kAID_R_BOBBLESM) >= 3) {
            ExtraAnim = kExtraAnim_None;
        }
        break;
    case kExtraAnim_PunchLeft:
    case kExtraAnim_PunchRight:
        if (static_cast<unsigned int>(id - kAID_R_PUSHTS) >= 2) {
            ExtraAnim = kExtraAnim_None;
        }
        break;
    case kExtraAnim_Cheer:
        if (id != kAID_Cheer) {
            ExtraAnim = kExtraAnim_None;
        }
        break;
    case kExtraAnim_HeadCheck:
        if (static_cast<unsigned int>(id - kAID_R_HEADCHECKTS) >= 2) {
            ExtraAnim = kExtraAnim_None;
        }
        break;
    case kExtraAnim_LandBobble:
        if (id != kAID_A_LANDBOBBLE) {
            ExtraAnim = kExtraAnim_None;
        }
        break;
    case kExtraAnim_Land:
        if (static_cast<unsigned int>(id - kAID_L_ARMS) >= 3) {
            ExtraAnim = kExtraAnim_None;
            playCheer();
        }
        break;
    case kExtraAnim_None:
        break;
    }
}

void cAnimPlayer::clearHoldFrame(int value)
{
    List.clearHoldFramesOfType(value);
}
} // namespace ssx::online::ssx1::ride
