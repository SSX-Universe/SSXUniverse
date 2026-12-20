// Copied from SSX 3 (the decomp's src/ai/computer.h).
#ifndef AI_COMPUTER_H
#define AI_COMPUTER_H

#include "common.h"
#include "vector.h"
#include "ai/riderhandler.h"
#include "ai/player.h"
#include "replay/replaycache.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The computer rider's state, saved into replays as one block. Size 0x150 on PS2 (0xD0 on PSP). Only the
// members used by decompiled code are declared.
class cComputerState {
public:
    /* 0x000 */ float mDesiredSpeed;
    /* 0x004 */ float mAccuracy;
    /* 0x008 */ float mRiderDifficulty;
    /* 0x00C */ float mTrickDifficulty;
    /* 0x010 */ short mPathDifficulty;
    /* 0x012 */ char Unknown012[0x2];
    /* 0x014 */ bool mShouldTakeShortcuts;
    /* 0x018 */ bool mShouldBeRandom;
    /* 0x01C */ int mGrabID;
    /* 0x020 */ bool mIsSpinTrick;
    /* 0x024 */ bool mIsGonnaMessUp;
    /* 0x028 */ bool mIsNaturalAir;
    /* 0x02C */ bool mToPipe;
    /* 0x030 */ bool mToRail;
    /* 0x034 */ bool mIsUber;
    /* 0x038 */ bool mIsTweak;
    /* 0x03C */ float mHoldToLandTime;
    /* 0x040 */ float mGrabStartTime;
    /* 0x044 */ float mGrabEndTime;
    /* 0x048 */ float mSpinAxis;
    /* 0x04C */ float mFlipAxis;
    /* 0x050 */ int mBoardPressTimer;
    /* 0x060 */ t4Vector mStartJumpPos;
    /* 0x070 */ t4Vector mEndJumpPos;
    /* 0x080 */ int mTargetID;
    /* 0x084 */ int mWanderTime;
    /* 0x088 */ int mBadHeadingTime;
    /* 0x08C */ int GrabHistoryCounter[15];
    /* 0x0C8 */ int UberHistoryCounter[15];
    /* 0x104 */ int TweakHistoryCounter[15];
    /* 0x140 */ float mBlockTimer;
    /* 0x144 */ bool mShouldIBlock;
    /* 0x148 */ short mCruiseLogicID; // PSP 0xC6
    /* 0x14A */ char Unknown14A[0x6];
};

// The difficulty setting. The PS2 values aren't confirmed (the PSP enum has nine levels).
enum eBEDifficultyLevel {
    kDIFF_EASY1 = 0,
};

class cInput;
struct tCruiseCmd;
class cComputer;

// A cruise behaviour: fills in the rest of the cruise command (getCruiseCmd calls it last).
typedef void (cComputer::*tCruiseLogic)(tCruiseCmd& cmd);

// A computer-controlled rider; cComputerState is at 0xDF0. Only the members used by decompiled code are
// declared.
// PORT: built on cPlayer, so that one can stand in for the player in test races (cAI::InitPlayers).
class cComputer : public cPlayer, public cComputerState {
public:
    // Cruise behaviours (PSP names).
    void followPathCruise(tCruiseCmd& cmd);
    void jumpSetupCruise(tCruiseCmd& cmd);
    void avoidTargetCruise(tCruiseCmd& cmd);
    void attackTargetCruise(tCruiseCmd& cmd);
    cComputer(bool isActor);
    cComputer(bool isActor, bool isPlayer);
    // PORT: the command of this 60th of a second and the control state it was made for (getControlCmd).
    tControlCmd mPortCmd;
    int mPortCmdState = -1;
    ~cComputer();
    virtual void getControlCmd(tControlCmd& cmd);
    virtual float scorePath(cAIPath* path); // cRider slot 20 (PSP name)
    void setCruiseLogic(int id)
    {
        cruiseLogic = mCruiseLogic[id];
        mCruiseLogicID = id;
    }
    void reInit();      // see docs/unnamed_symbols.md
    // Unnamed (devvy: calcTilt): how steeply a direction runs along the rider's slope, scaled by the accuracy.
    float calcTilt(const t4Vector* direction);
    bool checkForRail();      // see docs/unnamed_symbols.md
    float calculateDifficultyScore(bool first, bool second, bool third);
    void Init();
    void getCruiseCmd(tCruiseCmd& cmd);
    void setIndividualRiderDifficulty(int level, eBEDifficultyLevel difficulty);
    bool checkForPunching(bool& right);
    bool checkForBlock();
    bool checkForJumpEvent(float& speed, bool& inRange, bool& flag3, bool& flag2, bool& flag1, bool& flag0);
    void initRiderDifficulty();
    void setupRecklessCrouch(tCruiseCmd& cmd);
    void setupCrouch(tCruiseCmd& cmd);
    void updateRiderDifficulty();
    void setAttributeLevels();
    int updateRiderPathDifficulty(int level, int index);
    void resetCounters();
    bool checkForReset();
    bool checkForBoardPress(bool& press);
    bool checkForTargets(bool& attack);
    bool shouldRiderUber();
    bool checkForSpeedZone(float& speed, bool& inZone);
    bool shouldRiderTweak();
    bool shouldRiderGrab();
    bool isAboutToRail(float airTime) const { return mToRail && airTime < 1.0f; }
    // The grab for a jump with this much air time (an uber, a tweak or a plain grab), or -1 for none.
    int chooseGrabMain(float airTime);
    int chooseRandomUberGrab(float airTime);
    int chooseRandomTweakGrab(float airTime);
    int chooseRandomGrab(float airTime);
    bool shouldRiderWipeout();
    void setupPrewindState(bool spin, bool flip, bool toRail, bool toPipe);
    void getWipeoutCmd(tWipeoutCmd& cmd);
    void getPrewindCmd(tPrewindCmd& cmd);
    void getBoardPressCmd(tBoardPressCmd& cmd);
    t4Vector calculateTargetPos();
    // The stick value that turns towards the target.
    float calcTurn(const t4Vector& target);
    void getRailslideCmd(tRailslideCmd& cmd);
    void getSpinCmd(tSpinCmd& cmd);
    void getNaturalAirCmd(tNaturalAirCmd& cmd);
    void getGateCmd(tGateCmd& cmd);
    float setupWarp();
    void setupEndSpin(float airTime);
    bool checkForAttack(int aiIndex);
    int myOpponentIndex();
    cRider* getRival();
    int getCurrentTarget() { return mTargetID; }    // PSP name
    bool isFarBehind();
    bool isFarAhead();

    static tCruiseLogic mCruiseLogic[];

    /* 0xF44 */ tCruiseLogic cruiseLogic;
};

} // namespace ssx::online::ssx3::game

#endif /* AI_COMPUTER_H */
