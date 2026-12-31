// Copied from SSX (2000)'s decomp (ai/boarder.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_BOARDER_H
#define RIDE1_AI_BOARDER_H

#include "riding.h"
#include "ai/boardercmd.h"
#include "ai/boarderstate.h"
#include "ai/riderscore.h"
#include "ai/trickname.h"
#include "animation/boardermodel.h"
#include "intersect/worldboarder.h"
#include "path/pathsys.h"
#include "util/surfprop.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's. Descriptive file name (the real one isn't known).
// Included by ai/ai.h, after the types that the rider's members need. The rider's type info and inline functions are in
// ai/boarder in the original, so that unit implements this header.

// A rider (what the game's rider list holds). RTTI name "8cBoarder" (type-info function 0x122EB0, vtable
// 0x367640); Tricky's boarder is SSX 3's cRider. Its RTTI bases are cBoarderCache (the vtable pointer at offset
// 0, vtable 0x3676F0, destructor 0x122FF8) and cBoarderState at 0x10 (a cReplayRecordHeader); the members of
// both are listed here as the rider's own for now.
// ONLINE: its first base, cBoarderCache, is for the replay.

// Descriptive name: a row of a matrix by value. Retail has the copy in line.
inline t4Vector getRow(const t4Matrix& matrix, int row)
{
    t4Vector v = matrix.Rows[row];
    return v;
}

// A matrix of the rider at 0x5760, unnamed: his constructor runs one for each of its rows. Size 0x40.
struct tBoardCorners {
    /* 0x00 */ t4Vector Rows[4];
};

class cRiderAnim; // ai/boarderanim.h
class cHairAnim;
class cBoarderHandler; // ai/boarderhandler.h
class cBxCamera;

class cBoarder : public cBoarderState {
public:
    void dropModel();
    void setEntry(int index, class tRosterEntry* entry);
    void stopRider(int arg);
    void updateBoost();
    void putAtPath(float height); // back to the AI path
    // The functions of the units at 0x1100D8-0x115308.
    void addNormalDivergence(const t4Vector& direction);
    void checkOpponentCollisions();
    // One rider pushing against another; true when it knocks this one over.
    int doOpponentCollision(cBoarder* other, tOpponentInfo* slot, const t4Vector& direction, float impulse);
    void doBump(const t4Vector& normal, int flag);
    void checkObjectCollisions();
    void turnFromCollision(const struct tIntersectInfo& info);
    void doObjectCollision(struct tInstanceRecord* inst, const struct tCollideInfo& hit,
                           const struct tIntersectInfo& info,
                       float depth);
    void catchRail();
    int checkTerrainCollision();
    void reactToCollision(const struct tCollideInfo& hit, const t4Vector& normal, float speed);
    void updateCollideInfo();
    void moveFromCollision(const t4Vector& offset);
    void setupLean(float turn);
    void setupRailBalance(float turn);
    void setupCrouchBrake(float first, float second);
    void moveCrouch(float value);
    void moveBrake(float value);
    void releaseJump();
    bool updateTweak(int hold, int trick); // the grab trick held on the pad
    void playPunchAnim(int left, int right);
    void playLeanAnim();
    void playCheer();
    void playLandBobble();
    void updateExtraAnim();
    void leaveGround();
    void applyJumpPop(float value);
    bool updateGround();
    void resetOrientation();
    void updateSkeleton();
    void updateBoardCorners(); // ONLINE
    void poseBoard(t4Matrix& matrix, float); // the float is passed and not read
    bool checkLanding(const t4Vector& normal, float& angle, float& lean);
    void rotateOrientation(const t4Vector& axis, float angle);
    void updateOrientationImplicit(); // not written
    void updateLeanOffset();
    void endRailslide();
    void predictFlight(float time, t4Vector& position, t4Vector& velocity); // moves them on by a time
    void startWipeout(const struct tCollideInfo* frame);
    // Descriptive name: the point a distance ahead of the rider, the way he moves. In line in functions 0x118610 and
    // 0x118830:
    // written in place, they drop to 83.9% and 97.6%.
    t4Vector getAhead(float distance) const { return Position + distance * !Velocity; }

    // Descriptive name: retail forms the address of the counts before it reads one (cTrickTriggerNode), as a
    // function in line that returns them does.
    tRiderResult& getRaceStats() { return *ps2_ptr_cast<tRiderResult*>(&RiderMetrix.SpinDegs); } // descriptive name

    // Descriptive name: the scoring state at 0x8370 (SSX Tricky's member RiderMetrix).
    cRiderMetrix* getScoring() { return &RiderMetrix; }

    // This game's functions.
    void expireAnimation();
    void updateAnimation();
    void storeStance();
    void flagEventBoostPowerUp(float value);
    void putAtGate(int arg);
    void awardKnockdown(const cBoarder* of);
    cBoarder();
    virtual ~cBoarder();
    virtual void update();
    virtual void initAlways(); // the reset
    virtual void getControlCmd(tControlCmd* cmd);
    virtual void flagEventPathEvent(tPathEventNode* event);
    virtual void rumbleOnHit(const t4Vector& position, const t4Vector& a, const t4Vector& b);
    virtual void rumble(float value);
    virtual float getSkill();
    virtual void beginHighlight(); // slot 0x78: no argument
    virtual void setTrickScore(float value);
    virtual void endHighlight(); // slot 0x88: no argument
    virtual void clearHighlights();
    virtual void func_0010DB80(); // empty here and in the classes from it; no known caller
    void getAirTurn(float* first, float* second); // not written
    bool isLandableSurface(int type);
    float mixByte(float from, float to, unsigned char amount);
    void resetToPath(float height);
    void launchFromGate();
    void waitAtGate(int flag);
    void setControlState(int arg);
    int getViewIndex();
    void setViewIndex(int value);
    int getControlState();
    int getMotionState();
    int getBoardNumber();
    int getDriver();
    int getFinishTime();
    void clearFinishTime();
    void clearPrevGridCell();
    void savePrevGridCell();
    bool hasChangedGridCell();
    bool isPastFinishLine();
    float getTotalPathDistance();
    void extendSpeedBoost(float value);
    void extendTrickBoost(float value);
    void setPaths(cEventPath* first, cAIPath* second);
    void doFinishEvent();
    void flagEventCheckpointTime(int amount); // ONLINE: a showoff's, once it is known that this one was the first
    void flagEventPathCheckpoint(int amount);
    void updateGridCell();
    void setupBoostWarp(bool first, bool second);
    int getLead();
    void resetEffects();
    void setMotionState(int arg);
    void recordWipeout();
    void putAtLessonGate();
    void addShowoffBoost(float value);
    void flagEventAddPoints(int points);
    cBxCamera* getViewCamera();
    void putAt(const t4Vector& position, const t4Vector& vector, float value, float arg, int flag);
    int hasFinishedWaiting();
    int hasReacted();
    void updateTimeWarp(float value);
    void flagEventTrickMultiplier(float value);
    void flagEventTimeBonus(float value);
    int chooseBasicGrab();
    int chooseRandomGrab();
    float getMass();
    float getStartGateHorizOffset();
    float getStartGateKneeOffset();
    int getRaceTime();
    float getDistanceLeft();
    t4Vector getRaisedDirection(const t4Vector& vector);
    void updateHairAnim();
    int estimateFinishTime();
    void startReset(float first, float second);
    void updateAIPath();
    void updateTrackPath();
    void checkTrackPathSwitch(int leave);
    void checkAIPathSwitch(int arg);
    void putAtDistance(float first, float second, int third);
    // THIS GAME's layout. The comments are offsets in the rider; the member names are SSX Tricky's. "checked": retail
    // shows the member there (the constructor __8cBoarder, the reset initAlways, pairs of identical code).
    // "unchecked": the place follows from the neighbours only.
    /* 0x000 */ // vtable pointer (cBoarderCache's), checked
    /* 0x010 */ // cBoarderState (0x390 bytes, 16-byte aligned), checked
    /* 0x3A0 */ cBoarderSphereTree SphereTree; // checked
    /* 0x6B8 */ int SoundMotionState; // unchecked. the motion type the sound last started with; descriptive name
    /* 0x6BC */ int Unknown78C; // unchecked. BeginRiderSound sets it to the same; nothing reads it
    /* 0x6C0 */ int GlideSurface; // unchecked. the surface type the sound last started with
    /* 0x6C4 */ int CarveSurface; // unchecked. the same
    /* 0x6C8 */ float LastLandSpeed; // unchecked. the landing and wipeout sounds take their volume from it
    /* 0x6CC */ cBoarderModel Model; // checked; descriptive name
    /* 0x6CF4 */ cRiderAnim* RiderAnim; // checked. the body's player (writeBoarderAnimStates writes it to the replay)
    /* 0x6CF8 */ cHairAnim* HairAnim;  // checked. the hair's; descriptive name
    // PORT: 0x600 each: pointers are wider here (ai/boarder checks the sizes)
    /* 0x6D5C */ alignas(16) char RiderAnimSpace[0x600]; // where initAnimation makes RiderAnim, a cRiderAnimUsual or cRiderAnimAlpine; descriptive name
    /* 0x71C0 */ alignas(16) char HairAnimSpace[0x600]; // and HairAnim, for the three riders who have it; descriptive name
    /* 0x75B0 */ t4Matrix BoardMatrix; // checked (place); descriptive name
    /* 0x75F0 */ t4Matrix RiderMatrix; // unchecked; descriptive name
    /* 0x7630 */ t4Matrix DefaultBones[50]; // checked; descriptive name
    /* 0x82B0 */ tBoardCorners BoardCorners; // unchecked; descriptive name
    /* 0x82F0 */ cEventPath* TrackPath; // checked
    /* 0x82F4 */ cAIPath* AIPath; // checked
    /* 0x8300 */ cAirPredictor AirPredictor; // checked
    /* 0x8370 */ cRiderMetrix RiderMetrix; // checked; the counts of the run are its part from 0x60 (0x83D0)
    /* 0x8584 */ cBoarderHandler* Handler; // checked; descriptive name
    /* 0x8588 */ int BoardSoundsMuted; // unchecked; descriptive name
    /* 0x858C */ int mWipeoutSlideHandle; // unchecked; descriptive name
    // ONLINE: another machine moves them, and says so of them: that they punch, that they have waited behind the finish, and
    // that they spin, which the board leaves a streamer in.
    int Quarry = -1; // ONLINE: whom a computer rider goes for in a knockdown
    bool Elsewhere = false, ElsewherePunches = false, ElsewhereWaits = false, ElsewhereSpins = false;
    unsigned int LastCommand = 0; // ONLINE: the command of the last step, and the control state it was for
    int CommandState = 0;
    bool isPunching(); // ONLINE: what shows of it, for riders who are elsewhere too
};

void initAnimation(cBoarder* rider);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_BOARDER_H */
