// Copied from SSX Tricky's decomp (ai/boarderstate.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_BOARDERSTATE_H
#define RIDE_AI_BOARDERSTATE_H

#include "riding.h"
#include "intersect/intersect.h"
#include "replay/recordheader.h"
#include "math/eamath.h"
#include "math/matrix3.h"
#include "main/gamedata.h"
#include "math/quat.h"
#include "math/vector.h"

namespace ssx::online::tricky::ride {
// How the rider slides on a rail: straight on, straight on backwards, or across it on the front or back side (SSX 3's names).
enum eRailslideMode { kRSM_None, kRSM_Riding, kRSM_Fakie, kRSM_FS, kRSM_BS };

// Who steers a rider (descriptive names): cComputer sets 0 and cPlayer sets 1.
enum tRiderDriver { kDriver_Computer, kDriver_Player };

// What a rider keeps about each of the others: how far away that rider is and in which direction, and the counts between the two.
// Size 0x20.
class tOpponentInfo {
public:
    /* 0x00 */ float XYDist; // the distance to the other rider in the ground plane
    /* 0x04 */ float Theta; // the direction to that rider
    /* 0x08 */ int CollideTick;
    /* 0x0C */ int PunchTick;
    /* 0x10 */ signed char Anger; // descriptive names: how angry the rider is at the other one
    /* 0x11 */ signed char MaxAnger;
    // Descriptive name: How much annoyance at the other rider starts the anger.
    /* 0x12 */ signed char AngerLimit;
    // Descriptive name: How much the other rider has annoyed this one since the last anger, raised by each bump.
    /* 0x13 */ signed char Annoyance;
    /* 0x14 */ signed char StartAnger; // the anger at the start of the race
    // Descriptive name: The relation to the other rider, as getRelation gives it.
    /* 0x15 */ unsigned char Relation;
    // Descriptive name: How often the other rider has bumped this one.
    /* 0x16 */ unsigned short NumBumps;
    // Descriptive name: How often the other rider has bumped this one hard.
    /* 0x18 */ unsigned short NumHardBumps;
    // Descriptive name: How often the other rider has knocked this one down.
    /* 0x1A */ unsigned short NumKnockdowns;
    /* 0x1C */ int AttackPoints; // how much the rider has gone after the other one
    // ONLINE: a shove hits several times, each harder as the other one gives way. Of who is moved by another machine that shows
    // only later, so this is how fast they go by what the hits so far have done, since when, and whether it threw them.
    t4Vector ShovedVelocity;
    int ShovedTick;
    bool ShovedDown;
    int ShovedAt; // the last hit: then this far away, and going away this fast
    float ShovedDistance, ShovedSpeed;
    float shovedTo(int tick) const
    {
        return tick - ShovedTick <= 30 ? ShovedDistance + ShovedSpeed * static_cast<float>(tick - ShovedAt) / 60.0f : 0.0f;
    }
    int FeltTick, NumFelt; // and of those that another machine tells of: since when, and how many
};

// Descriptive names: what has become of the grab in the air.
enum tTweakState {
    kTweak_None = 0,
    kTweak_Held = 1,
    kTweak_Dropped = 3, // put in the air by a reset: no grabs until the rider goes up again
    kTweak_Uber = 4
};

// How angry a rider is (descriptive names; SSX 3 has five levels there): low never attacks, high always, medium until the
// anger has cooled once.
enum tAngerLevel {
    kAnger_Low = 0,
    kAnger_Medium = 1,
    kAnger_High = 2
};

// Descriptive names: why the anger goes down: time ran out or there is a new target, or the rider got back at the other one.
enum tAngerCooling { kAngerCooling_GaveUp, kAngerCooling_HardBump, kAngerCooling_Knockdown };

// Descriptive name: a value that slides: X goes towards Z by Y in a second (SSX 3's cSlider).
struct tBoarderValue {
    // Descriptive name: one frame's step.
    void update() { X = rateslide(X, Z, Y * TICK_DT); }
    tBoarderValue() { setValue(0.0f); }
    void clear()
    {
        Z = 0.0f;
        X = 0.0f;
        Y = 0.0f;
    }
    // Lets it go to target at rate (SSX 3's name).
    void RateSlide(float target, float rate)
    {
        Z = target;
        Y = rate;
    }
    // Descriptive name: lets it go to target in time.
    void TimeSlide(float target, float time)
    {
        Z = target;
        Y = fabsf(target - X) / time;
    }
    // Descriptive name: does the same as setValue.
    void set(float value)
    {
        Z = value;
        X = value;
        Y = 0.0f;
    }

    // Descriptive name: puts the value at a number at once, without a speed.
    void setValue(float value)
    {
        Y = 0.0f;
        Z = value;
        X = value;
    }

    /* 0x0 */ float X;
    /* 0x4 */ float Y;
    /* 0x8 */ float Z;
};

// The rider's motion state (SSX 3's name for the type and its values; the numbers are those of cBoarderHandler's motion
// classes).
enum eMotionState {
    MS_None = 0, // descriptive name
    MS_Air = 1,
    MS_Ground = 2,
    MS_Railslide = 3,
    MS_Static = 4,
    MS_Wipeout = 5,
    MS_WipeoutRecover = 6, // descriptive name, from cWipeOutRecoverMotion
};

// The rider's control state: which of cBoarderHandler's control classes runs them. The type's name is SSX 3's
// (setControlState__6cRider13eControlState); its numbers are others there. The values are named after the classes that
// cBoarderHandler::updateControl calls for them. CS_Void, Bump, Cruise, FinishLine, NaturalAir, Prewind, Railslide, Spin and
// Wipeout are SSX 3's names too, the rest are descriptive.
enum eControlState {
    CS_None = 0, // descriptive name: no class
    CS_Void = 1,
    CS_Bump = 2,
    CS_Cruise = 3,
    CS_ChangeFakie = 4,
    CS_FakieCruise = 5,
    CS_FinishLine = 6,
    CS_Gate2Base = 7,
    CS_GateAnticipate = 8,
    CS_GateLaunch = 9,
    CS_Jump = 10,
    CS_LandHard = 11,
    CS_LandNormal = 12,
    CS_NaturalAir = 13,
    CS_Prewind = 14,
    CS_Railslide = 15,
    CS_Spin = 16,
    CS_SitAndWait = 17,
    CS_GetupFromSit = 18,
    CS_Wipeout = 19,
    CS_WipeoutRecover = 20,
    CS_LessonWait = 21,
    CS_ResetWait = 22,
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDERSTATE_H */
