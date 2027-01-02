// Copied from SSX 3 (the decomp's src/ai/rider.h).
#ifndef AI_RIDER_H
#define AI_RIDER_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "util/surfprop.h"
#include "common.h"
#include "outside.h"
#include "ai/being.h"
#include "ai/riderstates.h"
#include "path/pathsys.h"
#include "ai/rideranim.h"
#include "vector.h"
#include "eamath.h"
#include "render/irradiance.h"
#include "animation/animmodel.h"
#include "intersect/overlaplist.h"
#include "intersect/intersectinfo.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

class cRiderHandler;

class cAirPredictor;
class cRiderAnim;
class cRiderSphereTree;
class cOverlapList;
class cAIPath;
struct tLightRecord;

// A rider on the mountain (player or AI). Only the members decompiled so far are declared; the PS2 layout is
// much smaller than the PSP build's, so offsets are the PS2 ones.
class cRiderMetrix;
struct tPathCheckpoint;
struct tSSXFrameActor;
class cScriptPlayerEntity;
class cFocusBox;
class cWorldIntersectType;
class cAttachedEmitterFX;
class cBoltOnFXInterface;
class cPlayerShadow;
struct tPathIntersectInfo;
union tControlCmd;

enum eUberState {
    eUS_None = 0,
    eUS_UberCapable = 1,
    eUS_Uber = 2,
    eUS_UberTwo = 3,
    eUS_UberThree = 4,
    eUS_SuperUberCapable = 5,
    eUS_SuperUber = 6,
    eUS_SuperUberTwo = 7,
    eUS_SuperUberThree = 8,
    eUS_SuperUberFour = 9,
    eUS_SuperUberMax = 10,
    eUS_UltraUber = 11,
    eAS_Num = 12
};

// What a rider knows about one other rider (PSP layout with 4-byte bools). Size 0x24.
struct tOpponentInfo {
    /* 0x00 */ bool IsValid;
    /* 0x04 */ bool IsHuman;
    /* 0x08 */ float XYDist;
    /* 0x0C */ float Theta;
    /* 0x10 */ int CollideTick;
    /* 0x14 */ int OverlapTick;
    /* 0x18 */ int PunchTick;
    /* 0x1C */ bool ShouldTaunt;
    /* 0x20 */ int LastTauntTick;
};

// A value that moves toward a target (PSP layout). Size 0xC.
struct cSlider {
    cSlider() // PSP has it out of line
    {
        Terminus = 0.0f;
        Value = 0.0f;
        Rate = 0.0f;
    }
    // Slides towards terminus at rate (PSP cSlider::RateSlide(float, float); inline on the PS2).
    void RateSlide(float terminus, float rate)
    {
        Terminus = terminus;
        Rate = rate;
    }
    // Moves Value one step toward Terminus (PSP cSlider::Update; inline on the PS2).
    void Update() { Value = rateslide(Value, Terminus, Rate); }
    // Puts the slider at value and stops it (PSP cSlider::Set(float); inline on the PS2).
    void Set(float value)
    {
        Terminus = value;
        Value = value;
        Rate = 0.0f;
    }

    /* 0x0 */ float Value;
    /* 0x4 */ float Rate;
    /* 0x8 */ float Terminus;
};

// How a rider is pressing on the board (PSP values).
// From the PSP debug build.
enum eReactionType {
    kREACT_None = 0,
    kREACT_Pos = 1,
    kREACT_UberPos = 2,
    kREACT_EarnComboPos = 3,
    kREACT_Neg = 4,
    kREACT_UberOn = 5,
    kREACT_UberOff = 6,
};

// How the boost bar drains (PSP names; cRider::update's switch matches: 0 keeps it full, 2 uses the leaky
// decay rate). mBoostMode holds one.
enum eBoostMode {
    kBOOST_Unlimited = 0,
    kBOOST_Normal = 1,
    kBOOST_ExtraLeaky = 2,
    kBOOST_Off = 3,
};

// How fast a rider gets up after a wipeout (PSP names; the PS2 picks the slower/faster recover rates the
// same way). mWipeoutRecoveryMode holds one.
enum eWipeoutRecoveryMode {
    kWRM_Slower = 0,
    kWRM_Normal = 1,
    kWRM_Faster = 2,
};

// How a computer rider's rubber band works (PSP names; cComputer::setupWarp slows it when ahead for
// SLOWDOWN/ALL and speeds it up when behind for SPEEDUP/ALL). mGlueStrengthLevel holds one.
enum eGlueStrengthLevel {
    AI_GLUE_NONE = 0,
    AI_GLUE_SLOWDOWN = 1,
    AI_GLUE_SPEEDUP = 2,
    AI_GLUE_ALL = 3,
    AI_GLUE_MaxNum = 4,
};

// The steps of cRider::loadRider (PSP names; the PS2 runs the same steps in the same order, compiling at 5
// before cleaning up at 4). LoadingState holds one.
enum eLoadState {
    RIDER_LOAD_INIT = 0,
    RIDER_PREPARE_FILELIST = 1,
    RIDER_LOAD_FILES = 2,
    RIDER_ADD_TEXTURES = 3,
    RIDER_CLEANUP = 4,
    RIDER_COMPILE = 5,
    RIDER_INIT_AFTER_LOAD = 6,
    RIDER_LOADED = 7,
};

// From the PSP debug build.
enum eAutoReset {
    eAR_None = 0,
    eAR_ResetSurface = 1,
    eAR_Stuck = 2,
    eAR_UberWipeout = 3,
    eAR_Scripted = 4,
};

// From the PSP debug build.
enum eHandplantMode {
    kHM_None = 0,
    kHM_Enter = 1,
    kHM_Balance = 2,
    kHM_TransitionReflect = 3,
    kHM_ExitBalanceThrough = 4,
    kHM_ExitBalanceReflect = 5,
    kHM_ExitBalanceCenter = 6,
    kHM_Num = 7,
};

// From the PSP debug build.
enum eRailslideMode {
    kRSM_None = 0,
    kRSM_Riding = 1,
    kRSM_Fakie = 2,
    kRSM_FS = 3,
    kRSM_BS = 4,
    kRSM_Num = 5,
};

// What a mission script can ask a rider (PSP names).
enum eMissionQuery {
    kMQ_Wipeout = 0,
    kMQ_Reset = 1,
    kMQ_Air = 2,
    kMQ_Ground = 3,
    kMQ_Railslide = 4,
    kMQ_GrabHeld = 5,
    kMQ_TweakHeld = 6,
    kMQ_UberHeld = 7,
    kMQ_TotalPoints = 8,
    kMQ_NosePress = 9,
    kMQ_TailPress = 10,
    kMQ_Boosting = 11,
    kMQ_Stall = 12,
    kMQ_OffAxis = 13,
    kMQ_Inverted = 14,
    kMQ_NumPerfectLanding = 15,
    kMQ_NumLastSecondLanding = 16,
    kMQ_TotalStylePoints = 17,
    kMQ_Punching = 18,
    kMQ_Num = 19,
};

enum ePressMode {
    kPM_None = 0,
    kPM_Nose = 1,
    kPM_Tail = 2,
    kPM_SkiPivot = 3,
    kPM_Num = 4,
};

// The rider's state, cRider's first base. Size 0x6C0 (up to the cBeing base).
void updateAttachedEmitters(void* fx); // see docs/unnamed_symbols.md
void updateBoltOnFX(void* fx); // descriptive name: runs cBoltOnFXInterface::assignCharBolts when an update is pending

class cRiderState {
public:
    // The implicit constructor clears the sliders and invalidates PatchRID and IntersectRIDList. It is
    // synthesized where cRider::cRider first needs it, too late to be inlined there, so that calls it.
    /* 0x000 */ tOpponentInfo Opponents[PORT_MAX_RIDERS]; // 4 in the PSP build
    /* 0x0D8 */ int CheckID;
    /* 0x0DC */ float LoCheckOffset; // PSP 0x84
    /* 0x0E0 */ float HiCheckOffset;
    /* 0x0E4 */ int mGlueStrengthLevel;
    /* 0x0E8 */ int PrevRanking;
    /* 0x0EC */ int RaceRanking;
    /* 0x0F0 */ bool PissedOff; // PSP 0x98
    /* 0x0F4 */ int LastPunchTick;
    /* 0x0F8 */ int PissedAIIndex; // the rider this one is angry with
    /* 0x0FC */ int PissedOffType; // the PSP's eBEAggLevel
    /* 0x100 */ int ShouldCelebrateAtFinish; // PSP name (a bool there; PSP cFinishLineControl::update reads it the same way)
    /* 0x104 */ char Unknown104[0xC];
    /* 0x110 */ tPose Orientation; // P is the rider position (PSP 0xB0)
    /* 0x130 */ tPose BoardOrientation; // PSP 0xD0
    /* 0x150 */ bool UseBoardOrientation;
    /* 0x154 */ char Unknown154[0xC];
    /* 0x160 */ t4Matrix RiderRoot; // PSP 0x100
    /* 0x1A0 */ t4Matrix Transform; // PSP 0x140: rows side, front (getFront), up (getUp), then the position
    /* 0x1E0 */ t4Vector Velocity;
    /* 0x1F0 */ cSlider Lean;     // PSP 0xE14
    /* 0x1FC */ cSlider AnimLean; // PSP 0xE20
    /* 0x208 */ cSlider TiltBwd;  // PSP 0xE2C
    /* 0x214 */ cSlider Brake; // PSP 0xE38
    /* 0x220 */ cSlider Crouch;          // PSP 0xE44
    /* 0x22C */ cSlider RailBalance;     // PSP 0xE50
    /* 0x238 */ cSlider AnimRailBalance; // PSP 0xE5C
    /* 0x244 */ cSlider HandplantBalance; // PSP 0xE68
    /* 0x250 */ cSlider HandplantTilt;     // PSP 0xE74
    /* 0x25C */ cSlider RailBoardTolScale; // PSP 0xE80
    /* 0x268 */ cSlider BoardPressInto;  // PSP 0xE8C
    /* 0x274 */ cSlider BoardPressBal;   // PSP 0xE98
    /* 0x280 */ cSlider BoardPressPivot; // PSP 0xEA4
    /* 0x28C */ cSlider AirAdjRotFB; // PSP 0xEB0
    /* 0x298 */ cSlider AirAdjRotLR;
    /* 0x2A4 */ cSlider PrewindSpin;
    /* 0x2B0 */ cSlider PrewindFlip;
    /* 0x2BC */ cSlider BoardAlign;
    /* 0x2C8 */ cSlider KneeOffset; // PSP 0xEEC
    /* 0x2D4 */ short SurfaceFlags;
    /* 0x2D8 */ bool mWasFlipped; // PSP 0xEFA
    /* 0x2DC */ float SpinAngVel; // PSP 0xEFC
    /* 0x2E0 */ float FlipAngVel; // PSP 0xF00
    /* 0x2E4 */ float TerminalVelocity; // PSP 0xF04
    /* 0x2E8 */ float SpeedBoostSec; // PSP 0xF08
    /* 0x2EC */ float TrickBoostSec; // PSP 0xF0C
    /* 0x2F0 */ float UberStateSec;
    /* 0x2F4 */ eUberState UberState;
    /* 0x2F8 */ float BoostPowerBar; // PSP 0xF18
    /* 0x2FC */ float BoostWarp;
    /* 0x300 */ float TimeWarp; // PSP 0xF20
    /* 0x304 */ int mBoostMode; // eBoostMode
    /* 0x308 */ int mAllowNaturalAir; // PSP names for 0x308-0x314 (a 4-byte bool on the PS2)
    /* 0x30C */ float mMinUltraBoostVelocity;
    /* 0x310 */ float mUltraTightTurningRate;
    /* 0x314 */ float mUltraBoostAccelerationRate;
    /* 0x318 */ float LegIK; // PSP 0xF38
    /* 0x31C */ float ChatterMag; // PSP 0xF3C
    /* 0x320 */ bool IsRidingFakie; // PSP 0xF40
    /* 0x324 */ bool IsGoofyStance; // PSP 0xF41
    /* 0x328 */ int RailslideMode; // eRailslideMode; PSP 0xF44
    /* 0x32C */ int HandplantMode; // eHandplantMode; PSP 0xF48
    /* 0x330 */ ePressMode PressMode; // PSP 0xF4C
    /* 0x334 */ char Unknown334[0xC];
    /* 0x340 */ t4Vector PunchVect; // PSP 0xF50
    /* 0x350 */ float PunchStrength;
    /* 0x354 */ int ReactionEventTick;
    /* 0x358 */ int ReactionEventType; // eReactionType
    /* 0x35C */ float ProximityActionDelay;
    /* 0x360 */ float JumpHeldSec;
    /* 0x364 */ unsigned int mAnimFilter;
    /* 0x368 */ char Unknown368[0x8];
    /* 0x370 */ t4Vector GroundNormal; // PSP 0xF80
    /* 0x380 */ t4Vector LastGroundNormal;
    /* 0x390 */ t4Vector DampGroundNormal;
    /* 0x3A0 */ t4Vector SlipDir; // PSP 0xFB0
    /* 0x3B0 */ t4Vector DigDir; // PSP 0xFC0
    /* 0x3C0 */ t4Vector HalfPipeNormal; // PSP 0xFD0
    /* 0x3D0 */ t4Vector GroundVelocity; // PSP 0xFE0
    /* 0x3E0 */ t4Vector LastImpactNormal; // PSP 0xFF0
    /* 0x3F0 */ float NormalDivergence; // PSP 0x1000
    /* 0x3F4 */ float AirBounceyFactor; // PSP 0x1004
    /* 0x3F8 */ float DigForce; // PSP 0x1008
    /* 0x3FC */ bool InTunnel; // PSP 0x100C
    /* 0x400 */ tBoundBox BoundBox; // cRiderState::BoundBox (PSP 0x1010)
    /* 0x420 */ t4Vector BoundSphere; // PSP 0x1030: centre, radius in w
    /* 0x430 */ tInvalidResourceID PatchRID; // the ground patch under the rider (PSP 0x1040)
    /* 0x434 */ int SectionID; // eBESectionID of that patch (PSP 0x1044)
    /* 0x438 */ eSurfaceType SurfaceType; // PSP 0x1048
    /* 0x43C */ char Unknown43C[0x4];
    /* 0x440 */ t4Vector DownHill; // PSP 0x1050
    /* 0x450 */ int TestSurfaceType; // PSP 0x1060
    /* 0x454 */ float SnowOffset; // PSP 0x1064
    /* 0x458 */ char Unknown458[0x8];
    /* 0x460 */ t4Vector SurfacePos; // PSP 0x1070
    /* 0x470 */ float PostFinishSec; // negative until the rider has finished (PSP 0x1080)
    /* 0x474 */ int StartTick; // PSP 0x1084
    /* 0x478 */ int FinishTick; // PSP 0x1088
    /* 0x47C */ int PenaltyTick; // PSP 0x108C
    /* 0x480 */ bool DidNotFinish;
    /* 0x484 */ int mEndOfTheWorldTimer; // PSP name (same use in getSpinCmd): frames with over 15 s of air left; reset at 31
    /* 0x488 */ char Unknown488[0x8];
    /* 0x490 */ t4Vector PathPos; // PSP 0x10A0; where cResetControl puts the rider back
    /* 0x4A0 */ t4Vector IntersectPos; // PSP 0x10B0
    /* 0x4B0 */ t4Vector AimTargetPos; // PSP 0x10C0; cComputer::calculateTargetPos returns it plus a tenth of (PathPos - Orientation.P)
    /* 0x4C0 */ float PrevPathParam; // PSP 0x10D0; distance along the AI path
    /* 0x4C4 */ float PathParam; // PSP 0x10D4; the computer looks for path events up to 50 past this
    /* 0x4C8 */ float PathDistXY; // PSP 0x10D8
    /* 0x4CC */ float PathHeading; // PSP 0x10DC
    /* 0x4D0 */ float DistanceLeft; // PSP 0x10E0
    /* 0x4D4 */ float MinDistanceLeft; // PSP 0x10E4
    /* 0x4D8 */ float TotalPathDistance;
    /* 0x4DC */ tPathEventNode PathEventsCur[12]; // the track path events checkTrackPathEvents found (count in NumPathEventsCur)
    /* 0x59C */ int NumPathEventsCur; // how many of PathEventsCur are set; 0x59C-0x5A8 are cleared by initAlways
    /* 0x5A0 */ int ConsecutiveAirFrames; // PSP 0x11B0; cleared by updateTerminalVelocity on the ground
    /* 0x5A4 */ float VerticalJump; // PSP 0x11B4
    /* 0x5A8 */ bool DidPop; // PSP 0x11B8
    /* 0x5AC */ bool RidingFlexRail; // PSP 0x11B9
    /* 0x5B0 */ int DangerLevel; // PSP 0x11BC
    /* 0x5B4 */ float VertAngle; // PSP 0x11C0
    /* 0x5B8 */ tInvalidResourceID IntersectRIDList[64]; // PSP 0x11C4
    /* 0x6B8 */ char Unknown6B8[0x8];
};

// cBeing (at 0x6C0) carries the primary vtable; the cScriptObjRider base follows at 0x6D0, with its
// cScriptEntity vtable at 0x6D0 and its cScriptObject one at 0x6E8.
class cRider : public cRiderState, public cBeing, public cScriptObjRider {
public:
    // One leg's skeleton bones (PSP layout and size).
    struct tLegInfo {
        /* 0x00 */ int ThighSkelIndex;
        /* 0x04 */ int CalfSkelIndex;
        /* 0x08 */ int FootSkelIndex;
        /* 0x10 */ tPose BoardRelativePose;
    };

    // PS2 only (no PSP counterpart): one body part's "relative 2nd" look animation (head, torso or legs).
    // loadRider sets both references from the bone poses. Size 0x30.
    struct tRelAnimRef {
        /* 0x00 */ int IsActive;
        /* 0x10 */ t4Vector RefQ;      // used when riding forwards
        /* 0x20 */ t4Vector FakieRefQ; // used when IsRidingFakie
    };

    cRider();
    virtual ~cRider(); // slot 1 of the rider and cScriptObject vtables (0x11B978)
    // Virtual slots 9 to 20 of its vtable (0x459C18): 9 to 15 are cBeing's, 16 to 20 its own. The base
    // versions of 16 to 19 are empty; cPlayer's drive the pad rumble (see docs/unnamed_symbols.md).
    bool isComputer() const; // slot 9 (cBeing); true when Human is false
    // Slot 3 (cBeing): true when the instance is in this rider's IntersectRIDList.
    virtual bool isIntersecting(tInstanceRecord* instance) const;
    virtual void flagEventSpeedBoost(float seconds);          // slot 13
    virtual void flagEventTrickBoost(float seconds);          // slot 14
    virtual void flagEventTrickMultiplier(float multiplier); // slot 15
    // Slots 16-19 (July 17 names).
    virtual void vibrationReset(); // slot 16: empty on cRider; cPlayer stops the pad rumble
    virtual void vibrationBump(float speed);  // a landing or a wipeout hit the ground at this speed
    virtual void vibrationRumble(float amount); // called while getting up, from 2 down to 0
    virtual void vibrationUpdate(); // slot 19: empty on cRider; cPlayer updates the pad rumble
    // Slot 20, the vtable's last (PSP name). Pure: cRider's entry is 0x411530, GCC's __pure_virtual.
    virtual float scorePath(cAIPath* path) = 0;
    virtual cRider* GetAttachedRider(); // slot 6 of its cScriptEntity vtable (0x459B90)
    void updateTestSurface(); // empty on the PS2
    void updateTrackPath();
    void updateAIPath();
    void checkTrackPathSwitch(bool mustSwitch); // PSP name
    void checkAIPathSwitch(bool mustSwitch); // PSP name
    void updateSplit10();
    bool updateFinishTest();
    void initPath(bool unknown);
    void updateBoundBox(t4Vector* box);
    void setVelocity(const t4Vector& velocity) { Velocity = velocity; }
    const t4Vector& getVelocity() const { return Velocity; } // overrides cBeing's (the vtable holds it)
    t4Matrix getRoot() const { return RiderRoot; } // PSP name
    int getLaunchDelaySecs() { return mLaunchDelaySecs; }
    bool isLocal() const { return Local; }
    bool isLocalHuman() const { return Human && Local; } // PSP inline
    float getAudioSpeed_0_to_1() { return AudioSpeed; } // PSP inline
    void setAimTarget(bool unknown); // PSP name: AimTargetPos = IntersectPos
    // PSP inlines.
    bool DoForceBoardVisualFXForNIS() { return mPlayingNIS && !mHiddenNIS && mNISShowBoardVisualFX; }
    bool IsOnGroundInNIS() { return mOnGroundNIS; }
    bool isUberGrabAllowed() { return (UbersAllowed & 1) != 0; }
    bool isFinishedRace() const { return PostFinishSec >= 10.0f; }
    void setDidNotFinish(bool didNotFinish) { DidNotFinish = didNotFinish; }
    bool getDidNotFinish() const { return DidNotFinish; } // PSP name
    void doFinishEvent();
    bool isUberRailAllowed() { return (UbersAllowed & 2) != 0; }
    bool isPipeJump(); // PSP name; always false in this build
    // Unnamed (no PSP counterpart): fills bolts with the rider's bolt-on records (all of a cheat character's,
    // else the equipped ones) and returns how many.
    cAIPath* getAIPath() { return AIPath; }
    float getStartGateKneeOffset();
    float getStartGateHorizOffset();
    int getIdentity() const;
    int getCheatIdentity(); // PSP name (order after getIdentity); const isn't known
    float getGrabAnimSpeedScale() const;
    void updateSplitPaused();
    void updateSplit1();
    void updateSplit2();
    void updateSplit3();
    void updateSplit4();
    void updateAnimSpeeds(); // updates the animation sequence speeds; called first by updateSplit4 (no PSP counterpart found)
    void updateSplit12();
    void updateWind();
    void updateBoost();
    void updateTerminalVelocity();
    void updateSplit8();
    void updateOrientationImplicit();
    void rotateOrientation(const t4Vector& axis, float angle);
    void alignRiderAxis(const t4Vector& axis, const t4Vector& velocity, float blend, float maxAngle);
    bool getRenderFlag() const { return RenderRider; }
    void setRenderFlag(bool render)
    {
        RenderRider = render;
        SafeRenderTick = -1;
    }
    void setSafeRenderTick(int tick) { SafeRenderTick = tick; }
    void doLeanPoseAdjust(tPose& root);
    void doLegIK(tLegInfo& leg, const tPose& target, float blend);
    void updateTimeWarp(float target);
    void updateSplitMiscFX();
    void updateSplit6();
    void updateSplit7();
    void updateSplit9();
    void updateSplit11();
    void updateAnimation(float timeWarp);
    void updateSkeleton();
    bool isGroundNormalValid() const;
    bool isVertZoneApplicable();
    void updateDangerLevel();
    void putAt(const t4Vector& pos, const t4Vector& desFront, float height, tAIAnimID initAnim);
    void putAtDropOffBC(); // PSP name (order: between putAt and putAtStartpoint)
    void cleanupAfterPutAt(bool reset);
    void switchToResetPath();
    void putAtStartpoint(int index, tPathStartType type);
    void updateLegIK();
    float getTotalPathDistance() const;
    int estimateFinishScore();
    int estimateFinishTick();
    float getMass() const;
    bool isInVertZone();
    void initBoost();
    void setBoostMode(int mode)
    {
        mBoostMode = mode;
        initBoost();
    }
    void applyBoost(const t4Vector& boost);
    void transport(const t4Matrix& mat);
    void setUbersAllowed(int allowed);
    int getViewIndex() const { return ViewIndex; }
    void cancelRiderTransitions();
    t4Vector getUp() const { return Transform.getZAxis(); }
    t4Vector getSide() const { return Transform.getXAxis(); }
    t4Vector getRotation() const { return Orientation.Q; }
    const t4Vector& getPosition() { return Orientation.P; } // slot 5 (cBeing); PSP name
    const t4Vector* getPositionPointer() const { return &Orientation.P; } // PSP name
    cRiderHandler* getRiderHandler() { return RiderHandler; }
    cAirPredictor* getAirPredictor() { return AirPredictor; } // PSP name
    t4Vector getFront() const { return Transform.getYAxis(); }
    t4Vector getGroundNormal() const { return GroundNormal; } // PSP inline
    float getHeading(); // the angle of the front vector in the ground plane
    // Where this rider starts the event (its default start point).
    t4Vector getEventStartPos();
    unsigned int getAnimFilter() const { return mAnimFilter; }
    cAnimModel* getAnimModel() { return AnimModel; }
    void setMotionState(eMotionState state);
    eMotionState getMotionState() const;
    bool isChangeFakieGround();
    bool checkForPrewind(bool pressed, bool force);
    bool checkForBoardPress(float amount);
    bool checkForPunch(bool left, bool right);
    eControlState getControlState() const;
    int getMissionInt(eMissionQuery query) const;
    const char* getControlStateName() const;
    void setControlState(eControlState state);
    void applyJumpPop(float scale);
    void verifyRailslideModeDEBUG();
    t4Vector getHipPosition() const;
    t4Vector getHeadPosition() const;
    const char* getMotionStateName() const;
    void getControlCmd(tControlCmd& cmd);
    float getVertDangerAngleMin();
    void updateRiderFX(bool unknown); // PS2 only: forwards to cRiderHandler::updateRiderFX
    void renderMiscFX(); // PS2 only: renders Unknown88C's emitters
    bool isLoaded();
    void loadRider(cAnimModel* model); // ONLINE: the model is given
    void updateOverlapList();
    void updateSplit5();
    void updateFocus();
    void addFocusBox();
    void setAIIndex(int index) { AIIndex = index; }
    void setViewIndex(int index) { ViewIndex = index; }
    void addRiderMetrix();
    cRiderMetrix* getMetrix() { return RiderMetrix; }
    // Inlines whose out-of-line copies sit in the cRider cluster (PSP names unless marked descriptive).
    void setLocal(bool local) { Local = local; }
    float getVerticalJump() { return VerticalJump; }
    bool didPop() { return DidPop; }
    bool isRidingFlexRail() { return RidingFlexRail; }
    float getAudioBraking_0_to_1() const { return AudioBraking; }
    float getAudioEdging_0_to_1() const { return AudioEdging; }
    float getAudioPressure_0_to_1() const { return AudioPressure; }
    tBoundBox* getBoundBox() { return &BoundBox; } // descriptive
    cRiderSphereTree* getSphereTree() { return SphereTree; }
    cRiderAnim* getRiderAnim() { return RiderAnim; }
    t2Vector& getPatchUV() { return PatchUV; }
    t4Vector& getPathPos() { return PathPos; }
    t4Vector& getIntersectPos() { return IntersectPos; }
    cTrackPath* getTrackPath() { return TrackPath; }
    void setTrackPath(cTrackPath* path) { TrackPath = path; }
    void setAIPath(cAIPath* path) { AIPath = path; }
    void setTotalPathDistance(float distance) { TotalPathDistance = distance; }
    void setPreviousRanking(int ranking) { PrevRanking = ranking; }
    int getPreviousRanking() { return PrevRanking; } // descriptive
    void setRaceUnfinished() { PostFinishSec = -1.0f; } // PSP name
    void setFinishedRace() // PSP name
    {
        if (PostFinishSec < 0.0f) {
            PostFinishSec = 0.0f;
        }
    }
    void setStartTick(int tick) { StartTick = tick; } // descriptive
    int getStartTick() { return StartTick; } // descriptive
    void setFinishTick(int tick) { FinishTick = tick; }
    int getFinishTick() { return FinishTick; }
    void setPenaltyTicks(int ticks) { PenaltyTick = ticks; }
    int getPenaltyTicks() { return PenaltyTick; } // descriptive
    virtual int getAIIndex() const { return AIIndex; } // cBeing slot
    void setHuman() { Human = true; }
    void setActor() { Actor = true; }
    virtual bool isHuman() const { return Human; } // cBeing slot
    bool isActor() const { return Actor; }
    int getSafeRenderTick() const { return SafeRenderTick; }
    bool isInTunnel() { return InTunnel; }
    void setInTunnel(bool inTunnel) { InTunnel = inTunnel; }
    int GetWipeoutSlideHandle() { return mWipeoutSlideHandle; }
    void SetWipeoutSlideHandle(int handle) { mWipeoutSlideHandle = handle; }
    int GetWipeoutTumbleHandle() { return mWipeoutTumbleHandle; }
    void SetWipeoutTumbleHandle(int handle) { mWipeoutTumbleHandle = handle; }
    int GetRiderLOD() { return mRiderLOD; } // descriptive
    cFocusBox* getFocusBox() { return FocusBox; }
    float getVertAngle() { return VertAngle; } // descriptive
    bool IsInNIS() { return mPlayingNIS; }
    bool IsRiderOnScreen() { return mIsRiderOnScreen; } // descriptive
    void setWipeoutRecoveryMode(int mode) { mWipeoutRecoveryMode = mode; }
    void setInitialBoost(float power) { mInitialBoostPower = power; }
    void setBoostPowerSource(int sources) { mAllowedBoostPowerSources = sources; }
    void setLaunchDelaySecs(int secs) { mLaunchDelaySecs = secs; }
    void setForcedAttribLevel(int level) { mForcedAttribLevel = level; }
    int getBoostMode() { return mBoostMode; }
    int getWipeoutRecoveryMode() { return mWipeoutRecoveryMode; }
    void setAllowNaturalAir(int allow) { mAllowNaturalAir = allow; } // descriptive
    int getAllowNaturalAir() { return mAllowNaturalAir; } // descriptive
    void initAlways();
    void flagEventMissionStart();
    void flagEventMissionSuccess(int peak, int cash);
    void flagEventReaction(eReactionType type, float delay);
    void checkForReaction();
    void checkForProximityAction();
    void doChangeFakie();
    void snapAxisIncrement(float& y, float& x, float step, float eps);
    void flagEventPathCheckpoint(const tPathCheckpoint* checkpoint);
    void checkTrackPathEvents(float& dist, float& param, t4Vector& point);
    void flagEventPathEvent(const struct tPathEventNode* event, bool unknown1, bool unknown2);
    void flagEventBump(cRider* other);
    void flagEventBumpKnockdown(cRider* other);
    void flagEventPunch(cRider* puncher);
    void flagEventPunchKnockdown(cRider* puncher);
    void setupBoostWarp(bool unknown1, bool unknown2);
    void setupCrouchBrake(float crouch, float brake);
    void doRailslideModeOrientation();
    void undoRailslideModeOrientation();
    bool checkForFinishLine();
    bool checkRailBoardCollisions();
    void setupLean(float lean);
    void setupRailBalance(float balance);
    bool isChangeFakieAir();
    void flagEventWipeoutRecover(bool forced);
    // Collision handling (PSP names).
    void moveFromCollision(const t4Vector& normal);
    void turnFromCollision(const tIntersectInfo& info);
    void reactToCollision(const tCollideInfo& collide, eSurfaceType surface);
    void checkObjectCollisions(const t4Vector* oldPos);
    void checkOpponentCollisions();
    void updateCollideInfo();
    float calculateAheadDist(bool unknown);
    float objectIntersect(cWorldIntersectType& test, tIntersectInfo& info);
    bool doOpponentCollision( /* ONLINE: whether they fall */ cRider* opponent, float unknown, t4Vector& normal, bool unknown2);
    void doBump(const tCollideInfo& collide, bool unknown);
    // ONLINE: a rider whom another machine moves. Here they are put where that one says, before each step.
    bool isBlocking() const;
    bool isPunching() const;
    bool doElsewhereCollision(cRider* opponent, float impulse, const t4Vector& direction, bool isPunch);
    bool Elsewhere = false, ElsewhereBlocks = false, ElsewherePunches = false, ElsewherePunchesRight = false;
    // ONLINE: one who rides by another game's rules, whom the course's things only know to be there (../course_life.h): what
    // the course does to them is listed here instead. Leads: the mountain is loaded around them.
    struct tGiven {
        enum eKind { kGiven_Event, kGiven_Boost, kGiven_Transport, kGiven_Shake } Kind;
        int Rider;
        int Event;    // flagEventWorld's
        float Amount; // its, or how far away what shakes is
        t4Vector By;  // the boost, or the way they face
        t4Vector At;
    };
    std::vector<tGiven>* Given = nullptr;
    bool Leads = false;
    bool IsOurs = true; // ONLINE: this machine says where they are, here or by another game's rules
    // ONLINE: at the next reset they are put here, where they set off, in place of the nearest path (cResetControl::update).
    bool StartsOver = false;
    t4Vector StartsAt, StartsAlong;
    // ONLINE: whom the game puts back again soon after is put further on each time, out of any place that they can't get
    // away from by themself (riderpath.cpp). What they do with the reset button has no part in it.
    void putFurtherOn();
    float SincePutBackSec = 1.0e9f; // by the game
    float PutBackLeft = 0.0f; // how far from the finish that was
    void doObjectCollision(tInstanceRecord* instance, const tCollideInfo& collide, const tIntersectInfo& info,
                           float unknown);
    bool checkRailBodyCollisions();
    bool checkHandplantCollisions(bool unknown);
    bool isRailLandSuccess(tIntersectInfo& info);
    void flagEventLand(bool isPipe, eRailslideMode railMode, ePressMode pressMode, const tIntersectInfo& info,
                       float speed);
    void flagEventWipeout(tAIAnimID anim, bool death, eSurfaceType surface, const tCollideInfo& collide);
    void flagEventAddPoints(int points); // PSP name
    void flagEventWorld(int event, float unknown); // PSP name
    bool isRailBoardIntersect(const t4Vector& start, const t4Vector& end); // PSP name
    bool checkForReset(bool force, eAutoReset reason);
    void flagEventBoostPowerUp(float amount, int source);
    void flagEventAddCollectible(int peak, int cash);
    float getDistanceLeft() const;
    void knockedDown(cRider* by); // ONLINE: in a knockdown, by somebody who didn't fall themselves
    bool isPastFinishLine() const { return PostFinishSec >= 0.0f; }
    // PSP inlines: the section of the patch under the rider (sections 0-16 are the race courses).
    tResourceID getPatchRID() { return PatchRID; } // PSP name
    int getSectionID() { return SectionID; }
    bool isOnRaceCourse() { return getSectionID() < 17; }
    bool isOnHalfPipeCourse()
    {
        int section = getSectionID();
        return section >= 11 && section < 14;
    }

    /* 0x750 */ float AudioBraking; // PSP 0x1360
    /* 0x754 */ float AudioEdging;  // PSP 0x1364
    /* 0x758 */ float AudioPressure; // PSP 0x1368
    /* 0x75C */ float AudioSpeed; // PSP 0x136C
    /* 0x760 */ int LastMotionType[2]; // PSP 0x1370
    /* 0x768 */ int LastSnowType[2]; // PSP 0x1378
    /* 0x770 */ float LastLandSpeed; // PSP 0x1380; cSSXAudio::Land's volume follows it
    /* 0x774 */ int mWipeoutSlideHandle;  // PSP 0x1384
    /* 0x778 */ int mWipeoutTumbleHandle; // PSP 0x1388
    int mPortLandHandle; // PORT: the rider's landing sound (cSSXAudio::Land)
    /* 0x77C */ cRiderHandler* RiderHandler; // PSP 0x138C
    /* 0x780 */ cAnimModel* AnimModel;
    /* 0x784 */ cRiderAnim* RiderAnim; // PSP 0x1394
    /* 0x788 */ cAirPredictor* AirPredictor;
    /* 0x78C */ cFocusBox* FocusBox; // PSP 0x139C
    /* 0x790 */ cRiderMetrix* RiderMetrix; // PSP 0x13A0
    /* 0x7B4 */ char Unknown7B4[0xC];
    /* 0x860 */ cOverlapList* OverlapList;
    /* 0x864 */ tIntHint* LineHint; // PSP 0x140C
    /* 0x868 */ tIntHint* WallHint; // PSP 0x1410
    /* 0x86C */ int AIIndex; // PSP 0x1414
    /* 0x870 */ int ViewIndex; // PSP 0x1418
    /* 0x874 */ bool Human; // PSP 0x141C
    /* 0x878 */ bool Actor;
    /* 0x87C */ bool Local;
    /* 0x880 */ int LoadingState; // eLoadState in the PSP build (0x1424); 7 = loaded
    /* 0x884 */ bool RenderRider;   // PSP 0x1428
    /* 0x888 */ int SafeRenderTick; // PSP 0x142C
    /* 0x88C */ cAttachedEmitterFX* Unknown88C; // updated by updateSplitMiscFX, rendered by renderMiscFX
    /* 0x890 */ cBoltOnFXInterface* BoltOnFX; // descriptive name; its vtable pointer is at 0xC4; passed to updateBoltOnFX in updateSplitMiscFX
    /* 0x898 */ int mRiderLOD; // PSP 0x1434 (const int)
    /* 0x89C */ int HipSkelIndex; // PSP 0x1438
    /* 0x8A0 */ int BoardRootSkelIndex; // PSP 0x143C
    /* 0x8A4 */ int BoardChildSkelIndex; // PSP 0x1440
    /* 0x8A8 */ int HeadSkelIndex; // PSP 0x1458 (the PS2 has no ski or pole bones in between)
    /* 0x8AC */ int MidSpineSkelIndex; // PSP 0x145C; these five follow the PSP's order
    /* 0x8B0 */ int LHandSkelIndex;    // PSP 0x1460
    /* 0x8B4 */ int LForearmSkelIndex; // PSP 0x1464
    /* 0x8B8 */ int RHandSkelIndex;    // PSP 0x1468
    /* 0x8BC */ int RForearmSkelIndex; // PSP 0x146C
    /* 0x8C0 */ uint64_t GraftFromLowerSpine; // 64 bits, PSP 0x1470
    /* 0x8C8 */ uint64_t ReactionGraftingMask; // 64 bits: cRiderAnimBase::GraftingMask for reaction animations
    /* 0x8D0 */ uint64_t GraftFromClavicles; // 64 bits, PSP 0x1480
    /* 0x8D8 */ char Unknown8D8[0x8];
    /* 0x8E0 */ tLegInfo RightLeg; // PSP 0x1490
    /* 0x910 */ tLegInfo LeftLeg;  // PSP 0x14C0
    /* 0x940 */ tRelAnimRef HeadRelAnim;  // kSEQR_HeadRel2nd, about HeadSkelIndex
    /* 0x970 */ tRelAnimRef TorsoRelAnim; // kSEQR_TorsoRel2nd, about MidSpineSkelIndex
    /* 0x9A0 */ tRelAnimRef LegsRelAnim;  // kSEQR_LegsRel2nd, about HipSkelIndex
    /* 0x9D0 */ t4Vector ResolveOffset; // PSP 0x14F0
    /* 0x9E0 */ tIntersectInfo CollideIntersectInfo; // PSP 0x1500
    /* 0xA60 */ tCollideInfo CollideInfo;              // PSP 0x1580
    /* 0xAA0 */ cRiderSphereTree* SphereTree; // PSP 0x15C0
    /* 0xAA4 */ int ShadowDrawn; // descriptive name; PS2 only: cleared at the start of updateSplit1; RenderShadow draws only while 0, then sets it
    /* 0xAAC */ t2Vector PatchUV; // PSP 0x15C8: the ground patch's u and v at the hit (from tIntersectInfo u and v)
    /* 0xAB4 */ cTrackPath* TrackPath; // PSP 0x15D0
    /* 0xAB8 */ cAIPath* AIPath; // PSP name from getAIPath
    /* 0xABC */ tPathIntersectInfo* AIPathIntersect;    // PSP 0x15D8
    /* 0xAC0 */ tPathIntersectInfo* TrackPathIntersect; // PSP 0x15DC
    /* 0xAC4 */ bool mPlayingNIS; // PSP 0x15F0
    /* 0xAC8 */ bool mHasTriggeredSpeechEvents; // PSP 0x15F1
    /* 0xACC */ bool mFirstNISAnimPending; // PSP name
    /* 0xAD0 */ bool mHiddenNIS; // PSP name
    /* 0xAD4 */ char UnknownAD4[0xC];
    /* 0xAE0 */ t4Vector mScriptCurrPosOffset; // PSP 0x1600
    /* 0xAF0 */ float mScriptCurrRotX; // PSP 0x1610
    /* 0xAF4 */ float mScriptCurrRotY;
    /* 0xAF8 */ float mScriptCurrRotZ;
    /* 0xAFC */ bool mNISShowBoardVisualFX; // PSP 0x161C
    /* 0xB00 */ bool mOnGroundNIS; // PSP name
    /* 0xB04 */ float mLastSpeed; // PSP 0x1620
    /* 0xB08 */ int mSoundHandles[4]; // PSP 0x1624
    /* 0xB18 */ bool mIsRiderOnScreen; // PSP 0x1634
    /* 0xB1C */ bool mUpdateMinAnimOnly;
    /* 0xB20 */ int mWipeoutRecoveryMode;
    /* 0xB24 */ float mInitialBoostPower;
    /* 0xB28 */ int mAllowedBoostPowerSources;
    /* 0xB2C */ int UbersAllowed; // PSP 0x1644
    /* 0xB30 */ int mLaunchDelaySecs;
    /* 0xB34 */ int mForcedAttribLevel;
};

// Out-of-line copies in inline/rider_140738 (#pragma implementation).

inline float cRider::getHeading()
{
    return EA::Math::fATan2(getFront().y, getFront().x);
}

inline bool cRider::isComputer() const
{
    return !Human;
}

inline void cRider::vibrationReset() {}

inline void cRider::vibrationBump(float speed) {}

inline void cRider::vibrationRumble(float amount) {}

inline void cRider::vibrationUpdate() {}

inline cRider* cRider::GetAttachedRider() {
    return this;
}

} // namespace ssx::online::ssx3::game

#endif /* AI_RIDER_H */
