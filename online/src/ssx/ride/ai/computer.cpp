// Copied from SSX (2000)'s decomp (ai/computer.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/computer.h"
#include <string.h>
#include "main/gametable.h"
#include "math/quat.h"
#include "math/eamath.h"
#include "input/input.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// ---- from SSX Tricky's src/ai/computer.cpp ----
// The table main/gamedata.h still declares under SSX Tricky's address.

// Descriptive name: whether a roll of 0 to 99, less 16, comes out below a rider's skill.
static inline bool rollSkill(int skill)
{
    return static_cast<int>(_AIrand() % 100 - 16) < skill;
}

// Descriptive name: -1, 0 or 1, for a direction's sign with a dead zone of a half around zero.
static inline int direction(float value)
{
    return value < -0.5f ? -1 : (value > 0.5f ? 1 : 0);
}

// Descriptive name: a value kept inside a range, as clampTrack in object/railmannode.cpp does for integers.
static inline float clamp(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}

// Descriptive name: whether an angle in degrees is just short of or just past a whole number of periods.
static inline int turnSize(int x) { return x > -1 ? x : -x; } // descriptive name
static inline bool isNearTurn(int angle, int period)
{
    int rest = turnSize(angle) % period;
    return period - 20 < rest || rest < 5;
}

// The seconds before landing by which a rider of this skill has his trick set (descriptive names).
static inline float getSkillTime(int skill)
{
    float speed = skill * 0.805783391f * (1.0f / 255.0f) + 0.782120347f;
    ASSERT(0.0f < speed);
    return 0.8f / speed;
}
static inline float getJumpTime(int fixed, const tRosterEntry* entry)
{
    if (fixed) {
        return 0.3f;
    }
    return getSkillTime(entry->Stats[kAbility_GrabSpeed]);
}

// The byte of a rider's roster entry that is read here.

// ---- from SSX Tricky's src/ai/player.cpp ----

cComputer::cComputer()
{
    Init();
}

// Starts to follow the path.
void cComputer::Init()
{
    mIsSpinTrick = 0;
    mIsGonnaMessUp = 0;
    mIsNaturalAir = 0;
    Driver = kDriver_Computer;
    mSpinAxis = 0.0f;
    mFlipAxis = 0.0f;
    mGrabID = kIS_NoGrab;
    mDesiredSpeed = 0.0f;
    mWanderTime = 0;
    mBadHeadingTime = 0;
    initSkill();
    mTargetID = -1;
    mAccuracy = BaseAccuracy;
    CurrentHandler = _9cComputer$mCruiseLogic[kCruise_FollowPath];
    HandlerIndex = kCruise_FollowPath;
}

// Starts over, as the rider and as the computer.
void cComputer::initAlways()
{
    Init();
    cBoarder::initAlways();
}

// How well he rides: nothing in semi-pro, else by his accuracy.
float cComputer::getSkill()
{
    if (port_rule_difficulty() ? port_rule_difficulty() == 1 : gRoster.Difficulty == kDifficulty_SemiPro) {
        return 0.0f;
    }
    if (mAccuracy != 1.0f) {
        return mAccuracy / 1.104f;
    }
    return 1.0f;
}

// The stick and the buttons for this frame, by the state the rider is in: the computer steers with the same commands
// as a player.
void cComputer::getControlCmd(tControlCmd* cmd)
{
    MEM_fill(cmd, 0, sizeof(tControlCmd));
    initSkill(); // PORT: Racer difficulty can change during a race
    updateTimeWarp(port_rule_no_catch_up() ? 1.0f : setupWarp());
    // PORT: they think 60 times a second at any update rate, and at once in a new control.
    if (port_tick_hz != 60 && !tickFrame60() && PortCmdState == ControlState) {
        *cmd = PortCmd;
        return;
    }
    PortCmdState = ControlState;
    // What they passed on the path since the last time, not since the last update.
    const float lastPathParam = PrevPathParam;
    if (port_tick_hz != 60 && PortPathParam < PrevPathParam && PrevPathParam - PortPathParam < 1000.0f) {
        PrevPathParam = PortPathParam;
    }
    PortPathParam = PathParam;
    switch (ControlState) {
    case CS_FakieCruise:
        cmd->CruiseCmd.CruiseTurn = kFullStick;
        break;
    case CS_Bump:
    case CS_Cruise:
    case CS_ChangeFakie:
    case CS_LandHard:
    case CS_LandNormal:
    case CS_GetupFromSit:
        getCruiseCmd(cmd);
        break;
    case CS_Prewind:
        getPrewindCmd(cmd);
        break;
    case CS_NaturalAir:
        getNaturalAirCmd(cmd);
        break;
    case CS_Jump:
        getJumpCmd(cmd);
        break;
    case CS_Spin:
        getSpinCmd(cmd);
        break;
    case CS_Air:
        getAirControlCmd(cmd);
        break;
    case CS_Wipeout:
        getWipeoutCmd(cmd);
        break;
    case CS_WipeoutRecover:
        cmd->WipeoutCmd.Reset = checkForReset();
        break;
    case CS_Railslide:
        getRailslideCmd(cmd);
        break;
    case CS_GateAnticipate:
        getGateCmd(cmd);
        break;
    case CS_GateLaunch:
    case CS_SitAndWait:
        cmd->GateCmd.Anticipate = kFullStick;
        break;
    case CS_Void:
    case CS_FinishLine:
    case CS_Gate2Base:
    case CS_LessonWait:
    case CS_ResetWait:
        break;
    }
    updateSkill();
    PrevPathParam = lastPathParam;
    PortCmd = *cmd;
}

// Rocks in the gate, and pulls back and pushes at the right time before the start; a weak rider does it late.
void cComputer::getGateCmd(tControlCmd* cmd)
{
    float left = -gApplication.getGame()->AI->EventTimer;
    if (left < (mAccuracy == 1.0f ? 30.0f : mAccuracy / 3.2585914f * 30.0f)) {
        cmd->GateCmd.Anticipate = kFullStick;
        return;
    }
    if (left < (mAccuracy == 1.0f ? 60.0f : mAccuracy / 3.2585914f * 60.0f)) {
        cmd->GateCmd.Anticipate = -kFullStick;
        return;
    }
    if (GateRock.X == 0.0f || mDesiredSpeed == 0.0f) {
        mDesiredSpeed = -1.0f;
    } else if (GateRock.X == 1.0f) {
        mDesiredSpeed = 1.0f;
    }
    cmd->GateCmd.Anticipate = static_cast<int>(mDesiredSpeed * 31.0f);
}

// Holds the jump until he is past it on the path, with the spin and flip he has chosen.
void cComputer::getPrewindCmd(tControlCmd* cmd)
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 50.0f, &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_Jump) {
            if (mask & 1 << PE_Jump) {
                if (Speed < mDesiredSpeed - 138.88889f) {
                    cmd->PrewindCmd.BoostHeld = 1;
                }
                cmd->PrewindCmd.JumpHeld = 1;
            }
            break;
        }
    }
    cmd->PrewindCmd.PrewindTurn = static_cast<int>(calcTurn(IntersectPos) * 31.0f);
    cmd->PrewindCmd.PrewindSpin = static_cast<int>(mSpinAxis * 31.0f);
    cmd->PrewindCmd.PrewindFlip = static_cast<int>(mFlipAxis * 31.0f);
}

void cComputer::getJumpCmd(tControlCmd* cmd)
{
}

// Asks to be put back when it is time, shoves a rider beside him, and steers by the logic he is in.
void cComputer::getCruiseCmd(tControlCmd* cmd)
{
    cmd->CruiseCmd.Reset = checkForReset();
    int value;
    if (checkForPunching(&value)) {
        cmd->CruiseCmd.ShoveRight = value;
        cmd->CruiseCmd.ShoveLeft = value ^ 1;
    }
    (this->*CurrentHandler)(cmd);
    if (gRoster.Mode == kGameModePracticeKnockdown && Quarry >= 0 && HandlerIndex != kCruise_JumpSetup) { // ONLINE: catches up, or waits
        const cBoarder* quarry = gApplication.getGame()->getRider(Quarry);
        const float behind = DistanceLeft - quarry->DistanceLeft;
        if (behind > 1000.0f) {
            cmd->CruiseCmd.CruiseBrake = 0;
            setupRecklessCrouch(cmd);
        } else if (behind < -400.0f) {
            cmd->CruiseCmd.BoostHeld = 0;
            cmd->CruiseCmd.CruiseCrouch = 0;
            if (Speed > 600.0f && Speed > quarry->Speed - 400.0f) {
                cmd->CruiseCmd.CruiseBrake = kFullStick;
            }
        }
    }
}

// Turns to the path shortly before he lands.
void cComputer::getNaturalAirCmd(tControlCmd* cmd)
{
    mIsNaturalAir = 1;
    mIsSpinTrick = 0;
    mIsGonnaMessUp = 0;
    if (AirPredictor.getAirTimeLeft() < 0.5f) {
        cmd->NaturalAirCmd.CruiseTurn = static_cast<int>(-calcTurn(IntersectPos) * 31.0f);
        mGrabID = kIS_NoGrab;
    }
}

// Only asks to be put back, when it is time.
void cComputer::getWipeoutCmd(tControlCmd* cmd)
{
    cmd->WipeoutCmd.AirTurn = 0;
    cmd->WipeoutCmd.AirTilt = 0;
    cmd->WipeoutCmd.Reset = checkForReset();
}

// Balances on the rail and jumps where the path says. When he is steady, a rider with enough trick ability spins on
// it.
void cComputer::getRailslideCmd(tControlCmd* cmd)
{
    int passed;
    int wantsSpin;
    int wantsFlip;
    if (checkForJumpEvent(&mDesiredSpeed, &passed, &wantsSpin, &wantsFlip) && passed) {
        cmd->RailslideCmd.JumpPressed = 1;
        setupPrewindState(wantsSpin, wantsFlip);
        return;
    }
    float turn = clamp(-Side.Vector.Z * 2.0f, -1.0f, 1.0f);
    float size = EA::Math::fAbs(turn);
    if (size > 0.1f) {
        cmd->RailslideCmd.RailBalance = static_cast<int>(turn * 31.0f);
    } else if (rollSkill(Entry->Stats[kAbility_Trick])) {
        cmd->RailslideCmd.SpinMode = 1;
        if (mSpinAxis == 0.0f) {
            mSpinAxis = turn;
        }
        float away = mSpinAxis < 0.0f ? 1.0f : -1.0f;
        cmd->RailslideCmd.RailBalance = static_cast<int>(away * 31.0f);
    }
}

// The buttons in the air: the trick held, a hit at a rider alongside, and turning to the landing.
void cComputer::getAirControlCmd(tControlCmd* cmd)
{
    float time = AirPredictor.getAirTimeLeft();
    int none = kIS_NoGrab;
    if (mGrabID != none) {
        float needed;
        if (mIsGonnaMessUp) {
            needed = 0.3f;
        } else {
            needed = getSkillTime(Entry->Stats[kAbility_GrabSpeed]);
        }
        if (time < needed) {
            mGrabID = none;
        }
    }
    cmd->AirCmd.GrabID = mGrabID;
    if (mGrabID != kIS_NoGrab) {
        return;
    }
    if (mIsNaturalAir) {
        float needed = getSkillTime(Entry->Stats[kAbility_GrabSpeed]);
        if (needed < AirPredictor.getCurAirTime() && needed < time) {
            mGrabID = chooseRandomGrab();
            mIsNaturalAir = 0;
        }
    }
    int side;
    if (checkForPunching(&side)) {
        cmd->AirCmd.ShoveRight = side & 1;
        cmd->AirCmd.ShoveLeft = (side ^ 1) & 1;
    }
    cmd->AirCmd.AirTurn = static_cast<int>(-calcTurn(IntersectPos) * 31.0f);
    t4Vector landing = AirPredictor.getLandNormal();
    cmd->AirCmd.AirTilt = static_cast<int>(-calcTilt(landing) * 31.0f);
}

// Holds the spin and the flip until there is just time to finish the turn before landing.
void cComputer::getSpinCmd(tControlCmd* cmd)
{
    float time = AirPredictor.getAirTimeLeft();
    if (mIsSpinTrick) {
        if (mFlipAxis != 0.0f) {
            int angle = static_cast<int>(FlipAngle * 57.2957764f);
            if (angle < 0) {
                angle = -angle;
            }
            int rest = angle % 360;
            if (340 < rest || rest < 5) {
                if (time < 6.2831855f / EA::Math::fAbs(Handler->FlipSpeed)) {
                    mFlipAxis = 0.0f;
                }
            }
        }
        if (mSpinAxis != 0.0f) {
            int angle = static_cast<int>(SpinAngle * 57.2957764f);
            int period = 180;
            if (BoardKind == kBoard_Alpine) {
                period = 360;
            }
            if (angle < 0) {
                angle = -angle;
            }
            int rest = angle % period;
            if (period - 20 < rest || rest < 5) {
                if (time < period * 0.0174532924f / EA::Math::fAbs(Handler->SpinSpeed)) {
                    mSpinAxis = 0.0f;
                }
            }
        }
    }
    int none = kIS_NoGrab;
    if (mGrabID != none) {
        float needed;
        if (mIsGonnaMessUp) {
            needed = 0.3f;
        } else {
            needed = getSkillTime(Entry->Stats[kAbility_GrabSpeed]);
        }
        if (time < needed) {
            mGrabID = none;
        }
    }
    cmd->SpinCmd.Spin = static_cast<int>(mSpinAxis * 31.0f);
    cmd->SpinCmd.Flip = static_cast<int>(mFlipAxis * 31.0f);
    cmd->SpinCmd.GrabID = mGrabID;
}

// Whether a rail begins on the part of the path he has just passed.
int cComputer::checkForRail()
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 0.0f,
                                                     &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_Railslide) {
            return 1;
        }
    }
    return 0;
}

// A jump on the path up to 3 metres ahead: the speed it asks for, whether he is at it, and whether it is one to spin
// and to flip on.
bool cComputer::checkForJumpEvent(float* speed, int* passed, int* wantsSpin, int* wantsFlip)
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 300.0f, &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_Jump) {
            int arg = events[i]->Arg;
            *speed = (arg >> 2) * 27.777777f;
            *wantsSpin = (arg >> 1) & 1;
            *wantsFlip = arg & 1;
            *passed = events[i]->ParamStart <= PathParam;
            return true;
        }
    }
    return false;
}

// A speed that the path asks for up to 6 metres ahead, and whether he is there.
bool cComputer::checkForSpeedZone(float* speed, int* passed)
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 600.0f, &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_SpeedZone) {
            *speed = events[i]->Arg * 27.777777f;
            *passed = PathParam >= events[i]->ParamStart;
            return true;
        }
    }
    return false;
}

// Looks for a rider beside this one to hit: returns whether there is one, and which side it is on.
bool cComputer::checkForPunching(int* side)
{
    if (cRace::Now->NoContact) { // ONLINE
        return false;
    }
    if (ExtraAnim == kExtraAnim_PunchLeft || ExtraAnim == kExtraAnim_PunchRight) {
        return false;
    }
    const bool knockdown = gRoster.Mode == kGameModePracticeKnockdown; // ONLINE: about it, which is what that is for
    if ((gApplication.getGame()->AI->Tick + (knockdown ? AIIndex * 7 : 0)) % (knockdown ? 24 : 60) != 0) {
        return false;
    }
    float roll = _AIrand() % 100;
    if ((knockdown ? 60.0f : 20.0f) < roll * (mAccuracy != 1.0f ? 1.0f - mAccuracy / 61.050213f : 0.0f)) {
        return false;
    }
    if (gRoster.Mode == kGameModePracticeKnockdown) {
        int skill = Entry->Stats[1];
        if (!(static_cast<int>(_AIrand() % 100 - 90) < skill)) {
            return false;
        }
    } else {
        int skill = Entry->Stats[1];
        if (!(static_cast<int>(_AIrand() % 100 - 48) < skill)) {
            return false;
        }
    }
    for (int i = 0; i < gApplication.getGame()->AI->NumberOfRidersAllocated; i++) {
        if (i != AIIndex && Slots[i].XYDist < 200.0f) {
            float across = minradian(Heading - Slots[i].Theta);
            if (knockdown && static_cast<unsigned int>(gApplication.getGame()->getRider(i)->MotionState - MS_Wipeout) < 2) {
                continue; // ONLINE
            }
            if (0.523598790f < EA::Math::fAbs(across) && EA::Math::fAbs(across) < 2.61799383f) {
                *side = 0.0f < across ? 1 : 0;
                return true;
            }
        }
    }
    return false;
}

// Picks a rider within 5 metres to go for, one in front before others; riders on the same special board leave each
// other alone. value gets whether he is to be hit.
bool cComputer::checkForTargets(int* value)
{
    if (gRoster.Mode == kGameModePracticeKnockdown) { // ONLINE: the one they go for, from further off
        const float reach = mTargetID >= 0 ? 4000.0f : 3000.0f;
        const bool near = Quarry >= 0 && Slots[Quarry].XYDist < reach && PathDistXY < (mTargetID >= 0 ? 900.0f : 700.0f) &&
                          gApplication.getGame()->getRider(Quarry)->FinishTime < 0;
        mTargetID = near ? Quarry : -1;
        *value = 1;
        return near;
    }
    if (mTargetID >= 0) {
        if (Slots[mTargetID].XYDist > 750.0f || PathDistXY > 500.0f) {
            mTargetID = -1;
        }
    }
    if (mTargetID < 0 && PathDistXY < 450.0f && gApplication.getGame()->AI->Tick % 12 == 0) {
        float best = 1e10f;
        for (int i = 0; i < gApplication.getGame()->AI->NumberOfRidersAllocated; i++) {
            if (i != AIIndex) {
                cBoarder* other = gApplication.getGame()->getRider(i);
                float distance = Slots[i].XYDist;
                if (!(distance > 500.0f)) {
                    int hit = checkForAttack(i);
                    float ahead = fCos(minradian(Slots[i].Theta - Heading));
                    if (hit) {
                        distance *= fabsf(ahead) + 1.0f;
                    } else {
                        distance *= 1.0f - ahead;
                    }
                    if (distance <= best) {
                        *value = hit;
                        best = distance;
                        mTargetID = i;
                    }
                }
            }
        }
    }
    return mTargetID >= 0;
}

// Whether to go for a rider: always in knockdown, else only if the two have hit each other since the last time. (The
// count is compared with the ability times 0.)
bool cComputer::checkForAttack(int index)
{
    if (cRace::Now->NoContact) { // ONLINE
        return false;
    }
    if (gRoster.Mode == kGameModePracticeKnockdown) {
        return true;
    }
    if (Slots[index].NumHits > Entry->Stats[14] * 0.0f) {
        Slots[index].NumHits = 0;
        return true;
    }
    return false;
}

// Whether he is further behind the rider he is matched with than allowed.
int cComputer::isFarBehind()
{
    int index = CheckID;
    if (index >= 0) {
        tOpponentInfo* slot = &Slots[index];
        if (slot->XYDist * fCos(slot->Theta - PathHeading + 3.1415927f) < LoCheckOffset) {
            return 1;
        }
    }
    return 0;
}

// Whether he is further ahead of the rider he is matched with than allowed.
int cComputer::isFarAhead()
{
    int index = CheckID;
    if (index >= 0) {
        tOpponentInfo* slot = &Slots[index];
        if (slot->XYDist * fCos(slot->Theta - PathHeading + 3.1415927f) > HiCheckOffset) {
            return 1;
        }
    }
    return 0;
}

// Whether the rider has been stuck, or going the wrong way, for long enough to be put back on the course.
bool cComputer::checkForReset()
{
    float angle = minradian(PathHeading - Heading);
    if (mTargetID < 0 && EA::Math::fAbs(angle) > 1.0471976f) {
        mBadHeadingTime++;
    } else {
        mBadHeadingTime = 0;
    }
    bool wrong = mBadHeadingTime > 60;
    if (MotionState == MS_Wipeout) {
        wrong = false;
        mWanderTime++;
    } else if (MotionState == MS_Railslide && mBadHeadingTime > 0) {
        return true;
    } else if (gRoster.Mode == kGameModePracticeKnockdown) {
        if (PathDistXY < 1500.0f) {
            mWanderTime = 0;
        } else {
            mWanderTime++;
        }
    } else if (MotionState == MS_Air || MotionState == MS_WipeoutRecover || PathDistXY < 1000.0f) {
        wrong = false;
        mWanderTime = 0;
        if (MotionState == MS_Air && AirPredictor.getCurAirTime() > 30.0f) {
            return true;
        }
    } else {
        mWanderTime++;
    }
    bool stuck = false;
    if (wrong) {
        stuck = true;
    } else {
        float time = mWanderTime;
        if ((mAccuracy == 1.0f ? time : time * (mAccuracy / 31.410845f)) > 222.0f) {
            stuck = true;
        }
    }
    switch (ControlState) {
    case CS_Wipeout:
    case CS_WipeoutRecover:
        stuck = (stuck || isFarBehind()) && !isFarAhead();
        break;
    default:
        stuck = stuck && mTargetID < 0;
        break;
    }
    return stuck;
}

// Picks what the rider does in the next jump: by his trick ability a spin or flip, either way round, and a grab.
void cComputer::setupPrewindState(int wantsSpin, int wantsFlip)
{
    int spin = 0;
    mGrabID = kIS_NoGrab;
    if (wantsSpin || wantsFlip) {
        spin = rollSkill(Entry->Stats[kAbility_Trick]);
    }
    mIsSpinTrick = spin;
    mIsGonnaMessUp = (_AIrand() % 100) * (mAccuracy == 1.0f ? 0.0f : 1.0f - mAccuracy / 3.03295708f) > 20.0f;
    mIsNaturalAir = 0;
    if (rollSkill(Entry->Stats[kAbility_Trick])) {
        mGrabID = chooseRandomGrab();
    } else {
        mGrabID = kIS_NoGrab;
    }
    if (mIsSpinTrick) {
        mSpinAxis = wantsSpin ? 1.0f : 0.0f;
        mFlipAxis = wantsFlip ? 1.0f : 0.0f;
        if (_AIrand() & 1) {
            mSpinAxis = -mSpinAxis;
        }
        if (_AIrand() & 1) {
            mFlipAxis = -mFlipAxis;
        }
    }
}

// Crouches for speed: all the way when he is slow, else as far as his accuracy lets him.
void cComputer::setupCrouch(tControlCmd* cmd)
{
    float scale;
    if (mAccuracy == 1.0f) {
        scale = 1.0f;
    } else {
        scale = mAccuracy / 2.211699f;
    }
    if (Speed < 833.3333f) {
        scale = 1.0f;
    }
    cmd->CruiseCmd.CruiseCrouch = static_cast<int>(scale * 31.0f);
}

// The same as setupCrouch, with the boost.
void cComputer::setupRecklessCrouch(tControlCmd* cmd)
{
    float scale;
    if (mAccuracy == 1.0f) {
        scale = 1.0f;
    } else {
        scale = mAccuracy / 2.211699f;
    }
    if (Speed < 833.3333f) {
        scale = 1.0f;
    }
    cmd->CruiseCmd.CruiseCrouch = static_cast<int>(scale * 31.0f);
    cmd->CruiseCmd.BoostHeld = 1;
}

// How fast his time runs (cBoarder::TimeWarp): faster when he is too far behind the rider he is matched with, slower
// when he is too far ahead.
float cComputer::setupWarp()
{
    int index = CheckID;
    if (index < 0) {
        return 1.0f;
    }
    ASSERT(LoCheckOffset < HiCheckOffset);
    tOpponentInfo* slot = &Slots[index];
    float ahead = -slot->XYDist * fCos(slot->Theta - PathHeading);
    float speed;
    if (ahead < LoCheckOffset) {
        speed = ((ahead - LoCheckOffset) / LoCheckOffset + 1.0f) * 1.1359849f;
    } else if (ahead > HiCheckOffset) {
        speed = 1.0f / (ahead - HiCheckOffset);
        speed *= 2.0487268f;
    } else {
        speed = 1.0f;
    }
    return clamp(speed, 0.7592164f, 1.1961861f);
}

// Once a second: rides better or worse by whether he is ahead of the rider he is matched with.
void cComputer::updateSkill()
{
    cGame* game = gApplication.getGame();
    if (game->AI->Tick % 60 == 0) {
        int index = CheckID;
        if (index < 0) {
            mAccuracy = BaseAccuracy;
        } else if (game->getRider(index)->RaceRanking < RaceRanking) {
            mAccuracy = BaseAccuracy;
        } else {
            mAccuracy = LeadAccuracy;
        }
        ASSERT(mAccuracy > 0.0f);
        ASSERT(mAccuracy <= 1.0f);
    }
}

// The rider's two skill factors for the mode, the round and the difficulty.
void cComputer::initSkill()
{
    tRaceRoster& race = *gGameData.getRoster();
    if (race.Mode == kGameModeCircuitRace) {
        int round = race.HeatAndCourse & 0xFFFF;
        unsigned int heat = static_cast<unsigned int>(race.HeatAndCourse) >> 16;
        if (round < 4) {
            LeadAccuracy = 0.40481392f;
            BaseAccuracy = 0.75485283f;
        } else if (round < 6) {
            LeadAccuracy = 0.7084023f;
            BaseAccuracy = 0.9092155f;
        } else {
            LeadAccuracy = 1.0f;
            BaseAccuracy = 1.0f;
        }
        float scale = 1.0f;
        // Retail's jump table has six equal entries: the cases are written out.
        switch (heat) {
        case 0:
            scale = 1.0f;
            break;
        case 1:
            scale = 1.0f;
            break;
        case 2:
            scale = 1.0f;
            break;
        case 3:
            scale = 1.0f;
            break;
        case 4:
            scale = 1.0f;
            break;
        case 5:
            scale = 1.0f;
            break;
        }
        LeadAccuracy *= scale;
        BaseAccuracy *= scale;
    } else if (race.Mode == kGameModePracticeRace) {
        if (race.Difficulty == 0) {
            LeadAccuracy = 0.27413622f;
            BaseAccuracy = 0.6069216f;
        } else if (race.Difficulty == 1) {
            LeadAccuracy = 0.60664713f;
            BaseAccuracy = 0.8423254f;
        } else {
            LeadAccuracy = 1.0f;
            BaseAccuracy = 1.0f;
        }
    } else {
        LeadAccuracy = 0.50875026f;
        BaseAccuracy = 1.0f;
    }
    // PORT: Racer difficulty in any kind of event: the game's own values for a single race's semi-pro, pro and super pro.
    switch (port_rule_difficulty()) {
    case 1:
        LeadAccuracy = 0.27413622f;
        BaseAccuracy = 0.6069216f;
        break;
    case 2:
        LeadAccuracy = 0.60664713f;
        BaseAccuracy = 0.8423254f;
        break;
    case 3:
        LeadAccuracy = 1.0f;
        BaseAccuracy = 1.0f;
        break;
    }
    if (LeadAccuracy > 1.0f) {
        LeadAccuracy = 1.0f;
    }
    if (BaseAccuracy > 1.0f) {
        BaseAccuracy = 1.0f;
    }
    ASSERT(LeadAccuracy > 0.0f);
    ASSERT(BaseAccuracy > 0.0f);
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

cComputer::~cComputer()
{
}

// This function and the five after it are the file's copies of cBoarderCache's empty virtual functions.
int func_00122090()
{
    return 0;
}

int func_00122098()
{
    return 0;
}

void func_001220A0()
{
}

void func_001220A8()
{
}

void func_001220B0()
{
}

void func_001220B8()
{
}

} // namespace ssx::online::ssx1::ride
