// Copied from SSX Tricky's decomp (ai/computer.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_COMPUTER_H
#define RIDE_AI_COMPUTER_H

#include "riding.h"
#include "ai/boarderhandler.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).

// Descriptive names, after the functions of cComputer::mCruiseLogic.
enum tCruiseLogicID {
    kCruise_JumpSetup = 0,
    kCruise_FollowPath = 1,
    kCruise_AvoidTarget = 2,
    kCruise_AttackTarget = 3,
    kNumCruiseLogics = 4
};

// What the replay saves of a computer rider. Most names are SSX 3's.
class cComputerState : public cReplayRecordHeader {
public:
    /* 0x08 */ float mDesiredSpeed;
    /* 0x0C */ float mAccuracy;
    // Descriptive name: The accuracy the difficulty gives, copied to mAccuracy at the start.
    /* 0x10 */ float BaseAccuracy;
    /* 0x14 */ float LeadAccuracy; // descriptive name: the same, while the rider in CheckID is behind
    /* 0x18 */ int mGrabID;
    /* 0x1C */ int mIsSpinTrick;
    /* 0x20 */ int mIsGonnaMessUp; // SSX 3's name: holds the grab too long to land it
    /* 0x24 */ int mIsNaturalAir;
    /* 0x28 */ float mSpinAxis;
    /* 0x2C */ float mFlipAxis;
    /* 0x30 */ int mTargetID;
    /* 0x34 */ int mWanderTime;
    /* 0x38 */ int mBadHeadingTime;
    /* 0x3C */ short mCruiseLogicID; // SSX 3's name, a tCruiseLogicID
};

class cComputer : public cBoarderHandler, public cComputerState {
public:
    typedef void (cComputer::*CruiseLogic)(tControlCmd*);
    cComputer();
    float calcTurn(const t4vect& target);
    void Init();
    virtual void initAlways();
    virtual void getControlCmd(tControlCmd* cmd);
    // Descriptive name: how skilled the rider is, 1 being the most.
    virtual float getSkill();
    void getCruiseCmd(tControlCmd* cmd);
    void getGateCmd(tControlCmd* cmd);
    void getPrewindCmd(tControlCmd* cmd);
    void getJumpCmd(tControlCmd* cmd);
    void getNaturalAirCmd(tControlCmd* cmd);
    void getWipeoutCmd(tControlCmd* cmd);
    void getRailslideCmd(tControlCmd* cmd);
    void getSpinCmd(tControlCmd* cmd);
    // The handlers of mCruiseLogic (SSX 3 names), in ai/cmpturn.
    void followPathCruise(tControlCmd* cmd);
    void jumpSetupCruise(tControlCmd* cmd);
    void attackTargetCruise(tControlCmd* cmd);
    void avoidTargetCruise(tControlCmd* cmd);
    float calcTilt(const t4vect& target);
    int checkForRail();
    bool checkForTargets(int* attack); // whether a rider is near enough to go for (attack is 1) or to avoid (0)
    // The jump or speed zone ahead: the speed to have there, whether the rider has reached it, and the trick for the jump.
    bool checkForJumpEvent(float* speed, int* reached, int* spin, int* flip);
    bool checkForSpeedZone(float* speed, int* reached);
    bool checkForPunching(int* isLeft); // whether there is somebody to hit, and on which side
    bool checkForAttack(int index);
    void setupPrewindState(int spin, int flip);
    int isFarBehind();
    int isFarAhead();
    bool checkForReset();
    float setupWarp();
    void setupCrouch(tControlCmd* cmd);
    void setupRecklessCrouch(tControlCmd* cmd);
    // Descriptive name: every second, picks one of the two accuracies by whether the rider in CheckID is ahead.
    void updateSkill();
    // Descriptive name: sets the rider's two accuracies for the mode, the heat and the difficulty.
    void initSkill();
    void setCruiseLogic(int index);

    static CruiseLogic mCruiseLogic[];

    /* 0x8A0 */ CruiseLogic cruiseLogic;
    // PORT: the last decision, which the updates between two 60ths of a second keep, and for which control it was.
};

// Descriptive name: chooses how the rider steers, by a number of mCruiseLogic.
inline void cComputer::setCruiseLogic(int index)
{
    cruiseLogic = mCruiseLogic[index];
    mCruiseLogicID = index;
}

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_COMPUTER_H */
