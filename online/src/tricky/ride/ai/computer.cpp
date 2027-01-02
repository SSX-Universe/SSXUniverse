// Copied from SSX Tricky's decomp (ai/computer.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/motionstates.h"
#include "outside.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"
#include "ai/computer.h"
#include "main/gamedata.h"
#include "math/eamath.h"
#include "bx/bxutil.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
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

cComputer::cComputer()
{
    Init();
}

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
    cruiseLogic = mCruiseLogic[kCruise_FollowPath];
    mCruiseLogicID = kCruise_FollowPath;
}

void cComputer::initAlways()
{
    Init();
    cBoarder::initAlways();
}

float cComputer::getSkill()
{
    if (gGameData.Roster.Difficulty == kDifficultyEasy) {
        return 0.0f;
    }
    if (mAccuracy != 1.0f) {
        return mAccuracy / 1.104f;
    }
    return 1.0f;
}

void cComputer::getControlCmd(tControlCmd* cmd)
{
    MEM_fill(cmd, 0, sizeof(tControlCmd));
    updateTimeWarp(setupWarp());
    switch (ControlState) {
    case CS_FakieCruise:
        cmd->CruiseCmd.CruiseTurn = kFullStick;
        break;
    case CS_Bump:
    case CS_Cruise:
    case CS_ChangeFakie:
    case CS_Gate2Base:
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
    case CS_LessonWait:
    case CS_ResetWait:
        break;
    }
    updateSkill();
}

// Rocks to and fro in the gate; near the end of the countdown goes one way, and just before the start the other (later for a less
// accurate rider).
void cComputer::getGateCmd(tControlCmd* cmd)
{
    float left = -cAppMan::TheAppMan->Game->AI->EventTimer;
    if (left < (mAccuracy == 1.0f ? 30.0f : mAccuracy / 3.2585914f * 30.0f)) {
        cmd->GateCmd.Anticipate = kFullStick;
        return;
    }
    if (left < (mAccuracy == 1.0f ? 60.0f : mAccuracy / 3.2585914f * 60.0f)) {
        cmd->GateCmd.Anticipate = -kFullStick;
        return;
    }
    // Until shortly before the start they rock to and fro; mDesiredSpeed holds the direction here.
    if (GateRock.X == GateRock.Z || mDesiredSpeed == 0.0f) {
        if (GateRock.X > 0.0f) {
            mDesiredSpeed = -1.0f;
        } else {
            mDesiredSpeed = 1.0f;
        }
    }
    cmd->GateCmd.Anticipate = static_cast<int>(mDesiredSpeed * kFullStick);
}

void cComputer::getPrewindCmd(tControlCmd* cmd)
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 50.0f, &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_Jump) {
            if (mask & (1 << PE_Jump)) {
                if (~Velocity < mDesiredSpeed - 5.0f * (100.0f / 3.6f)) { // 5 km/h
                    cmd->PrewindCmd.BoostHeld = true;
                }
                cmd->PrewindCmd.JumpHeld = true;
            }
            break;
        }
    }
    cmd->PrewindCmd.PrewindTurn = static_cast<int>(calcTurn(IntersectPos) * kFullStick);
    cmd->PrewindCmd.PrewindSpin = static_cast<int>(mSpinAxis * kFullStick);
    cmd->PrewindCmd.PrewindFlip = static_cast<int>(mFlipAxis * kFullStick);
}

void cComputer::getJumpCmd(tControlCmd* cmd)
{
}

void cComputer::getCruiseCmd(tControlCmd* cmd)
{
    cmd->CruiseCmd.Reset = checkForReset();
    int isLeft;
    if (checkForPunching(&isLeft)) {
        if (isLeft) {
            cmd->setAttack(-1);
        } else {
            cmd->setAttack(1);
        }
    }
    (this->*cruiseLogic)(cmd);
    if (gGameData.Roster.Mode == kGameModePracticeKnockdown && Quarry >= 0 && mCruiseLogicID != kCruise_JumpSetup) { // ONLINE: catches up, or waits
        const cBoarder* quarry = cAppMan::TheAppMan->Game->getRider(Quarry);
        const float behind = DistanceLeft - quarry->DistanceLeft, speed = ~Velocity;
        if (behind > 1000.0f) {
            cmd->CruiseCmd.CruiseBrake = 0;
            setupRecklessCrouch(cmd);
        } else if (behind < -400.0f) {
            cmd->CruiseCmd.BoostHeld = 0;
            cmd->CruiseCmd.CruiseCrouch = 0;
            if (speed > 600.0f && speed > ~quarry->Velocity - 400.0f) {
                cmd->CruiseCmd.CruiseBrake = kFullStick;
            }
        }
    }
}

void cComputer::getNaturalAirCmd(tControlCmd* cmd)
{
    mIsNaturalAir = 1;
    mIsSpinTrick = 0;
    mIsGonnaMessUp = 0;
    if (AirPredictor.AirTimeLeft < 0.5f) {
        cmd->NaturalAirCmd.CruiseTurn = static_cast<int>(-calcTurn(IntersectPos) * kFullStick);
        mGrabID = kIS_NoGrab;
    }
}

void cComputer::getWipeoutCmd(tControlCmd* cmd)
{
    cmd->WipeoutCmd.AirTurn = 0;
    cmd->WipeoutCmd.AirTilt = 0;
    cmd->WipeoutCmd.Reset = checkForReset();
}

void cComputer::getRailslideCmd(tControlCmd* cmd)
{
    int reached;
    int spin;
    int flip;
    if (checkForJumpEvent(&mDesiredSpeed, &reached, &spin, &flip) && reached) {
        cmd->RailslideCmd.JumpPressed = true;
        setupPrewindState(spin, flip);
        return;
    }
    float turn = clamp(-Side.Vector.Z * 2.0f, -1.0f, 1.0f);
    float size = EA::Math::fAbs(turn);
    if (size > 0.1f) {
        cmd->RailslideCmd.RailBalance = static_cast<int>(turn * kFullStick);
    } else if (rollSkill(Entry->Stats[kAbility_Trick])) {
        cmd->RailslideCmd.SpinMode = true;
        if (mSpinAxis == 0.0f) {
            mSpinAxis = turn;
        }
        float away = mSpinAxis < 0.0f ? 1.0f : -1.0f;
        cmd->RailslideCmd.RailBalance = static_cast<int>(away * kFullStick);
    }
}

// Holds the spin and flip until there is only time left to land them, picks the trick, and steers when neither is on.
void cComputer::getSpinCmd(tControlCmd* cmd)
{
    float time = AirPredictor.AirTimeLeft;
    if (mIsSpinTrick) {
        // Stop the flip and the spin when the board is straight and the time is too short for another turn.
        if (mFlipAxis != 0.0f) {
            int angle = static_cast<int>(FlipAngle * (180.0f / EA::Math::kPi));
            if (angle < 0) {
                angle = -angle;
            }
            angle %= 360;
            if (angle < 5 || angle > 340) {
                if (time < 2.0f * EA::Math::kPi / __builtin_fabsf(Handler->FlipSpeed)) {
                    mFlipAxis = 0.0f;
                }
            }
        }
        if (mSpinAxis != 0.0f) {
            int step = BoardKind == kBoard_Alpine ? 360 : 180; // in degrees; the others can land fakie too
            int angle = static_cast<int>(SpinAngle * (180.0f / EA::Math::kPi));
            if (angle < 0) {
                angle = -angle;
            }
            angle %= step;
            if (angle > step - 20 || angle < 5) {
                if (time < step * (EA::Math::kPi / 180.0f) / EA::Math::fAbs(Handler->SpinSpeed)) {
                    mSpinAxis = 0.0f;
                }
            }
        }
    }
    // Start a grab in a long natural air, or let go of it in time for the landing.
    if (mGrabID == kIS_NoGrab) {
        if (mIsNaturalAir) {
            float limit = 0.8f / scaleAbility(Entry->Stats[kAbility_GrabSpeed], 0.8057834f, 0.78212035f);
            if (AirPredictor.CurAirTime > limit && time > limit) {
                mGrabID = chooseRandomGrab();
                mIsNaturalAir = 0;
            }
        }
    } else if (mIsGonnaMessUp) {
        if (time < 0.3f) {
            mGrabID = kIS_NoGrab;
        }
    } else {
        if (time < 0.8f / scaleAbility(Entry->Stats[kAbility_GrabSpeed], 0.8057834f, 0.78212035f)) {
            mGrabID = kIS_NoGrab;
        }
    }
    cmd->SpinCmd.Spin = direction(mSpinAxis);
    cmd->SpinCmd.Flip = direction(mFlipAxis);
    cmd->SpinCmd.GrabID = mGrabID;
    // Without a trick: turn to the path and lie along the slope.
    if (mGrabID == kIS_NoGrab && mSpinAxis == 0.0f && mFlipAxis == 0.0f) {
        cmd->SpinCmd.AirTurn = direction(-calcTurn(IntersectPos));
        t4Vector landNormal = AirPredictor.GuessLandNormal;
        cmd->SpinCmd.AirTilt = direction(-calcTilt(landNormal));
    }
}

int cComputer::checkForRail()
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 0.0f, &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_Railslide) {
            return 1;
        }
    }
    return 0;
}

bool cComputer::checkForJumpEvent(float* speed, int* reached, int* spin, int* flip)
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 300.0f, &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_Jump) {
            int jump = events[i]->Arg; // the speed over a bit for a spin and one for a flip
            *speed = (jump >> 2) * 27.777777f; // km/h in cm/s
            *spin = (jump >> 1) & 1;
            *flip = jump & 1;
            *reached = events[i]->ParamStart <= PathParam;
            return true;
        }
    }
    return false;
}

bool cComputer::checkForSpeedZone(float* speed, int* reached)
{
    tPathEventNode** events;
    int mask = 0;
    int count = AIPath->getEventsInRange(PrevPathParam, PathParam + 600.0f, &events, &mask, 0);
    for (int i = 0; i < count; i++) {
        if (events[i]->Type == PE_SpeedZone) {
            *speed = events[i]->Arg * 27.777777f; // km/h in cm/s
            *reached = PathParam >= events[i]->ParamStart;
            return true;
        }
    }
    return false;
}

// Whether another rider is close enough beside this one, and on which side.
bool cComputer::checkForPunching(int* isLeft)
{
    if (cRace::Now->NoContact) { // ONLINE
        return false;
    }
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch) {
        return false;
    }
    cGame* game = cAppMan::TheAppMan->Game;
    const bool knockdown = gGameData.Roster.Mode == kGameModePracticeKnockdown; // ONLINE: about it, as in SSX (2000)
    if ((game->AI->Tick + (knockdown ? AIIndex * 7 : 0)) % (knockdown ? 24 : 6)) {
        return false;
    }
    if (knockdown && 60.0f < (_AIrand() % 100) * (mAccuracy != 1.0f ? 1.0f - mAccuracy / 61.050213f : 0.0f)) {
        return false;
    }
    for (int i = 0; i < game->AI->NumberOfRidersAllocated; i++) {
        if (i != AIIndex && Slots[i].XYDist < 200.0f) {
            float angle = minradian(Heading - Slots[i].Theta);
            float size = __builtin_fabsf(angle);
            if (size > EA::Math::kPi / 6.0f && size < EA::Math::kPi - EA::Math::kPi / 6.0f) {
                const int motion = game->getRider(i)->MotionState;
                bool isEnemy = knockdown && motion != MS_Wipeout && motion != MS_WipeoutRecover; // ONLINE: anybody who still stands
                if (!knockdown && PissedOff && PissedAIIndex == i) {
                    switch (PissedOffType) {
                    case kAnger_Low:
                        break;
                    case kAnger_Medium:
                        isEnemy = true;
                        break;
                    case kAnger_High:
                        isEnemy = true;
                        break;
                    }
                }
                if (isEnemy) {
                    *isLeft = angle > 0.0f;
                    return true;
                }
            }
        }
    }
    return false;
}

// Keeps or picks the rider to go for: the nearest one, with those behind counted as further away.
bool cComputer::checkForTargets(int* attack)
{
    if (gGameData.Roster.Mode == kGameModePracticeKnockdown) { // ONLINE: the one they go for, from further off
        const float reach = mTargetID >= 0 ? 4000.0f : 3000.0f;
        const bool near = Quarry >= 0 && Slots[Quarry].XYDist < reach && PathDistXY < (mTargetID >= 0 ? 900.0f : 700.0f) &&
                          cAppMan::TheAppMan->Game->getRider(Quarry)->FinishTime < 0;
        mTargetID = near ? Quarry : -1;
        *attack = 1;
        return near;
    }
    if (mTargetID >= 0) {
        if (Slots[mTargetID].XYDist > 1050.0f || PathDistXY > 600.0f) {
            mTargetID = -1;
        }
    }
    if (mTargetID < 0 && PathDistXY < 540.0f && cAppMan::TheAppMan->Game->AI->Tick % 12 == 0) {
        float best = 1e10f;
        for (int i = 0; i < cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated; i++) {
            if (i != AIIndex) {
                float distance = Slots[i].XYDist;
                if (!(distance > 700.0f)) {
                    int isEnemy = checkForAttack(i);
                    float ahead = fCos(minradian(Slots[i].Theta - Heading));
                    if (isEnemy) {
                        distance *= __builtin_fabsf(ahead) + 1.0f;
                    } else {
                        distance *= 1.0f - ahead;
                    }
                    if (distance <= best) {
                        *attack = isEnemy;
                        best = distance;
                        mTargetID = i;
                    }
                }
            }
        }
    }
    return mTargetID >= 0;
}

bool cComputer::checkForAttack(int index)
{
    if (cRace::Now->NoContact) { // ONLINE
        return false;
    }
    if (gGameData.Roster.Mode == kGameModePracticeKnockdown) {
        return true;
    }
    bool isEnemy = false;
    if (PissedOff && PissedAIIndex == index) {
        switch (PissedOffType) {
        case kAnger_Low:
            break;
        case kAnger_Medium:
            if (HasGivenUpAnger == 0) {
                isEnemy = true;
            }
            break;
        case kAnger_High:
            isEnemy = true;
            break;
        }
    }
    return isEnemy;
}

int cComputer::isFarBehind()
{
    int index = CheckID;
    if (index >= 0) {
        tOpponentInfo* slot = &Slots[index];
        if (slot->XYDist * fCos(slot->Theta - PathHeading + EA::Math::kPi) < LoCheckOffset) {
            return 1;
        }
    }
    return 0;
}

int cComputer::isFarAhead()
{
    int index = CheckID;
    if (index >= 0) {
        tOpponentInfo* slot = &Slots[index];
        if (slot->XYDist * fCos(slot->Theta - PathHeading + EA::Math::kPi) > HiCheckOffset) {
            return 1;
        }
    }
    return 0;
}

// Whether the rider has been stuck, or going the wrong way, for long enough to be put back on the course.
bool cComputer::checkForReset()
{
    // How long the rider has looked away from the path with nobody to follow, and how long they have been far from it.
    float angle = minradian(PathHeading - Heading);
    if (mTargetID < 0 && EA::Math::fAbs(angle) > EA::Math::kPi / 3.0f) {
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
    } else if (gGameData.Roster.Mode == kGameModePracticeKnockdown) {
        if (PathDistXY < 1500.0f) {
            mWanderTime = 0;
        } else {
            mWanderTime++;
        }
    } else if (MotionState == MS_Air || MotionState == MS_WipeoutRecover || PathDistXY < 1000.0f) {
        wrong = false;
        mWanderTime = 0;
        if (MotionState == MS_Air && AirPredictor.CurAirTime > 30.0f) {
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
    // A fallen rider is also put back when far behind, but not when far ahead; the others not while they follow somebody.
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

// Picks what the rider does in the next jump: a spin or flip if the jump asks for one, more often for the better riders, and a
// grab.
void cComputer::setupPrewindState(int spin, int flip)
{
    int isTrick = 0;
    mGrabID = kIS_NoGrab;
    if (spin || flip) {
        isTrick = rollSkill(Entry->Stats[kAbility_Trick]);
    }
    mIsSpinTrick = isTrick;
    mIsGonnaMessUp = (_AIrand() % 100) * (mAccuracy == 1.0f ? 0.0f : 1.0f - mAccuracy / 14.454015f) > 20.0f;
    mIsNaturalAir = 0;
    if (rollSkill(Entry->Stats[kAbility_Trick])) {
        mGrabID = chooseRandomGrab();
    } else {
        mGrabID = kIS_NoGrab;
    }
    if (mIsSpinTrick) {
        mSpinAxis = spin ? 1.0f : 0.0f;
        mFlipAxis = flip ? 1.0f : 0.0f;
        if (_AIrand() & 1) {
            mSpinAxis = -mSpinAxis;
        }
        if (_AIrand() & 1) {
            mFlipAxis = -mFlipAxis;
        }
    }
}

void cComputer::setupCrouch(tControlCmd* cmd)
{
    float scale;
    if (mAccuracy == 1.0f) {
        scale = 1.0f;
    } else {
        scale = mAccuracy / 2.211699f;
    }
    if (~Velocity < kph2cps(30.0f)) {
        scale = 1.0f;
    }
    cmd->CruiseCmd.CruiseCrouch = static_cast<int>(scale * kFullStick);
}

void cComputer::setupRecklessCrouch(tControlCmd* cmd)
{
    float scale;
    if (mAccuracy == 1.0f) {
        scale = 1.0f;
    } else {
        scale = mAccuracy / 2.211699f;
    }
    if (~Velocity < kph2cps(30.0f)) {
        scale = 1.0f;
    }
    cmd->CruiseCmd.CruiseCrouch = static_cast<int>(scale * kFullStick);
    cmd->CruiseCmd.BoostHeld = true;
}

// How fast time should go for the rider, by how far ahead the rider in CheckID is.
float cComputer::setupWarp()
{
    int index = CheckID;
    if (index < 0) {
        return 1.0f;
    }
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
    return clamp(speed, 0.70005476f, 1.5022597f);
}

void cComputer::updateSkill()
{
    cGame* game = cAppMan::TheAppMan->Game;
    if (game->AI->Tick % 60 == 0) {
        int index = CheckID;
        if (index < 0) {
            mAccuracy = BaseAccuracy;
        } else if (game->getRider(index)->RaceRanking < RaceRanking) {
            mAccuracy = BaseAccuracy;
        } else {
            mAccuracy = LeadAccuracy;
        }
    }
}

void cComputer::initSkill()
{
    tRaceRoster* roster = gGameData.getRoster();
    if (roster->Mode == kGameModeCircuitRace) {
        int heat = roster->HeatAndCourse & 0xFFFF;
        unsigned int event = static_cast<unsigned int>(roster->HeatAndCourse) >> 16;
        if (heat == kHeat_QuarterFinal) {
            LeadAccuracy = 0.40481392f;
            BaseAccuracy = 0.75485283f;
        } else if (heat == kHeat_SemiFinal) {
            LeadAccuracy = 0.7084023f;
            BaseAccuracy = 0.9092155f;
        } else {
            LeadAccuracy = 0.95130837f;
            BaseAccuracy = 1.0f;
        }
        float scale = 1.0f;
        // By the event of the circuit; all eight have the same value.
        switch (event) {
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
        case 6:
            scale = 1.0f;
            break;
        case 7:
            scale = 1.0f;
            break;
        }
        LeadAccuracy *= scale;
        BaseAccuracy *= scale;
    } else if (roster->Mode == kGameModePracticeRace) {
        if (roster->Difficulty == kDifficultyEasy) {
            LeadAccuracy = 0.27413622f;
            BaseAccuracy = 0.6069216f;
        } else if (roster->Difficulty == kDifficultyMedium) {
            LeadAccuracy = 0.65664715f;
            BaseAccuracy = 0.87232536f;
        } else {
            LeadAccuracy = 0.94908917f;
            BaseAccuracy = 1.0f;
        }
    } else {
        LeadAccuracy = 0.50875026f;
        BaseAccuracy = 1.0f;
    }
    if (LeadAccuracy > 1.0f) {
        LeadAccuracy = 1.0f;
    }
    if (BaseAccuracy > 1.0f) {
        BaseAccuracy = 1.0f;
    }
}

} // namespace ssx::online::tricky::ride
