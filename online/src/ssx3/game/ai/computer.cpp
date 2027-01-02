// Copied from SSX 3 (the decomp's src/ai/computer.cpp).
#include "common.h"
#include "ai/riderhandler.h"
#include "replay/replaycache.h"
#include "outside.h"
#include "ai/ridermetrix.h"
#include "ai/computer.h"
#include "ai/control/boardpresscontrol.h"
#include "eamath.h"
#include "be/beintaggression.h"
#include "ai/rider.h"
#include "path/pathsys.h"
#include "path/basepath.h"
#include "bx/bxutil.h"
#include "be/beintbagt.h"
#include "ai/rideranim.h"
#include "ai/airpredictor.h"
#include "ai/control/gatecontrol.h"
#include "ai/control/naturalaircontrol.h"
#include "ai/control/railslidecontrol.h"
#include "ai/control/prewindcontrol.h"
#include "ai/control/spincontrol.h"
#include "confman/cmai.h"

namespace ssx::online::ssx3::game {

cComputer::cComputer(bool isActor) : cComputer(isActor, false)
{
}

cComputer::cComputer(bool isActor, bool isPlayer) : cPlayer(isPlayer)
{
    if (isActor) {
        Actor = true;
    }
    Init();
}

void cComputer::Init()
{
    mGrabID = -1;
    mIsSpinTrick = false;
    mIsGonnaMessUp = false;
    mIsNaturalAir = false;
    mToRail = false;
    mIsUber = false;
    mIsTweak = false;
    mToPipe = false;
    mHoldToLandTime = 0.0f;
    mSpinAxis = 0.0f;
    mFlipAxis = 0.0f;
    mGrabStartTime = 0.0f;
    mGrabEndTime = 0.0f;
    mDesiredSpeed = 0.0f;
    mWanderTime = 0;
    mBadHeadingTime = 0;
    mCruiseLogicID = 0;
    mBlockTimer = 0.0f;
    mShouldIBlock = false;
    mStartJumpPos = t4Vector::Origin;
    mEndJumpPos = t4Vector::Origin;
    mBoardPressTimer = 0;
    initRiderDifficulty();
    mAccuracy = 1.0f;
    mTargetID = -1;
    setCruiseLogic(1);
    MEM_fill(GrabHistoryCounter, 0, sizeof(GrabHistoryCounter));
    MEM_fill(UberHistoryCounter, 0, sizeof(UberHistoryCounter));
    MEM_fill(TweakHistoryCounter, 0, sizeof(TweakHistoryCounter));
    resetCounters();
}

void cComputer::reInit()
{
    Init();
}

// Nothing of its own to release; g++ destroys the cRiderHandler bases and the shared cRider.
cComputer::~cComputer()
{
}

// The AI's stand-in for reading a pad: builds the command for the current control state.
void cComputer::getControlCmd(tControlCmd& cmd)
{
    MEM_fill(&cmd, 0, sizeof(tControlCmd));
    updateTimeWarp(setupWarp());
    int state = getControlState();
    // PORT: the computer decides 60 times a second, as on the PS2 (it counts updates and rolls dice as it goes), and
    // holds the buttons until then; it only decides early when it is in another state.
    if (!tickFrame60() && state == mPortCmdState) {
        cmd = mPortCmd;
        if (ReplayCache) {
            ReplayCache->updateControlCmd(cmd);
        }
        return;
    }
    switch (state) {
    case CS_Cruise:
        getCruiseCmd(cmd.CruiseCmd);
        break;
    case CS_Prewind:
        getPrewindCmd(reinterpret_cast<tPrewindCmd&>(cmd));
        break;
    case CS_Gate:
        getGateCmd(reinterpret_cast<tGateCmd&>(cmd));
        break;
    case CS_NaturalAir:
        getNaturalAirCmd(reinterpret_cast<tNaturalAirCmd&>(cmd));
        break;
    case CS_Railslide:
        getRailslideCmd(reinterpret_cast<tRailslideCmd&>(cmd));
        break;
    case CS_Spin:
        getSpinCmd(reinterpret_cast<tSpinCmd&>(cmd));
        break;
    case CS_Wipeout:
        getWipeoutCmd(reinterpret_cast<tWipeoutCmd&>(cmd));
        break;
    case CS_BoardPress:
        getBoardPressCmd(reinterpret_cast<tBoardPressCmd&>(cmd));
        break;
    case CS_Bump:
    case CS_Reset:
    case CS_FinishLine:
    case CS_Handplant:
    case CS_UberGrind:
    case CS_Void:
        break;
    }
    if (state != CS_Spin) {
        mGrabEndTime = 0.0f;
    }
    mPortCmd = cmd;
    mPortCmdState = state;
    if (ReplayCache) { // standing in for the player, whose commands the replay records
        ReplayCache->updateControlCmd(cmd);
    }
}

// A punch or a block comes from the attack buttons; blocking holds both.
void cComputer::getCruiseCmd(tCruiseCmd& cmd)
{
    cmd.Reset = checkForReset();
    mToRail = false;
    bool right;
    if (checkForPunching(right)) {
        if (right) {
            cmd.AttackRight = 1;
        } else {
            cmd.AttackLeft = 1;
        }
    } else if (checkForBlock()) {
        cmd.AttackRight = 1;
        cmd.AttackLeft = 1;
    }
    (this->*cruiseLogic)(cmd);
    if (SSXApp->Knockdown && PissedOff && mCruiseLogicID != 0) { // ONLINE: catches up with whom they go for, or waits, as in SSX (2000)
        cRider* quarry = SSXApp->getGame()->getAI()->getRider(PissedAIIndex);
        const float behind = DistanceLeft - quarry->getDistanceLeft(), speed = ~Velocity;
        cRider* player = getRival();
        if (behind > 1000.0f || (player != 0 && DistanceLeft - player->getDistanceLeft() > 2500.0f)) { // nor do they wait for each other while the player gets away
            cmd.setCruiseBrake(0.0f);
            setupRecklessCrouch(cmd);
        } else if (behind < -400.0f) {
            cmd.BoostHeld = 0;
            cmd.BoostPressed = 0;
            cmd.setCruiseCrouch(0.0f);
            if (speed > 600.0f && speed > ~quarry->getVelocity() - 400.0f) {
                cmd.setCruiseBrake(1.0f);
            }
        }
    }
}

// Holds jump until the take-off point (the end of the pipe jump, or a jump event just ahead) and steers
// towards the jump; boosts while under the desired speed.
void cComputer::getPrewindCmd(tPrewindCmd& cmd)
{
    cAIPath* path = getAIPath();
    tPathEventNode events[12];
    int count = path->getEventsInRange(PrevPathParam, PathParam + 50.0f, events, 12);
    int jump = -1;
    if (~Velocity < mDesiredSpeed - 5.0f * 27.77778f /* 5 km/h in cm/s */) {
        cmd.BoostHeld = 1;
    }
    if (mToPipe) {
        t4Vector jumpDir = mEndJumpPos - mStartJumpPos;
        t4Vector riderDir = Orientation.P - mStartJumpPos;
        if (~riderDir < ~jumpDir - 50.0f) {
            cmd.JumpHeld = 1;
        }
        return;
    }
    for (int i = 0; i < count; i++) {
        if (events[i].Type == PE_Jump) {
            jump = i;
            cmd.JumpHeld = 1;
            break;
        }
    }
    if (jump != -1) {
        t4Vector offset = PathPos - Orientation.P;
        offset = offset * 0.5f;
        t4Vector target = path->getPathPos(events[jump].ParamEnd, 0);
        cmd.setPrewindTurn(calcTurn(target - offset));
    }
    cmd.setPrewindSpin(mSpinAxis);
    cmd.setPrewindFlip(mFlipAxis);
}

// Steers towards the target; on a board press event it also leans into the press.
void cComputer::getBoardPressCmd(tBoardPressCmd& cmd)
{
    bool backwards;
    bool isBoardPress = checkForBoardPress(backwards);
    float press = 1.0f;
    if (backwards) {
        press = -1.0f;
    }
    cmd.setCruiseTurn(calcTurn(calculateTargetPos()));
    if (isBoardPress) {
        cmd.setBoardPress(press);
        t4Vector side = Transform.getXAxis();
        float balance = bracket(-1.0f, side.z * 2.0f, 1.0f);
        if (EA::Math::fAbs(balance) > 0.1f) {
            cmd.setRailBalance(balance);
        }
    } else {
        cmd.setBoardPress(0.0f);
    }
}

// Jumps off the rail at a jump event; otherwise balances, spins and boosts up to the speed zone's speed.
void cComputer::getRailslideCmd(tRailslideCmd& cmd)
{
    bool inRange;
    bool flag3;
    bool flag2;
    bool flag1;
    bool flag0;
    bool isJump = checkForJumpEvent(mDesiredSpeed, inRange, flag3, flag2, flag1, flag0);
    mToRail = flag2;
    cmd.UberGrindID = -1;
    if (isJump && inRange) {
        cmd.JumpPressed = 1;
        cmd.JumpHeld = 1;
        setupPrewindState(flag1, flag0, flag2, flag3);
        return;
    }
    t4Vector side = Transform.getXAxis();
    float balance = bracket(-1.0f, side.z * 2.0f, 1.0f);
    if (EA::Math::fAbs(balance) > 0.1f) {
        cmd.RailBalance = static_cast<int>(balance * 31.0f);
    }
    if (static_cast<unsigned int>(RailslideMode - kRSM_FS) >= 2
        && RiderAnim->getCurrentAnimCategory(kSEQR_Body) != kANCAT_RailSpin) {
        float spin = -1.0f;
        if (mSpinAxis < 0.0f) {
            spin = 1.0f;
        }
        cmd.RailSpin = static_cast<int>(spin * 31.0f);
    }
    bool inZone;
    bool isZone = checkForSpeedZone(mDesiredSpeed, inZone);
    float speed = ~Velocity;
    if (isZone && inZone && speed < mDesiredSpeed - 5.0f * 27.77778f /* 5 km/h in cm/s */) {
        cmd.BoostHeld = 1;
    }
}

// Stops spinning and flipping when there is too little air time left to finish the rotation.
void cComputer::setupEndSpin(float airTime)
{
    float spinSec;
    float nextSpinSec;
    float flipSec;
    float nextFlipSec;
    RiderHandler->predictSpinSec(spinSec, nextSpinSec);
    RiderHandler->predictFlipSec(flipSec, nextFlipSec);

    if (isAboutToRail(airTime)) {
        mFlipAxis = 0.0f;
        mSpinAxis = 0.0f;
    } else if (mIsSpinTrick) {
        if (mSpinAxis != 0.0f) {
            if (airTime + 0.1f < spinSec) {
                mSpinAxis = 0.0f;
            } else if (airTime + 0.1f < nextSpinSec && spinSec - 0.4f < 0.0f) {
                mSpinAxis = 0.0f;
            }
        }
        if (mFlipAxis != 0.0f) {
            if (airTime + 0.1f < flipSec) {
                mSpinAxis = mFlipAxis = 0.0f;
            } else if (airTime + 0.1f < nextFlipSec && flipSec - 0.4f < 0.0f) {
                mSpinAxis = mFlipAxis = 0.0f;
            }
        }
    }
}

// Picks, holds and drops the grab over the jump and steers the spin and flip; resets a rider that has been
// headed for a very long fall for 31 frames.
void cComputer::getSpinCmd(tSpinCmd& cmd)
{
    cAirPredictor* predictor = AirPredictor;
    float airTime;
    if (predictor->isSimDone()) {
        airTime = predictor->getAirTimeLeft();
        if (airTime > 15.0f) {
            mEndOfTheWorldTimer += tickFrame60();
        } else {
            mEndOfTheWorldTimer = 0;
        }
    } else {
        airTime = 100.0f;
        mEndOfTheWorldTimer = 0;
    }
    if (mEndOfTheWorldTimer >= 31) {
        mEndOfTheWorldTimer = 0;
        cmd.Reset = 1;
        return;
    }
    if (!mIsGonnaMessUp) {
        setupEndSpin(airTime);
        if (mGrabEndTime <= 0.0f) {
            mGrabEndTime = 15.0f;
        }
        if (mIsNaturalAir) {
            mGrabEndTime = airTime;
            mIsNaturalAir = false;
        } else if (mGrabID == -1 && airTime > 0.5f && airTime < mGrabEndTime
                   && RiderAnim->getCurrentAnimCategory(kSEQR_Body) != kANCAT_Uber) {
            mGrabID = chooseGrabMain(airTime);
        } else if (isAboutToRail(airTime)) {
            mIsTweak = false;
            mGrabID = -1;
        } else if (airTime <= mHoldToLandTime + 0.3f || (mGrabStartTime - airTime > 2.0f && !mIsUber)) {
            mIsTweak = false;
            mGrabID = -1;
            mIsUber = false;
        }
    } else if (mFlipAxis == 0.0f && mGrabID == -1) {
        mGrabID = _AIrand() % 15;
        if (_AIrand() & 1) {
            mIsTweak = true;
        }
    }
    cmd.setSpinAdjust(mSpinAxis);
    cmd.setFlipAdjust(mFlipAxis);
    cmd.GrabID = mGrabID;
    if (mIsUber) {
        cmd.Tweak = 1;
    } else if (mIsTweak) {
        cmd.Tweak = 1;
    } else {
        cmd.Tweak = 0;
    }
    if (mToRail == true) {
        cmd.setAirAdjRotLR(-1.0f);
    }
    if (mGrabID == -1 && mSpinAxis == 0.0f && mFlipAxis == 0.0f) {
        // empty in retail too (a compiled-out check)
    }
}

// With enough air time left it spins and flips; right before landing it steers at the target instead.
void cComputer::getNaturalAirCmd(tNaturalAirCmd& cmd)
{
    cAirPredictor* airPredictor = AirPredictor;
    float airTime = airPredictor->isSimDone() ? airPredictor->getAirTimeLeft() : 0.0f;
    mIsSpinTrick = false;
    mIsGonnaMessUp = false;
    mIsNaturalAir = true;
    mToRail = false;
    mGrabID = -1;
    if (airTime > 1.0f) {
        mIsSpinTrick = true;
        mSpinAxis = 1.0f;
        if (_AIrand() & 1) {
            mSpinAxis = -mSpinAxis;
        }
    } else {
        mSpinAxis = 0.0f;
    }
    if (airTime > 3.0f) {
        mIsSpinTrick = true;
        mFlipAxis = 1.0f;
        if (_AIrand() & 1) {
            mFlipAxis = -mFlipAxis;
        }
    } else {
        mFlipAxis = 0.0f;
    }
    if (airTime < 0.5f && mFlipAxis == 0.0f && mSpinAxis == 0.0f) {
        cmd.setCruiseTurn(-calcTurn(calculateTargetPos()));
        mGrabID = -1;
    }
    cmd.GrabID = mGrabID;
}

void cComputer::getWipeoutCmd(tWipeoutCmd& cmd)
{
    cmd.Reset = checkForReset();
}

// At the start gate the first riders launch on time; otherwise the computer rocks by a random amount.
void cComputer::getGateCmd(tGateCmd& cmd)
{
    float ticksLeft = static_cast<float>(SSXApp->getGame()->getAI()->CountdownTicksLeft); // ONLINE: 180.0f - AITick() in the game, whose races always wait as long
    float launchTick = 33.0f;
    launchTick -= (getAIIndex() - 1) * 10;
    if (ticksLeft < launchTick && getAIIndex() < 4) {
        cmd.Anticipate = 31;
    } else if (ticksLeft < 72.0f && getAIIndex() < 3) {
        cmd.Anticipate = -31;
    } else {
        if (tickFrame60() && AITick() % 20 == 0) {
            mDesiredSpeed = _AIrand() * 0.01f;
            if ((_AIrand() & 1) == 0) {
                mDesiredSpeed = -mDesiredSpeed;
            }
        }
        cmd.Anticipate = static_cast<int>(mDesiredSpeed * 31.0f);
    }
}

// Unpacks a jump event's argument: the speed to take the jump at and four flags.
static inline void decodePathJump(int arg, float& speed, bool& flag3, bool& flag2, bool& flag1, bool& flag0)
{
    speed = (arg >> 4) * 27.77778f; // km/h to cm/s (retail 0x41DE38E5)
    flag3 = (arg >> 3) & 1;
    flag2 = (arg >> 2) & 1;
    flag1 = (arg >> 1) & 1;
    flag0 = arg & 1;
}

// Looks for a jump event within 300 of the rider's path position and sets up the jump from it.
bool cComputer::checkForJumpEvent(float& speed, bool& inRange, bool& flag3, bool& flag2, bool& flag1, bool& flag0)
{
    tPathEventNode events[12];
    cAIPath* path = AIPath;
    int numEvents = path->getEventsInRange(PrevPathParam, PathParam + 300.0f, events, 12);

    for (int i = 0; i < numEvents; i++) {
        if (events[i].Type == PE_Jump) {
            decodePathJump(events[i].Arg, speed, flag3, flag2, flag1, flag0);
            inRange = events[i].ParamStart <= PathParam;
            mStartJumpPos = path->getPathPos(events[i].ParamStart, 0);
            mEndJumpPos = path->getPathPos(events[i].ParamEnd, 0);
            return true;
        }
    }
    return false;
}

// A speed zone event's argument is its speed in km/h (inline on the PS2).
static inline void decodePathSpeed(int arg, float& speed)
{
    speed = arg * 27.77778f; // cm/s per km/h, one bit above 100/3.6
}

// Looks 600 cm ahead on the AI path for a speed zone; inZone is set once the rider has reached it.
bool cComputer::checkForSpeedZone(float& speed, bool& inZone)
{
    tPathEventNode events[12];
    int count = getAIPath()->getEventsInRange(PrevPathParam, PathParam + 600.0f, events, 12);
    for (int i = 0; i < count; i++) {
        if (events[i].Type == PE_SpeedZone) {
            decodePathSpeed(events[i].Arg, speed);
            inZone = events[i].ParamStart <= PathParam;
            return true;
        }
    }
    return false;
}

// Looks ahead on the AI path for a board press event; press is set from its argument.
bool cComputer::checkForBoardPress(bool& press)
{
    tPathEventNode events[12];
    int count = getAIPath()->getEventsInRange(PrevPathParam, PathParam + 50.0f, events, 12);
    press = false;
    for (int i = 0; i < count; i++) {
        if (events[i].Type == PE_BoardPress) {
            press = events[i].Arg > 0;
            return true;
        }
    }
    return false;
}

// Whether a rail slide event lies on the path ahead.
bool cComputer::checkForRail()
{
    tPathEventNode events[12];
    int count = getAIPath()->getEventsInRange(PrevPathParam, PathParam, events, 12);
    for (int i = 0; i < count; i++) {
        if (events[i].Type == PE_Railslide) {
            return true;
        }
    }
    return false;
}

// Drops the target when it is far away or the rider has wandered off the path; otherwise, every 12th tick near
// the path, targets the closest rider within 700 in front of it (or beside it, for a rider to attack).
bool cComputer::checkForTargets(bool& attack)
{
    if (SSXApp->Knockdown) { // ONLINE: the one they go for, from further off
        const float reach = mTargetID >= 0 ? 4000.0f : 3000.0f;
        const bool near = PissedOff && Opponents[PissedAIIndex].XYDist < reach && PathDistXY < (mTargetID >= 0 ? 900.0f : 700.0f) &&
                          !SSXApp->getGame()->getAI()->getRider(PissedAIIndex)->isPastFinishLine();
        mTargetID = near ? PissedAIIndex : -1;
        attack = true;
        return near;
    }
    if (mTargetID >= 0) {
        if (Opponents[mTargetID].XYDist > 700.0f * 1.5f || PathDistXY > 600.0f) {
            mTargetID = -1;
        }
    }
    if (mTargetID < 0 && PathDistXY < 600.0f * 0.9f && tickFrame60() && AITick() % 12 == 0) {
        float bestScore = 10000000000.0f;
        for (int i = 0; i < PORT_MAX_RIDERS; i++) {
            if (!Opponents[i].IsValid) {
                continue;
            }
            float score = Opponents[i].XYDist;
            if (score > 700.0f) {
                continue;
            }
            bool shouldAttack = checkForAttack(i);
            float heading = EA::Math::fATan2(getFront().y, getFront().x); // the inlined cRider::getHeading
            float cosDiff = EA::Math::fCos(minradian(Opponents[i].Theta - heading));
            if (shouldAttack) {
                score *= EA::Math::fAbs(cosDiff) + 1.0f;
            } else {
                score *= 1.0f - cosDiff;
            }
            if (score <= bestScore) {
                mTargetID = i;
                bestScore = score;
                attack = shouldAttack;
            }
        }
    }
    return mTargetID >= 0;
}

// Sets up the trick the computer winds up for before a jump.
void cComputer::setupPrewindState(bool spin, bool flip, bool toRail, bool toPipe)
{
    mGrabID = -1;
    bool& isSpinTrick = mIsSpinTrick; // retail takes the address first
    isSpinTrick = spin || flip;
    mIsGonnaMessUp = shouldRiderWipeout();
    mIsNaturalAir = false;
    mToRail = toRail;
    mToPipe = toPipe;

    if (mIsSpinTrick) {
        mSpinAxis = spin ? 1.0f : 0.0f;
        mFlipAxis = flip ? 1.0f : 0.0f;
        // Either direction, at random.
        if (_AIrand() & 1) {
            mSpinAxis = -mSpinAxis;
        }
        if (_AIrand() & 1) {
            mFlipAxis = -mFlipAxis;
        }
    }
}

// As setupRecklessCrouch, but without boost, and riders below difficulty 20 don't crouch.
void cComputer::setupCrouch(tCruiseCmd& cmd)
{
    float crouch = 0.97f;
    if (~Velocity < 833.33344f) {
        crouch = 1.0f;
    }
    if (mRiderDifficulty < 20.0f) {
        crouch = 0.0f;
    }
    cmd.setCruiseCrouch(crouch);
}

// Crouches (fully when slow) with boost held.
void cComputer::setupRecklessCrouch(tCruiseCmd& cmd)
{
    float crouch = 0.97f;
    if (~Velocity < 833.33344f) {
        crouch = 1.0f;
    }
    cmd.setCruiseCrouch(crouch);
    cmd.BoostPressed = 1;
    cmd.BoostHeld = 1;
}

// The higher the trick difficulty, the rarer a wipeout.
bool cComputer::shouldRiderWipeout()
{
    return mTrickDifficulty * 100.0f <= _AIrand() % 100;
}

// With uber grabs allowed (and not at location 14), the trick difficulty is the chance of one.
bool cComputer::shouldRiderUber()
{
    if (!isUberGrabAllowed()) {
        return false;
    }
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    if (race->getLocationID() == kLOCATION_ABC1) {
        return false;
    }
    unsigned int roll = _AIrand();
    float chance = mTrickDifficulty * 100.0f;
    return roll % 100 < chance;
}

// Tweaks with a 30% to 100% chance, rising with the trick difficulty.
bool cComputer::shouldRiderTweak()
{
    unsigned int roll = _AIrand();
    float chance = mTrickDifficulty * 70.0f + 30.0f;
    return roll % 100 < chance;
}

// Grabs with a 60% to 100% chance, rising with the trick difficulty.
bool cComputer::shouldRiderGrab()
{
    unsigned int roll = _AIrand();
    float chance = mTrickDifficulty * 40.0f + 60.0f;
    return roll % 100 < chance;
}

// A path difficulty from two small codes whose meaning isn't known yet (level 1-5, index 1, 2 or other).
int cComputer::updateRiderPathDifficulty(int level, int index)
{
    switch (level) {
    case 1:
        if (index == 1) {
            return 1;
        } else if (index == 2) {
            return 1;
        }
        return 2;
    case 2:
        if (index == 1) {
            return 1;
        } else if (index == 2) {
            return 1;
        }
        return 2;
    case 3:
        if (index == 1) {
            return 0;
        } else if (index == 2) {
            return 1;
        }
        return 1;
    case 4:
        if (index == 1) {
            return 0;
        } else if (index == 2) {
            return 0;
        }
        return 1;
    case 5:
        if (index == 1) {
            return 0;
        } else if (index == 2) {
            return 0;
        }
        return 0;
    default:
        return 0;
    }
}

// A rider's tuning for its level (1 to 5). Difficulties 0 and 2 then replace the skill values and the top
// catch-up distance. The trick difficulty is written as a percentage.
void cComputer::setIndividualRiderDifficulty(int level, eBEDifficultyLevel difficulty)
{
    switch (level) {
    case 1:
        mRiderDifficulty = 100.0f;
        mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider1TrickLevel;
        LoCheckOffset = -49670.1406f;
        HiCheckOffset = 47500.0f;
        mGlueStrengthLevel = AI_GLUE_NONE;
        break;
    case 2:
        mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider2RidingLevel;
        mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider2TrickLevel;
        LoCheckOffset = -70000.0f;
        HiCheckOffset = 45000.0f;
        mGlueStrengthLevel = AI_GLUE_SLOWDOWN;
        break;
    case 3:
        mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider3RidingLevel;
        mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider3TrickLevel;
        LoCheckOffset = -81571.1797f;
        HiCheckOffset = 40000.0f;
        mGlueStrengthLevel = AI_GLUE_SLOWDOWN;
        break;
    case 4:
        mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider4RidingLevel;
        mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider4TrickLevel;
        LoCheckOffset = -80321.1797f;
        HiCheckOffset = 37500.0f;
        mGlueStrengthLevel = AI_GLUE_SLOWDOWN;
        break;
    case 5:
        mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider5RidingLevel;
        mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkill_kRider5TrickLevel;
        LoCheckOffset = -92500.0f;
        HiCheckOffset = 32500.0f;
        mGlueStrengthLevel = AI_GLUE_SLOWDOWN;
        break;
    }
    if (difficulty == 0) {
        switch (level) {
        case 1:
            mRiderDifficulty = 100.0f;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider1TrickLevelEasy;
            HiCheckOffset = 45000.0f;
            break;
        case 2:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider2RidingLevelEasy;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider2TrickLevelEasy;
            HiCheckOffset = 42500.0f;
            break;
        case 3:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider3RidingLevelEasy;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider3TrickLevelEasy;
            HiCheckOffset = 37500.0f;
            break;
        case 4:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider4RidingLevelEasy;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider4TrickLevelEasy;
            HiCheckOffset = 32500.0f;
            break;
        case 5:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider5RidingLevelEasy;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillEasy_kRider5TrickLevelEasy;
            HiCheckOffset = 30000.0f;
            break;
        }
    } else if (difficulty == 2) {
        switch (level) {
        case 1:
            mRiderDifficulty = 100.0f;
            mTrickDifficulty = 100.0f;
            HiCheckOffset = 50000.0f;
            break;
        case 2:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider2RidingLevelHard;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider2TrickLevelHard;
            HiCheckOffset = 47500.0f;
            break;
        case 3:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider3RidingLevelHard;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider3TrickLevelHard;
            HiCheckOffset = 40000.0f;
            break;
        case 4:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider4RidingLevelHard;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider4TrickLevelHard;
            HiCheckOffset = 37500.0f;
            break;
        case 5:
            mRiderDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider5RidingLevelHard;
            mTrickDifficulty = cfm_sav::AI_DifficultyTuner_EditRiderSkillHard_kRider5TrickLevelHard;
            HiCheckOffset = 32500.0f;
            break;
        }
    }
    mTrickDifficulty *= 0.01f;
}

// Sets the difficulty for the race from the rider's AI index and the heat; the super AI rule maxes it out,
// otherwise some locations raise the trick difficulty.
void cComputer::updateRiderDifficulty()
{
    int heat = SSXApp->getGameManager()->iHeatNum;
    int level = getAIIndex();
    if (level < 0) {
        level = 1;
    }
    level = (level + 4) % 5 + 1; // ONLINE: there can be more than the five that have a level of their own
    if (Human) { // standing in for the player, whose index is 0: the levels start at 1
        level = 1;
    }
    mPathDifficulty = updateRiderPathDifficulty(level, heat);
    if (level == 1 && heat == 3) {
        mShouldTakeShortcuts = true;
    } else {
        mShouldTakeShortcuts = false;
    }
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    if (race->getGameMode() == kGAMEMODE_SLOPESTYLE || race->getGameMode() == kGAMEMODE_PNTSCHALLENGE
        || race->getGameMode() == kGAMEMODE_TIMECHALLENGE) {
        mShouldBeRandom = true;
    } else {
        mShouldBeRandom = false;
    }
    cBENewPlayerInterface* player = static_cast<cBENewPlayerInterface*>(cBE::getBE()->getInterface(kInt_Newplayer));
    setIndividualRiderDifficulty(
        level, static_cast<eBEDifficultyLevel>(player->getDifficultyLevel(race->getGameMode() == kGAMEMODE_RACE)));
    race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    if (race->getGameEvent() == kGAMEEVENT_RIVALTIME) {
        mPathDifficulty = 0;
    } else if (race->getGameEvent() == kGAMEEVENT_RIVALPOINTS) {
        mPathDifficulty = 2;
    }
    bool superAI = false; // ONLINE: there is no such rule yet
    if (superAI) {
        mTrickDifficulty = 1.0f;
        mRiderDifficulty = 100.0f;
        mShouldTakeShortcuts = true;
        LoCheckOffset = -100.0f;
        HiCheckOffset = 100.0f;
        mGlueStrengthLevel = AI_GLUE_SPEEDUP;
        if (level == 1 || level == 2) {
            mPathDifficulty = 2;
        } else {
            mPathDifficulty = 1;
        }
        return;
    }
    if (race->getLocationID() == kLOCATION_ERA5) {
        mTrickDifficulty += mTrickDifficulty * 0.25f;
    } else if (race->getLocationID() == kLOCATION_CRA3 || race->getLocationID() == kLOCATION_DRA4) {
        mTrickDifficulty += mTrickDifficulty * 0.1f;
    }
    if (mTrickDifficulty > 1.0f) {
        mTrickDifficulty = 1.0f;
    }
}

void cComputer::setAttributeLevels()
{
    cBEStatInterface* stat = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat));
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    if (race->getLocationPeak() == kPEAK_3) {
        stat->setStatLevel(getAIIndex(), 7);
    } else if (race->getLocationPeak() == kPEAK_2) {
        stat->setStatLevel(getAIIndex(), 4);
    } else {
        stat->setStatLevel(getAIIndex(), 1);
    }
}

void cComputer::initRiderDifficulty()
{
    updateRiderDifficulty();
}

int cComputer::chooseGrabMain(float airTime)
{
    int grab = -1;
    // 100 means there is no predicted landing.
    if (!isAboutToRail(airTime) && airTime > 0.75f && airTime != 100.0f) {
        if (shouldRiderUber()) {
            grab = chooseRandomUberGrab(airTime);
        }
        if (grab == -1) {
            if (shouldRiderTweak()) {
                grab = chooseRandomTweakGrab(airTime);
            }
            if (grab == -1) {
                if (shouldRiderGrab()) {
                    grab = chooseRandomGrab(airTime);
                }
            }
        }
    }
    return grab;
}

// A random plain grab, if there is air time left to hold it; notes when to start and end it.
int cComputer::chooseRandomGrab(float airTime)
{
    mIsUber = false;
    mIsTweak = false;
    mGrabStartTime = airTime;

    int grab = _AIrand() % 15;
    cBEBAGTInterface* bagt = static_cast<cBEBAGTInterface*>(cBE::getBE()->getInterface(kInt_BAGT));
    tAIAnimID anim = bagt->getGrabAnim(getAIIndex(), grab);
    float speed = getGrabAnimSpeedScale();
    float grabTime = RiderAnim->getAIAnimEventTime(anim, 2) / speed;
    float holdTime = RiderAnim->getAIAnimEventTime(anim, 1) / speed;

    if (airTime < grabTime) {
        return -1;
    }
    mGrabEndTime = airTime - grabTime;
    mHoldToLandTime = grabTime - holdTime;
    if (grab != -1 && grab < 15) {
        GrabHistoryCounter[grab]++;
    }
    return grab;
}

// The tweak used least that fits in the air time, or -1.
int cComputer::chooseRandomTweakGrab(float airTime)
{
    mIsUber = false;
    mGrabStartTime = airTime;
    int best = -1;
    int bestCount = 10000;
    cBEBAGTInterface* bagt = static_cast<cBEBAGTInterface*>(cBE::getBE()->getInterface(kInt_BAGT));
    float speed = getGrabAnimSpeedScale();
    for (int grab = 1; grab < 15; grab++) {
        tAIAnimID anim = bagt->getTweakAnim(getAIIndex(), grab);
        if (anim == kAID_Invalid) { // no tweak
            continue;
        }
        tAIAnimID uber = (UbersAllowed & 1)
            ? bagt->getUberAnim(getAIIndex(), grab, UberState >= eUS_SuperUberCapable)
            : kAID_Invalid;
        if (UberStateSec > 0.0f && uber != kAID_Invalid) {
            continue;
        }
        tAIAnimID grabAnim = bagt->getGrabAnim(getAIIndex(), grab);
        float grabTime = RiderAnim->getAIAnimEventTime(grabAnim, 1) / speed;
        float holdTime = RiderAnim->getAIAnimEventTime(anim, 1) / speed;
        float animTime = RiderAnim->getAIAnimEventTime(anim, 2) / speed;
        if (animTime + grabTime < airTime && TweakHistoryCounter[grab] < bestCount) {
            mIsTweak = true;
            best = grab;
            mHoldToLandTime = animTime - holdTime;
            mGrabEndTime = airTime - (animTime + grabTime);
            bestCount = TweakHistoryCounter[grab];
        }
    }
    if (best != -1 && best < 15) {
        TweakHistoryCounter[best]++;
    }
    return best;
}

// The uber grab used least that fits in the air time, or -1. Only during the uber state.
int cComputer::chooseRandomUberGrab(float airTime)
{
    mIsTweak = false;
    if (UberStateSec <= 0.0f) {
        return -1;
    }
    mGrabStartTime = airTime;
    int best = -1;
    int bestCount = 10000;
    cBEBAGTInterface* bagt = static_cast<cBEBAGTInterface*>(cBE::getBE()->getInterface(kInt_BAGT));
    float speed = getGrabAnimSpeedScale();
    for (int grab = 0; grab < 15; grab++) {
        tAIAnimID anim = bagt->getUberAnim(getAIIndex(), grab, UberState >= eUS_SuperUberCapable);
        if (anim == kAID_Invalid) { // no uber
            continue;
        }
        tAIAnimID grabAnim = bagt->getGrabAnim(getAIIndex(), grab);
        float grabTime = RiderAnim->getAIAnimEventTime(grabAnim, 1) / speed;
        float holdTime = RiderAnim->getAIAnimEventTime(anim, 1) / speed;
        float animTime = RiderAnim->getAIAnimEventTime(anim, 2) / speed;
        if (animTime + grabTime < airTime && UberHistoryCounter[grab] < bestCount) {
            mIsUber = true;
            best = grab;
            mHoldToLandTime = animTime - holdTime;
            mGrabEndTime = airTime - (animTime + grabTime);
            bestCount = UberHistoryCounter[grab];
        }
    }
    if (best != -1 && best < 15) {
        UberHistoryCounter[best]++;
    }
    return best;
}

// Forgets which grabs, uber grabs and tweaks were used recently.
void cComputer::resetCounters()
{
    for (int i = 0; i < 15; i++) {
        GrabHistoryCounter[i] = 0;
        UberHistoryCounter[i] = 0;
        TweakHistoryCounter[i] = 0;
    }
}

// Whether the computer rider should be reset: after more than a second of facing over 60 degrees away from the path
// while it has no target, or after wandering (not in the air and away from the path) for 223 frames. A rider in the
// air too long, or on a rail while facing the wrong way, is reset at once.
bool cComputer::checkForReset()
{
    float heading = EA::Math::fATan2(getFront().y, getFront().x); // the inlined cRider::getHeading
    float headingDiff = minradian(PathHeading - heading);
    if (mTargetID < 0) {
        // fabsf (the compiler builtin): EA::Math::fAbs schedules differently here
        if (fabsf(headingDiff) > deg2rad(60.0f)) {
            mBadHeadingTime += tickFrame60();
        } else {
            mBadHeadingTime = 0;
        }
    } else {
        mBadHeadingTime = 0;
    }
    bool wrongWay = mBadHeadingTime > 60;
    if (getMotionState() == MS_Wipeout) {
        wrongWay = false;
        mWanderTime += tickFrame60();
    } else if (getMotionState() == MS_Railslide && mBadHeadingTime > 0) {
        return true;
    } else if (getMotionState() == MS_Air || PathDistXY < 1000.0f) {
        mWanderTime = 0;
        wrongWay = false;
        if (getMotionState() == MS_Air && getAirPredictor()->getCurrentAirTime() > 30.0f) {
            return true;
        }
    } else {
        mWanderTime += tickFrame60();
    }
    bool reset = wrongWay || mWanderTime >= 223;
    if (getControlState() != CS_Wipeout) {
        reset = reset && mTargetID < 0;
    }
    return reset;
}

// Scores an AI path for this rider: 0 when it can't or shouldn't take it, -1 when it is too far away, 100 for
// the path of the rider it is angry with, otherwise a weighted sum of how close, how empty and how suitable it is.
float cComputer::scorePath(cAIPath* path)
{
    float scores[7];
    cAI* ai = SSXApp->getGame()->getAI();
    int pathSpeed;
    int speedRule;
    int speedLimit;
    bool isEasy;
    bool isMedium;
    bool isHard;
    bool isShortcut;
    decodePathAttributes(path->PathAttributes, pathSpeed, speedRule, speedLimit, isEasy, isMedium, isHard, isShortcut);
    float difficulty = calculateDifficultyScore(isEasy, isMedium, isHard);
    if (difficulty <= 0.0f) {
        return 0.0f;
    }
    if (!mShouldTakeShortcuts && isShortcut) {
        return 0.0f;
    }
    float speed = cps2kph(~Velocity);
    if (speedRule == 0) {
        if (SpeedLimitConvert(speedLimit) < speed) {
            return 0.0f;
        }
    } else if (speedRule == 3) {
        if (speed < SpeedLimitConvert(speedLimit)) {
            return 0.0f;
        }
    }
    float velocity = ~Velocity;
    float totalWeight = 22.0f;
    float aheadTime = calculateAheadDist(true) / velocity;
    t4Vector ahead = Orientation.P + aheadTime * Velocity;
    t4Vector point;
    float dist;
    path->intersectPath(ahead, point, dist, true);
    float falloff = 100.0f / ((25.0f * 100.0f) * (25.0f * 100.0f));
    float distScore = 100.0f - dist * dist * falloff;
    if (distScore < 0.0f) {
        distScore = 0.0f;
    }
    if (dist > 50.0f * 100.0f) {
        return -1.0f;
    }
    scores[0] = distScore * (5.0f / totalWeight);
    if (PissedOff && ai->getRider(PissedAIIndex)->getAIPath() == path) {
        return 100.0f;
    }
    float zero = 0.0f;
    scores[1] = zero; // the path speed term, which has no weight
    float weight = 1.0f / totalWeight;
    scores[2] = speedRule * (weight * (1.0f / 3.0f));
    int numRiders = ai->aiRidersOnPath(path) - (path == getAIPath());
    float emptyScore;
    if (numRiders < 1) {
        emptyScore = 100.0f;
    } else if (numRiders == 1) {
        emptyScore = 25.0f;
    } else {
        emptyScore = zero;
    }
    weight = 5.0f / totalWeight;
    scores[3] = emptyScore * weight;
    weight = difficulty / totalWeight;
    scores[4] = weight;
    weight = 5.0f / totalWeight;
    if (mShouldTakeShortcuts && isShortcut) {
        scores[5] = weight * 100.0f;
    } else {
        scores[5] = 0.0f;
    }
    weight = 2.0f / totalWeight;
    if (mShouldBeRandom) {
        scores[6] = static_cast<float>(_AIrand() % 100) * weight;
    } else {
        scores[6] = 0.0f;
    }
    float total = 0.0f;
    for (int i = 0; i < 7; i++) {
        total += scores[i];
    }
    return total;
}

// 0 if the flags don't suit the path difficulty; otherwise 33.3 for each flag that's clear, plus one.
float cComputer::calculateDifficultyScore(bool first, bool second, bool third)
{
    if (mPathDifficulty == 0) {
        if (!first) {
            return 0.0f;
        }
    } else if (mPathDifficulty == 1) {
        if (!second) {
            return 0.0f;
        }
    } else if (mPathDifficulty == 2) {
        if (!third) {
            return 0.0f;
        }
    } else if ((first == second) != third) {
        return 0.0f;
    }
    int score = 4;
    if (first) {
        score--;
    }
    if (second) {
        score--;
    }
    if (third) {
        score--;
    }
    return score * 33.3f;
}

// The rider's opponent slot that holds a human, or -1.
int cComputer::myOpponentIndex()
{
    for (int i = 0; i < PORT_MAX_RIDERS; i++) {
        if (Opponents[i].IsValid && Opponents[i].IsHuman) {
            return i;
        }
    }
    return -1;
}

bool cComputer::isFarBehind()
{
    cRider* rival = getRival();
    if (rival != 0 && rival->getDistanceLeft() - DistanceLeft < LoCheckOffset) {
        return true;
    }
    return false;
}

bool cComputer::isFarAhead()
{
    cRider* rival = getRival();
    if (rival != 0 && rival->getDistanceLeft() - DistanceLeft > HiCheckOffset) {
        return true;
    }
    return false;
}

// Whether the rider is angry at the given AI.
bool cComputer::checkForAttack(int aiIndex)
{
    if (SSXApp->NoContact) { // ONLINE
        return false;
    }
    return PissedOff && PissedAIIndex == aiIndex;
}

// When a nearby human rider is punching, decides (now and then) whether to block, and keeps that answer for
// two seconds.
bool cComputer::checkForBlock()
{
    if (SSXApp->NoContact) { // ONLINE
        return false;
    }
    if (mBlockTimer < 0.0f) {
        mBlockTimer = 0.0f;
        return false;
    }
    if (mBlockTimer > 0.0f) {
        mBlockTimer -= 1.0f / 60.0f;
        return mShouldIBlock;
    }
    if (!tickFrame60() || AITick() % 6 != 0) {
        return false;
    }
    cAI* ai = SSXApp->getGame()->getAI();
    for (int i = 0; i < ai->getNumRiders(); i++) {
        if (i != getAIIndex()) {
            if (ai->getRider(i)->isHuman() && Opponents[i].XYDist < 200.0f &&
                ai->getRider(i)->isPunching()) {
                mShouldIBlock = _AIrand() % 100 < 25.0f;
                mBlockTimer = 2.0f;
                return mShouldIBlock;
            }
        }
    }
    return false;
}

// Every sixth tick, looks for a rider beside this one that it is angry enough to punch.
bool cComputer::checkForPunching(bool& right)
{
    if (SSXApp->NoContact) { // ONLINE
        return false;
    }
    const bool knockdown = SSXApp->Knockdown; // ONLINE: about it, as in SSX (2000)
    if (knockdown && (!tickFrame60() || (AITick() + getAIIndex() * 7) % 24 != 0 || _AIrand() % 100 >= 60)) {
        return false;
    }
    if (tickFrame60() && (knockdown || AITick() % 6 == 0)) {
        cAI* ai = SSXApp->getGame()->getAI();
        for (int i = 0; i < ai->getNumRiders(); i++) {
            if (i != getAIIndex() && Opponents[i].XYDist < 200.0f) {
                float heading = EA::Math::fATan2(getFront().y, getFront().x);
                float angle = minradian(heading - Opponents[i].Theta);
                float side = EA::Math::fAbs(angle);
                if (side > deg2rad(30.0f) && side < deg2rad(150.0f)) {
                    bool isAngry = cBEAggressionInterface::getThis()->getAggression(getAIIndex(), i) >= kAGG_HARD;
                    if (knockdown) { // ONLINE: anybody who still stands
                        const cRider* other = ai->getRider(i);
                        isAngry = Opponents[i].IsValid && other->getMotionState() != MS_Wipeout && !other->isPastFinishLine();
                    }
                    if (isAngry && LastPunchTick + (knockdown ? 40 : 120) < AITick()) {
                        right = angle > 0.0f;
                        LastPunchTick = AITick();
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

cRider* cComputer::getRival()
{
    int index = myOpponentIndex();
    if (index < 0) {
        return 0;
    }
    return SSXApp->getGame()->getAI()->getRider(index);
}

// The rubber-band speed factor: above 1 when the rival is far ahead, below 1 when far behind. Which side
// applies depends on the glue strength level (levels 2 and 3 catch up, 1 and 3 wait).
float cComputer::setupWarp()
{
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    cRider* rival = getRival();
    if (SSXApp->Knockdown && rival != 0) { // ONLINE: stays among the players, as there is nobody to knock down elsewhere
        const float near = 1000.0f, far = 6000.0f;
        const float ahead = rival->getDistanceLeft() - DistanceLeft;
        return 1.0f + 0.35f * bracket(0.0f, (-ahead - near) / far, 1.0f) - 0.2f * bracket(0.0f, (ahead - near) / far, 1.0f);
    }
    if (rival == 0 || mGlueStrengthLevel == AI_GLUE_NONE || race->getGamePath() == kGAMEPATH_MULTIPLAYER
        || DistanceLeft < 50000.0f) {
        return 1.0f;
    }
    float lead = rival->getDistanceLeft() - DistanceLeft;
    float warp;
    if (lead < LoCheckOffset && (mGlueStrengthLevel == AI_GLUE_SPEEDUP || mGlueStrengthLevel == AI_GLUE_ALL)) {
        warp = ((lead - LoCheckOffset) / LoCheckOffset + 1.0f) * 1.1f;
    } else if (lead > HiCheckOffset && (mGlueStrengthLevel == AI_GLUE_SLOWDOWN || mGlueStrengthLevel == AI_GLUE_ALL)) {
        warp = 1.0f / ((lead - HiCheckOffset) / HiCheckOffset + 1.0f);
        warp *= 1.0f / 1.1f;
    } else {
        warp = 1.0f;
    }
    return warp;
}

// .data at this point of the file in retail (the linked build takes it from the asm piece).
// The cruise logic setCruiseLogic picks by id.
tCruiseLogic cComputer::mCruiseLogic[] = {
    &cComputer::jumpSetupCruise, &cComputer::followPathCruise, &cComputer::avoidTargetCruise, &cComputer::attackTargetCruise,
};

} // namespace ssx::online::ssx3::game
