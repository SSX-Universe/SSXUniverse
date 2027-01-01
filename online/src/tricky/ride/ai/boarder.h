// Copied from SSX Tricky's decomp (ai/boarder.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_BOARDER_H
#define RIDE_AI_BOARDER_H

#include "riding.h"
#include "ai/boarderanim.h"
#include "ai/boarderstate.h"
#include "ai/riderscore.h"
#include "intersect/inthint.h"
#include "intersect/worldboarder.h"
#include "path/pathsys.h"
#include "outside.h"
#include "ai/boardermodel.h"
#include "ai/boardercache.h"
#include "util/surfprop.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).
// No #pragma interface: the units that include this header have copies of its inline functions and type names.

class cBoarderHandler;
class cBxCamera;
union tControlCmd;
struct tCollideInfo;

// Descriptive name: how far above the path a rider is put back, in centimetres.
static const float kResetHeight = 101.46069f;

// Descriptive name: the corners of the board in the world: two at the tip, two at the tail.
struct tBoardCorners {
    /* 0x00 */ t4Vector Rows[4];
};

// Descriptive names: a place and a velocity, or how fast the two change.
struct tFlight {
    tFlight() {}
    tFlight(const t4Vector& place, const t4Vector& velocity) : Place(place), Velocity(velocity) {}
    tFlight operator+(const tFlight& other) const { return tFlight(Place + other.Place, Velocity + other.Velocity); }
    tFlight operator*(float scale) const { return tFlight(Place * scale, Velocity * scale); }
    tFlight operator/(float divisor) const { return tFlight(Place / divisor, Velocity / divisor); }

    /* 0x00 */ t4Vector Place;
    /* 0x10 */ t4Vector Velocity;
};

float airGravity(); // ONLINE: times the game's, where players chose so
bool noBoost(); // ONLINE: nobody can boost, where players chose so

// Descriptive name: the acceleration of the fall, weaker on the way up.
inline t4Vector getGravity(const t4Vector& velocity)
{
    return t4Vector(0.0f, 0.0f, (velocity.Vector.Z > 0.0f ? -850.2414f : -1900.8359f) * airGravity(), 0.0f); // ONLINE
}

// Descriptive name: the drag, in the ground plane only.
inline t4Vector getDrag(const t4Vector& velocity)
{
    return t4Vector(velocity.Vector.X * -0.20002478f, velocity.Vector.Y * -0.20002478f, 0.0f, 0.0f);
}

// What a replay has to keep of a rider: where they are, how they move, what they do and how the race goes. Members still
// called Unknown have their offset in cBoarder, which is 0x10 more than the one in the comment.
class cBoarderState : public cReplayRecordHeader {
public:
    // Descriptive name: the bytes a replay keeps, without the last members.
    enum { kStateSize = 0x450 };

    // Descriptive name: the point a distance ahead of the rider, the way they move.
    t4Vector getAhead(float distance) const { return Position + distance * !Velocity; }
    // Descriptive name.
    int getPlace() const { return RaceRanking; }
    // SSX 3's name (cRider::getVelocity).
    const t4Vector& getVelocity() const { return Velocity; }

    // Descriptive name: The density of the snow that falls around the rider.
    /* 0x008 */ float SnowDensity;
    /* 0x00C */ float BoostPowerBar;
    /* 0x010 */ int NumCheckpoints; // descriptive name: the checkpoints passed in a showoff
    /* 0x014 */ float UberStateSec;
    /* 0x018 */ int NextUberTrick; // descriptive name: which of four uber tricks the display offers
    // Descriptive name: The tick a good reaction was scheduled at, -1 for none.
    /* 0x01C */ int GoodReactionTick;
    // Descriptive name: The tick a bad reaction was scheduled at, -1 for none.
    /* 0x020 */ int BadReactionTick;
    /* 0x024 */ float GoodReactionAmount; // descriptive name: how good the reason was
    /* 0x028 */ int ViewIndex;
    /* 0x02C */ int Unknown3C; // set to 0 when the rider is made; nothing reads it
    /* 0x030 */ tOpponentInfo Slots[kMaxRiders]; // ONLINE: 6 in the game
    /* 0x0F0 */ int CheckID; // the rider whose distance sets this one's speed, -1 for none (SSX 3 name)
    /* 0x0F4 */ float LoCheckOffset; // how far ahead of the rider in CheckID this one should at least be; below 0 is behind
    /* 0x0F8 */ float HiCheckOffset; // and how far at most
    /* 0x0FC */ int PrevRanking; // the RaceRanking the audio was last told
    /* 0x100 */ int RaceRanking;
    // Descriptive name: The laps still to ride, 0 on a course without laps.
    /* 0x104 */ int LapsLeft;
    /* 0x108 */ bool PissedOff; // whether the rider is angry (startAnger)
    // Descriptive name: The tick the anger at another rider last started or was renewed.
    /* 0x10C */ int AngerStartTick;
    /* 0x110 */ int PissedAIIndex; // the slot in use
    /* 0x114 */ tAngerLevel PissedOffType;
    /* 0x118 */ bool HasGivenUpAnger; // descriptive name: the anger has cooled without contact
    /* 0x11C */ float TimeWarp;
    /* 0x120 */ float BoostWarp;
    /* 0x124 */ float SpeedBoostSec;
    /* 0x128 */ float TrickBoostSec; // the seconds left of faster spins (SSX 3 name)
    /* 0x12C */ int HasTrickBoost; // descriptive name: until the rider lands; the hands glow
    // Descriptive name: The rider's position.
    /* 0x130 */ t4Vector Position; // 16-byte aligned: the state starts at 0x10 of the rider, not at 4
    /* 0x140 */ t4Vector Velocity;
    /* 0x150 */ float DigForce; // read by the audio (GetDigForce)
    /* 0x154 */ float ForwardDistance; // descriptive name: drives the steps of a rider without a board
    /* 0x158 */ float WalkTurn; // descriptive name: how far the body is turned from the way ahead
    // Descriptive name: The cell of the course's grid the rider is in.
    /* 0x15C */ int GridCell;
    // Descriptive name: The quaternion that turns the rider, from which the three axes are made.
    /* 0x160 */ tquat Rotation;
    // Descriptive name: The rider's forward axis, the rotation applied to the y axis.
    /* 0x170 */ t4Vector Forward;
    // Descriptive name: The rider's side axis, the rotation applied to the x axis.
    /* 0x180 */ t4Vector Side;
    // Descriptive name: The rider's up axis, the rotation applied to the z axis.
    /* 0x190 */ t4Vector Up;
    // Descriptive name: The angle of the rider's forward direction in the ground plane, in radians.
    /* 0x1A0 */ float Heading;
    /* 0x1A4 */ bool IsRidingFakie;
    /* 0x1A8 */ bool IsGoofyStance;
    /* 0x1AC */ float SnowOffset;
    /* 0x1B0 */ float KneeOffset;
    /* 0x1B4 */ float TerminalVelocity; // the fastest the rider may go now
    /* 0x1B8 */ float LaunchAmount; // descriptive name: the crouch a jump starts from, or the speed out of the gate
    /* 0x1BC */ float ChatterMag; // how far the board chatters (SSX 3's ChatterMag)
    // Descriptive name: The spin's angle, in radians.
    /* 0x1C0 */ float SpinAngle;
    // Descriptive name: The flip's angle, in radians.
    /* 0x1C4 */ float FlipAngle;
    // Descriptive name: How far the rider leans, in radians.
    /* 0x1C8 */ float LeanAngle;
    /* 0x1CC */ eRailslideMode RailslideMode;
    /* 0x1D0 */ float PunchAngle; // descriptive name
    int Quarry = -1; // ONLINE: whom a computer rider goes for in a knockdown
    bool Elsewhere = false, ElsewherePunches = false, ElsewhereWaits = false; // ONLINE: another machine moves them, and says so of them
    bool ElsewhereSpins = false; // ONLINE: the same for a spin, which the board leaves a streamer in
    /* 0x1D4 */ int CurGrab; // descriptive names: the grab, kIS_NoGrab for none
    /* 0x1D8 */ int TweakState; // a tTweakState
    /* 0x1DC */ int GrabHoldTicks; // how long the hand has been on the board
    /* 0x1E0 */ tBoarderValue AirCycle; // descriptive name: the place in the air's cycle animation
    /* 0x1EC */ tBoarderValue Brake;
    /* 0x1F8 */ tBoarderValue Crouch;
    /* 0x204 */ tBoarderValue Lean; // X is scaled by 127 for audio (GetLeanAmount)
    /* 0x210 */ tBoarderValue PrewindSpin;
    /* 0x21C */ tBoarderValue PrewindFlip;
    /* 0x228 */ tBoarderValue GateRock;
    /* 0x234 */ tBoarderValue LeanOffset; // descriptive name: how far the lean moves the board aside
    /* 0x240 */ tBoarderValue BoostPulse; // descriptive names: rises when the boost starts, and falls again;
    /* 0x24C */ tBoarderValue BoostPulseHold; // how long it stays up. Nothing reads them
    /* 0x258 */ tBoarderValue AnimLean;
    /* 0x264 */ float AirAdjTargetLR; // what AirAdjRotLR goes to
    /* 0x268 */ float AirAdjTargetFB; // what AirAdjRotFB goes to
    /* 0x26C */ float AirAdjRotLR;
    /* 0x270 */ float AirAdjRotFB;
    /* 0x274 */ tBoarderValue RailBoardTolScale; // SSX 3's name: 1 catches a rail from the furthest
    /* 0x280 */ int SurfaceType; // the rider's surface type (cBXAudio::Surface)
    /* 0x284 */ float PowderDepth1G;
    /* 0x288 */ float PowderDepth3G;
    /* 0x28C */ int SurfaceChanged; // descriptive name: 0x80000001 once SurfaceType has changed; nothing reads it
    /* 0x290 */ t4Vector GroundNormal;
    /* 0x2A0 */ t4Vector DownHill; // SSX 3's name
    /* 0x2B0 */ t4Vector DampGroundNormal;
    /* 0x2C0 */ t4Vector SurfacePos;
    // Descriptive name: The hit type the line under the board returned last.
    /* 0x2D0 */ eHitType HitType;
    /* 0x2D4 */ float NormalDivergence;
    /* 0x2E0 */ t4Vector LastImpactNormal;
    /* 0x2F0 */ float AirBounceyFactor;
    /* 0x2F4 */ int IsResetFree; // descriptive name: the next reset costs no boost
    /* 0x2F8 */ float RideHeight; // how high the rider is over the surface now
    /* 0x2FC */ float GroundAmount; // descriptive name: slowly goes to 1 on the ground and to 0 off it
    /* 0x300 */ int WipeoutSurfaceType; // descriptive name: the surface the wipeout began on
    /* 0x310 */ t4Vector SlipDir; // the way ahead along the ground
    /* 0x320 */ t4Vector DigDir;
    /* 0x330 */ float PrevPathParam;
    /* 0x334 */ float PathParam;
    /* 0x338 */ float PathDistXY; // how far the rider is from the AI path
    /* 0x340 */ t4Vector PathPos; // the nearest point on the AI path
    /* 0x350 */ t4Vector IntersectPos;
    /* 0x360 */ float PathHeading; // the direction from PathPos to IntersectPos
    /* 0x364 */ float DistanceLeft;
    /* 0x368 */ float MinDistanceLeft; // the lowest DistanceLeft so far
    /* 0x36C */ float LapDistanceLeft; // descriptive name: the distance left at the lap's line
    /* 0x370 */ float TotalPathDistance;
    // Descriptive name: The path event types the rider was in on the frame before, one bit each.
    /* 0x374 */ int PrevEventMask;
    // Descriptive name: The path event types the rider is in, one bit each, filled by getEventsInRange.
    /* 0x378 */ int EventMask;
    /* 0x380 */ tPathIntersectInfo AIPathIntersect; // on the AI path
    /* 0x3A0 */ tPathIntersectInfo TrackPathIntersect; // on the event path
    /* 0x3C0 */ t3Matrix FootRotation0; // descriptive names: how the feet stand on the board
    /* 0x3E4 */ t3Matrix FootRotation1;
    // Descriptive name: The race time at the finish in hundredths of a second, negative until the rider has finished.
    /* 0x408 */ int FinishTime;
    /* 0x40C */ tRiderDriver Driver; // who steers the rider
    // Descriptive name: The kind of board the rider has, from the roster entry.
    /* 0x410 */ tBoardKind BoardKind;
    // Descriptive name.
    tBoardKind getBoardKind() const { return BoardKind; }
    /* 0x414 */ eMotionState MotionState;
    /* 0x418 */ eControlState ControlState;
    // Descriptive name: The cell of the course's grid the rider was in before.
    /* 0x41C */ int PrevGridCell;
    /* 0x420 */ tIntHint GroundHint; // descriptive name: the patch the rider was on, for the next test
    /* 0x438 */ float Opacity; // descriptive name
    // Descriptive name: The alpha the black fade over the rider's view is drawn with.
    /* 0x43C */ float FadeAlpha;
    /* 0x440 */ t3Vector StartPos; // descriptive name
    /* 0x44C */ char Unknown45C[4]; // nothing uses it
    /* 0x450 */ int AIIndex;
    // Descriptive name: The rider's entry in the race's roster.
    /* 0x454 */ tRosterEntry* Entry;
};

// Descriptive names: what the boost bar must hold for its second and its third colour, which boost harder.
static const float kBoostLevelMedium = 0.33362994f;
static const float kBoostLevelHigh = 0.66599226f;

// A rider on the course, a player's or the computer's (SSX 3's cRider).
class cBoarder : public cBoarderCache, public cBoarderState {
public:
    cBoarder();
    virtual ~cBoarder();
    virtual void update();
    virtual void initAlways();
    // Descriptive name.
    void clearFinishTime() { FinishTime = 0; }
    bool isPastFinishLine() { return FinishTime >= 0; }
    // Descriptive name: the finish time in hundredths of a second, below 0 until then.
    int getFinishTime() { return FinishTime; }
    // Descriptive name: whether the rider is in another grid cell than on the tick before.
    bool hasChangedGridCell() { return PrevGridCell != GridCell; }
    // Descriptive name: keeps the rider's grid cell as the one of the tick before.
    void savePrevGridCell() { PrevGridCell = GridCell; }
    // Descriptive name: forgets the grid cell of the tick before.
    void clearPrevGridCell() { PrevGridCell = -1; }
    virtual void getControlCmd(tControlCmd*) {}
    int getDriver() { return Driver; }
    // Descriptive name: getBoardKind as a number. Nothing calls it.
    int getBoardNumber() { return BoardKind; }
    int getMotionState() { return MotionState; }
    bool isPunching(); // ONLINE: what shows of it, for riders who are elsewhere too
    eControlState getControlState() { return ControlState; }
    virtual void flagEventPathEvent(tPathEventNode* event);
    // Descriptive name: shakes the player's pad when the rider hits a surface, by the speed into it.
    virtual void rumbleOnHit(const t4Vector& position, const t4Vector& velocity, const t4Vector& normal);
    // Descriptive name: shakes the player's pad by an amount.
    virtual void rumble(float amount);
    // Descriptive name: how skilled the rider is, 1 being the most.
    virtual float getSkill() { return 1.0f; }
    void setViewIndex(int index) { ViewIndex = index; }
    int getViewIndex() { return ViewIndex; }
    // Descriptive name: the direction of a vector with half as much again of its height. Nothing calls it.
    t4Vector getRaisedDirection(const t4Vector& vector)
    {
        return !(vector + t4Vector(0.0f, 0.0f, vector.Vector.Z * 0.5f, 0.0f));
    }
    // Descriptive names: mark a highlight for the replay, and how good it is; only a player does it.
    virtual void beginHighlight(int type) {}
    virtual void setTrickScore(float score) {}
    virtual void setWipeoutScore(float score) {}
    virtual void func_00122D78() {}
    virtual void endHighlight() {}
    virtual void clearHighlights() {}
    virtual void func_00122D60() {}
    // Descriptive name: whether the board's sounds are silent.
    int getBoardSoundsMuted() { return BoardSoundsMuted; }
    // Descriptive name: sets the handle of the sound of sliding.
    void setWipeoutSlideHandle(int handle) { mWipeoutSlideHandle = handle; }
    // Descriptive name: the handle of the sound of sliding.
    int getWipeoutSlideHandle() { return mWipeoutSlideHandle; }
    // Descriptive name: sets the volume of the sound of sliding.
    void setWipeoutSlideVol(int volume) { WipeoutSlideVol = volume; }
    // Descriptive name: the volume of the sound of sliding.
    int getWipeoutSlideVol() { return WipeoutSlideVol; }
    // Descriptive name: the value between two others, by an amount out of 255.
    float mixByte(float from, float to, unsigned char amount) { return from + amount * (to - from) * (1.0f / 255.0f); }
    // Descriptive name: whether a rider can land on a surface.
    bool isLandableSurface(int type) { return type != 6 && type != eST_Rock_WipeOut; }
    // Descriptive name: the change of a rider in the air. Drag on the horizontal velocity, and a weaker gravity while rising
    // (what SSX 3's cAirPredictor::simOneTick does in one step). In line four times in predictFlight.
    void getFlightChange(const tFlight& flight, tFlight& change)
    {
        t4Vector gravity = getGravity(flight.Velocity);
        t4Vector drag = getDrag(flight.Velocity);
        change.Place = flight.Velocity;
        change.Velocity = gravity + drag;
    }
    // Descriptive name: moves the rider's animations on by a frame.
    void updateAnimation();
    // Descriptive name: ends the rider's finished animations.
    void expireAnimation();
    void updateSkeleton();
    void updateCollideInfo();
    // Descriptive name: starts the sounds of the world near each view, once for all riders.
    void updateWorldSounds();
    void checkOpponentCollisions();
    // Descriptive name: moves the board to the side the rider leans to, and follows the ground's normal.
    void updateLeanOffset();
    // Descriptive name: puts the rider back on their path, near the others when far behind.
    void resetToPath(float height);
    // Descriptive name: the turn that makes the rider stand on the predicted landing and look along their way.
    void getAirTurn(t4Vector& axis, float& angle);
    bool doOpponentCollision(cBoarder* other, tOpponentInfo* slot, const t4Vector& direction, float impulse);
    void doBump(const t4Vector& normal, int isObject);
    void turnFromCollision(const t4Vector& normal);
    void checkObjectCollisions();
    void doObjectCollision(struct tInstanceRecord* inst, const tCollideInfo& hit, const struct tIntersectInfo& info,
                       float depth);
    void checkRailBoardCollisions();
    // Descriptive name: pushes the rider's spheres out of the terrain, and whether they hit it.
    bool checkTerrainCollision();
    void reactToCollision(const tCollideInfo& hit, const t4Vector& normal, float speed);
    // Descriptive name: adds how far a hit's normal turned from the last one, and keeps it.
    void addNormalDivergence(const t4Vector& vector);
    // Descriptive name: flies a place and a velocity on for a time, as a rider in the air.
    void predictFlight(float time, t4Vector& position, t4Vector& velocity, int fine);
    void moveFromCollision(const t4Vector& offset);
    // Descriptive name: finds the surface under the board, with its type and normal.
    bool updateGround(); // whether there is ground under the board
    void setupLean(float lean);
    // Descriptive name: updates how far the grab is tweaked.
    bool updateTweak(bool isTweaking, int grab);
    void setupRailBalance(float lean);
    void setupCrouchBrake(float crouch, float brake);
    // Descriptive name: moves the crouch towards a value, unless the rider brakes.
    void moveCrouch(float crouch);
    // Descriptive name: moves the brake towards a value, unless the rider crouches; mirrors it when the lean changes
    // side.
    void moveBrake(float brake);
    // Descriptive name: starts the spin that was wound up, as the rider jumps.
    void leavePrewind();
    // Descriptive name: plays the animation for the flip or spin that's being wound up.
    void playPrewindAnim();
    // Descriptive name: plays the jump animation, by the stance on a rail.
    void playJumpAnim();
    // Descriptive name: plays the punch that fits the direction (x, y).
    void playPunchAnim(float x, float y);
    // Descriptive name: plays the wobble of the arms after a landing.
    void playLandBobble();
    // Descriptive name: plays the bad reaction animation once its time has come.
    void playBadReaction();
    // Descriptive name: plays the good reaction animation once its time has come.
    void playGoodReaction();
    // Descriptive name: puts the rider in the air: with the spin of a jump, or in a natural air.
    void leaveGround();
    void applyJumpPop(float minimum);
    // Descriptive name: turns the rider to the direction of the start.
    void resetOrientation();
    void rotateOrientation(const t4Vector& axis, float angle);
    void updateOrientationImplicit();
    // Descriptive name: places the board and turns it to the ground; the amount isn't used.
    void poseBoard(float amount);
    // Descriptive name: whether the rider lands on their feet; gives the board's angles off the direction and the
    // surface.
    bool checkLanding(const t4Vector& normal, float& angle, float& turn);
    // Descriptive name: ends a slide on a rail and turns the rider the way they left it.
    void endRailslide();
    // Descriptive name: lets a rider who waits at the gate start.
    void launchFromGate();
    // Descriptive name: puts the rider in the state that waits for the start.
    void waitAtGate(int countdown);
    void setControlState(eControlState state);
    // Descriptive name: gives the rider a number and a roster entry.
    void setEntry(int index, tRosterEntry* entry);
    float getTotalPathDistance();
    // Descriptive name: whether the rider has done six uber tricks, after which the boost never ends.
    bool hasAllUberTricks();
    // Descriptive name: turns the board's sounds off for a wipeout, or on again.
    void setBoardSoundsMuted(int isMuted);
    // Descriptive name: the steps left until the board's sounds are at their full volume; takes one off.
    int takeBoardSoundStep();
    // Descriptive name: gives the rider a speed boost for a time, unless it lasts longer already.
    void extendSpeedBoost(float seconds);
    // Descriptive name: gives the rider faster spins for a time, unless they last longer already.
    void extendTrickBoost(float seconds);
    // Descriptive name: sets the event path and the AI path the rider follows and forgets the place on them.
    void setPaths(cEventPath* trackPath, cAIPath* aiPath);
    // Descriptive name: asks for the good reaction animation, or calls it off.
    void scheduleGoodReaction(int isWanted, float amount);
    void doFinishEvent();
    void flagEventPathCheckpoint(int bonusSeconds);
    void flagEventCheckpointTime(int bonusSeconds); // ONLINE: a showoff's, once it is known that this one was the first
    // Descriptive name: works out which cell of the course's grid the rider is in.
    void updateGridCell();
    void setupBoostWarp(bool isHeld, bool isPressed);
    // Descriptive name: how far the rider is ahead of the next one, or behind the first, in hundredths of a second.
    int getLead();
    // Descriptive name: whether the rider's time is good enough for the course's table of bests.
    bool isRecord();
    // Descriptive name: asks for the bad reaction animation, or calls it off.
    void scheduleBadReaction(int isWanted);
    // Descriptive name: forgets the rider's sprays, trails and streamers.
    void resetEffects();
    void setMotionState(int state);
    // Descriptive name: makes the banks the model is loaded into, smaller ones if asked.
    void createModelBanks(int isSmall);
    // Descriptive name: counts a wipeout for the rider's score.
    void recordWipeout();
    // Descriptive name: counts a rider this one knocked down and fills the boost bar.
    void awardKnockdown(const cBoarder* of);
    // Descriptive name: stops the rider's animation and takes them out of the race at its end.
    void stopRider();
    // Descriptive name: puts the rider back at the gate to wait for the lesson.
    void putAtLessonGate();
    // Descriptive name: fills the boost bar by an amount, in a showoff only.
    void addShowoffBoost(float power);
    void flagEventAddPoints(int points);
    // Descriptive name: the camera of the rider's view, or none without a view.
    cBxCamera* getViewCamera();
    void putAt(const t4Vector& position, const t4Vector& velocity, int isStill, float heading, float height);
    // Descriptive name: whether the rider has finished and stood behind the line for four seconds.
    int hasFinishedWaiting();
    // Descriptive name: whether the rider is past the finish and through with the reaction to it.
    int hasReacted();
    // Descriptive name: whether a grab is held, or an uber trick is half done.
    bool isHoldingTrick();
    void updateTimeWarp(float warp);
    void flagEventBoostPowerUp(float power);
    // Descriptive name: puts the rider in place at the start gate.
    void putAtGate(int countdown);
    void flagEventTrickMultiplier(float multiplier);
    // Descriptive name: gives the rider more time in a showoff, with its sound.
    void flagEventTimeBonus(float seconds);
    bool func_0011CAC0();
    // Descriptive name: picks one of the rider's first four grabs at random.
    int chooseBasicGrab();
    // Descriptive name: picks one of the rider's fifteen grabs at random.
    int chooseRandomGrab();
    float getMass();
    float getStartGateHorizOffset();
    float getStartGateKneeOffset();
    // Descriptive name: the finish time, or the race clock so far, in hundredths of a second.
    int getRaceTime();
    // Descriptive name: another rider bumped this one: counts it and raises the anger at a player by 9.
    void flagEventBump(cBoarder* other);
    // Descriptive name: another rider hit this one hard: counts it and raises the anger at a player by 15.
    void flagEventHardBump(cBoarder* other);
    // Descriptive name: another rider knocked this one down: counts it and raises the anger at a player by 30.
    void flagEventKnockdown(cBoarder* other);
    // Descriptive name: makes the rider go after another one, from a player who has bumped them too often.
    void startAnger(cBoarder* other);
    // Descriptive name: lowers the anger at the rider this one goes after, by what has happened (a tAngerCooling).
    void coolAnger(int reason);
    // Descriptive name: ends going after another rider when it has lasted six seconds without contact.
    void updateAnger();
    float getDistanceLeft();
    // Descriptive name: works out anew how the rider feels about another one from their contacts in the race.
    void updateRelation(cBoarder* other);
    // Descriptive name: picks the animation of the hair, by the speed and the direction.
    void updateHairAnim();
    void flagEventWipeout(const tCollideInfo& wipeOut);
    // Descriptive name: the rider's finish time, or before the finish an estimate from the distance done (near
    // estimateFinishTick of SSX 3).
    int estimateFinishTime();
    // Descriptive name: drops the model, and the animations if asked.
    void dropModel(int dropAnimations);
    // Descriptive name: starts to put the rider back at a distance of the course.
    void startReset(float ahead, float height);
    // Descriptive name: sends the rider into the reset control and the static motion, with the three values the reset
    // uses.
    void startReset(float ahead, float height, int unknown14);
    void updateAIPath();
    void updateTrackPath();
    void checkTrackPathSwitch(int leave);
    // Descriptive name: takes the reset path nearest to a point ahead of the rider.
    void chooseResetPath(float ahead);
    // Descriptive name: puts the rider in place by a start position.
    void putAtStart(const t4Matrix& start);
    void checkAIPathSwitch(int leave);
    // Descriptive name: puts the rider in place on the AI path, at a height above the ground and in the path's
    // direction.
    void putAtPath(float height, int avoid);
    // Descriptive name: puts the rider on the path where this distance is left to go.
    void putAtDistance(float distanceLeft, float height, int avoid);
    // Descriptive name: puts the rider on the path this far behind another rider.
    void putNearRider(float behind, float height, int index);
    void updateBoost();
    // Descriptive name: empties the rider's animations.
    void initAnimation();
    /* 0x000 */ // vtable pointer (cBoarderCache's)
    /* 0x010 */ // cBoarderState (0x460 bytes; 16-byte aligned)
    /* 0x470 */ cBoarderSphereTree SphereTree; // SSX 3's name
    /* 0x6E0 */ t4vect BoxCorners[2]; // descriptive name: the corners of BroadPhaseBox
    // Descriptive names: what the sounds of what ride last started with.
    /* 0x788 */ int SoundMotionState; // a MotionState
    /* 0x78C */ int Unknown78C; // also the motion state; nothing reads it
    /* 0x790 */ int GlideSurface;
    /* 0x794 */ int CarveSurface;
    /* 0x798 */ float LastLandSpeed; // the landing and wipeout sounds take their volume from it
    // Descriptive name: The rider's model: its skeletons, its parts and their meshes.
    /* 0x79C */ cBoarderModel Model;
    /* 0x46C0 */ cBoarderAnim RiderAnim;
    // Descriptive name: The matrix that places the board in the world.
    /* 0x4A60 */ t4Matrix BoardMatrix;
    // Descriptive name: The matrix that places the rider in the world.
    /* 0x4AA0 */ t4Matrix RiderMatrix;
    // Descriptive name: The bone matrices the sphere tree uses until the model has its own, all set to the identity.
    /* 0x4AE0 */ t4Matrix DefaultBones[50];
    /* 0x5760 */ tBoardCorners BoardCorners; // descriptive name
    void updateBoardCorners(); // ONLINE
    /* 0x57A0 */ cEventPath* TrackPath;
    /* 0x57A4 */ cAIPath* AIPath;
    /* 0x57B0 */ cAirPredictor AirPredictor;
    /* 0x5820 */ cRiderMetrix RiderMetrix;
    /* 0x5AE0 */ cBoarderHandler* Handler; // descriptive name: this rider as the whole object
    /* 0x5AE4 */ int BoardSoundsMuted; // descriptive names: no board sounds during a wipeout
    /* 0x5AE8 */ int mWipeoutSlideHandle;
    /* 0x5AEC */ int WipeoutSlideVol; // of the sound with mWipeoutSlideHandle, 0 to 127
    /* 0x5AF0 */ int BoardSoundSteps; // while the board sounds come back
    unsigned int LastCommand = 0; // ONLINE: the command of the last step, and the control state it was for
    int CommandState = 0;
};

// Descriptive name: a value by one of the rider's abilities (0 to 255): least at 0, and range more at 255.
inline float scaleAbility(int ability, float range, float least) { return ability * range * (1.0f / 255.0f) + least; }

// Descriptive name: the mask of one of the rider's bones (tRiderJoint), for an animation that moves only some of them.
#define boneMask(bone) Model.getMask(Model.PartSkeletons[0], bone)
// Descriptive name: the joints above the belly: the chest, the head and both arms.
#define upperBodyMask()                                                                              \
    (boneMask(kRiderJoint_Spine3) | boneMask(kRiderJoint_Head) | boneMask(kRiderJoint_Shoulder1) |   \
     boneMask(kRiderJoint_Elbow1) | boneMask(kRiderJoint_Wrist1) | boneMask(kRiderJoint_Hand1) |     \
     boneMask(kRiderJoint_Shoulder0) | boneMask(kRiderJoint_Elbow0) | boneMask(kRiderJoint_Wrist0) | \
     boneMask(kRiderJoint_Hand0))

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDER_H */
