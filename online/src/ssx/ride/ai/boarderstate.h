// Copied from SSX (2000)'s decomp (ai/boarderstate.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_BOARDERSTATE_H
#define RIDE1_AI_BOARDERSTATE_H

#include "riding.h"
#include "intersect/intersect.h"
#include "replay/recordheader.h"
#include "math/eamath.h"
#include "math/matrix3.h"
#include "main/gametable.h"
#include "intersect/worldinttypes.h"
#include "math/quat.h"
#include "math/vector.h"
#include "path/pathsys.h"

namespace ssx::online::ssx1::ride {
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.

// SSX Tricky's names; only the values this game's code was seen to share.
enum eRailslideMode {
    kRSM_None = 0,
    kRSM_Riding = 1,
    kRSM_Fakie = 2,
    kRSM_FS = 3,
    kRSM_BS = 4,
};

// Who steers a rider: the computer (cComputer sets 0) or a player (cPlayer sets 1). Descriptive names (SSX Tricky's). That
// it's an enum is inferred from cComputer's constructor, whose stores come in another order with an int.
enum tRiderDriver {
    kDriver_Computer = 0,
    kDriver_Player = 1,
};

// tPathIntersectInfo (where a search along a path ended) is in path/pathsys.h, checked against this game there.

// What a rider keeps about each of the others: how far away he is and in which direction, and the counts between the two.
// Size 0x10 in this game (0x20 in SSX Tricky), checked: the reset (initAlways) walks six of them from 0x2C.
class tOpponentInfo {
public:
    /* 0x00 */ float XYDist; // checked. the distance to the other rider in the ground plane
    /* 0x04 */ float Theta; // checked. the direction to him
    /* 0x08 */ int CollideTick;   // checked
    /* 0x0C */ int NumHits; // checked. how often the two have hit each other or he has punched him; descriptive name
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

// Each of these rider values starts with equal X and Z and a zero Y.
// descriptive name
// X goes towards Z by Y in a second.
// How hard the rider's last contact with another was (descriptive names). An enum: retail reads ints past its stores.
enum tContactStrength {
    kContactLight = 0,
    kContactMedium = 1,
    kContactHard = 2
};

struct tBoarderValue {
    // Descriptive name. In line eleven times in update__8cBoarder.
    void update()
    {
        ASSERT(Y >= 0.0f);
        X = rateslide(X, Z, Y * TICK_DT);
    }
    tBoarderValue() { setValue(0.0f); }
    void setValue(float value);
    void func_0011EE18(float value); // the same (ai/boarderrender)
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
    // Descriptive name: setValue in line, as in function 0x116AB8.
    void set(float value)
    {
        Z = value;
        X = value;
        Y = 0.0f;
    }

    /* 0x0 */ float X;
    /* 0x4 */ float Y;
    /* 0x8 */ float Z;
};

// Which control the rider is in: the case of cBoarderHandler::updateControl that updates its class. The type's name, the prefix
// and most names are SSX 3's; the others are those of the classes. SSX Tricky has no CS_Air.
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
    CS_Air = 19, // descriptive name: in the air, not spinning (cAirControl)
    CS_Wipeout = 20,
    CS_WipeoutRecover = 21,
    CS_LessonWait = 22,
    CS_ResetWait = 23,
};

// The rider's second base (RTTI name "13cBoarderState", type-info function 0x123278), the object at 0x10 of the
// rider (the state constructor 0x122F10 and the rider's own code reach its members as this+0x10+offset). Its
// RTTI base is cReplayRecordHeader (size 0x450 and marker 0xDEADBEF8 when written). 0x460 bytes: the rider's own
// members start at 0x470. The members keep the names of their offset in the rider (the offset
// comment is the one in the state), as the units that read them through a cBoarder do.
// The rider's motion state (SSX 3's name for the type and its values; the numbers are those of cBoarderHandler's motion
// classes). Retail moves loads of it above stores to int members, which our compiler only does for an enum.
enum eMotionState {
    MS_None = 0, // descriptive name
    MS_Air = 1,
    MS_Ground = 2,
    MS_Railslide = 3,
    MS_Static = 4,
    MS_Wipeout = 5,
    MS_WipeoutRecover = 6, // descriptive name, from cWipeOutRecoverMotion
};

// What the rider does on top of the sequence that plays, with a mask of joints: the state updateExtraAnim keeps. An
// enum: retail moves the stores past it (descriptive names; SSX Tricky has a second sequence player instead).
enum eExtraAnim {
    kExtraAnim_None = 0,
    kExtraAnim_Bobble = 1, // wobbles in a hard turn
    kExtraAnim_PunchLeft = 2,
    kExtraAnim_PunchRight = 3,
    kExtraAnim_Cheer = 4, // sequence 68, after a landing with much boost
    kExtraAnim_HeadCheck = 5, // looks at a rider close behind
    kExtraAnim_LandBobble = 6, // in the air
    kExtraAnim_Land = 7 // arms and body take the landing
};

// THIS GAME's layout: 0x390 bytes, at 0x10 of the rider (the rider's own members start at 0x3A0); 0x380 of them are
// what the replay writes (cBoarderHandler's writeToReplayFrame). The comments give the offset IN THE RIDER, which is
// what retail's code shows; the member names are SSX Tricky's (its offsets). "checked": a retail function of this game
// reads or writes the member there (mostly the reset initAlways, the state constructor and pairs of
// identical code with Tricky). "unchecked": the place follows from the neighbours only. SSX Tricky's members that have
// no room here (0x118-0x128, 0x2D0's neighbours, the matrix at 0x3D0) are left out.
class cBoarderState : public cReplayRecordHeader {
public:
    /* 0x018 */ float SnowDensity; // checked. how thick the snow falls round him: the course's, eased to 0 in a tunnel; descriptive name
    /* 0x01C */ float BoostPowerBar; // checked
    /* 0x020 */ int NumCheckpoints; // checked; descriptive name
    /* 0x024 */ int ViewIndex; // checked. a player's view (cBXAudio::GetClosestCamera); -1 from the constructor
    /* 0x028 */ int Unknown3C; // checked (0 from the constructor)
    /* 0x02C */ tOpponentInfo Slots[kMaxRiders]; // checked. ONLINE: 6 in the game
    /* 0x08C */ int CheckID; // checked
    /* 0x090 */ float LoCheckOffset; // checked. the least he may be ahead of the rider CheckID (below 0: how far behind)
    /* 0x094 */ float HiCheckOffset; // checked. the most he may be ahead of him
    /* 0x098 */ int PrevRanking; // checked. the RaceRanking the audio was last told
    /* 0x09C */ int RaceRanking; // checked
    /* 0x0A0 */ int LapsLeft; // checked; descriptive name
    /* 0x0A4 */ float TimeWarp; // checked
    /* 0x0A8 */ float BoostWarp; // checked
    /* 0x0AC */ float SpeedBoostSec; // checked
    /* 0x0B0 */ float TrickBoostSec; // checked
    /* 0x0B4 */ int HasTrickBoost; // checked; descriptive name
    /* 0x0C0 */ t4Vector Position; // checked. the position; descriptive name
    /* 0x0D0 */ t4Vector Velocity; // checked. the velocity
    /* 0x0E0 */ float Speed; // checked; descriptive name
    /* 0x0E4 */ float DigForce; // checked (GetDigForce, the audio): holds getSlipForce's result, not getDigForce's
    /* 0x0E8 */ float ForwardDistance; // checked; descriptive name
    /* 0x0EC */ float WalkTurn; // checked; descriptive name
    /* 0x0F0 */ int GridCell; // checked; descriptive name
    /* 0x0F4 */ tquat Rotation; // the rotation (resetOrientation); descriptive name
    /* 0x110 */ t4Vector Forward; // checked; descriptive name
    /* 0x120 */ t4Vector Side; // checked; descriptive name
    /* 0x130 */ t4Vector Up; // checked; descriptive name
    /* 0x140 */ float Heading; // checked. the angle of Forward in the ground plane; descriptive name
    /* 0x144 */ int IsRidingFakie; // checked
    /* 0x148 */ tRiderStance IsGoofyStance; // checked (setEntry copies the entry's)
    /* 0x14C */ float SnowOffset; // unchecked
    /* 0x150 */ float KneeOffset; // unchecked
    /* 0x154 */ float TerminalVelocity; // checked. the fastest the rider may go now
    /* 0x158 */ float LaunchAmount; // unchecked; descriptive name
    /* 0x15C */ float ChatterMag; // checked. how far the board chatters
    /* 0x160 */ float SpinAngle; // unchecked. the spin's angle, in radians; descriptive name
    /* 0x164 */ float FlipAngle; // unchecked. the flip's; descriptive name
    /* 0x168 */ float LeanAngle; // checked. how far the rider leans, in radians; descriptive name
    /* 0x16C */ eRailslideMode RailslideMode; // checked
    /* 0x170 */ eExtraAnim ExtraAnim; // checked
    /* 0x174 */ int CurGrab; // checked; descriptive name
    // Descriptive names (updateTweak).
    enum {
        kTweak_None = 0,
        kTweak_On = 1,
        kTweak_TooEarly = 2, // asked for before the hand was on the board: not in this grab any more
        kTweak_NotRising = 3 // put down in the air: no grab before he goes up
    };
    /* 0x178 */ int TweakState; // checked; descriptive name
    /* 0x17C */ int GrabHoldTicks; // checked
    // The twelve values: their places are checked (the constructor); which is which follows SSX Tricky's order, checked
    // for 1F0-25C only as far as that.
    /* 0x180 */ tBoarderValue AirCycle; // descriptive name
    /* 0x18C */ tBoarderValue Brake;
    /* 0x198 */ tBoarderValue Crouch;
    /* 0x1A4 */ tBoarderValue Lean; // X is scaled by 127 for audio
    /* 0x1B0 */ tBoarderValue PrewindSpin;
    /* 0x1BC */ tBoarderValue PrewindFlip;
    /* 0x1C8 */ tBoarderValue GateRock;
    /* 0x1D4 */ tBoarderValue LeanOffset; // descriptive name
    /* 0x1E0 */ tBoarderValue AirTurn; // checked (turnBoardBySticks): how far the stick has turned the board in the air; descriptive name
    /* 0x1EC */ tBoarderValue AirTilt; // checked (the same): and tilted it; descriptive name
    /* 0x1F8 */ tBoarderValue BoostPulse; // checked (setupBoostWarp): the flash when a boost starts
    /* 0x204 */ tBoarderValue BoostPulseHold; // checked (the same): keeps the flash at its height for a moment
    /* 0x210 */ int SurfaceType; // checked. the rider's surface type
    /* 0x214 */ float PowderDepth1G; // checked
    /* 0x218 */ float PowderDepth3G; // checked
    /* 0x21C */ int SurfaceChanged; // checked; descriptive name
    /* 0x220 */ t4Vector GroundNormal; // checked. the ground's normal
    /* 0x230 */ t4Vector DownHill; // unchecked
    /* 0x240 */ t4Vector DampGroundNormal; // unchecked
    /* 0x250 */ t4Vector SurfacePos; // checked. a copy of the position at the reset
    /* 0x260 */ eHitType HitType; // checked; descriptive name
    /* 0x264 */ float NormalDivergence; // checked
    /* 0x270 */ t4Vector LastImpactNormal; // checked
    /* 0x280 */ float AirBounceyFactor; // checked
    /* 0x284 */ int IsResetFree; // checked; descriptive name
    /* 0x288 */ float RideHeight; // checked
    /* 0x28C */ float GroundAmount; // checked; descriptive name
    /* 0x290 */ t4Vector SlipDir; // checked. dotted with Velocity by the audio
    /* 0x2A0 */ t4Vector DigDir; // unchecked
    /* 0x2B0 */ float PrevPathParam; // checked
    /* 0x2B4 */ float PathParam; // checked
    /* 0x2B8 */ float PathDistXY; // checked. how far Position is from the AI path
    /* 0x2C0 */ t4Vector PathPos; // checked. the nearest point on the AI path
    /* 0x2D0 */ t4Vector IntersectPos; // checked
    /* 0x2E0 */ float PathHeading; // checked. the direction from PathPos to IntersectPos
    /* 0x2E4 */ float DistanceLeft; // checked
    /* 0x2E8 */ float MinDistanceLeft; // checked. the lowest DistanceLeft so far
    /* 0x2EC */ float LapDistanceLeft; // checked; descriptive name
    /* 0x2F0 */ float TotalPathDistance; // checked
    /* 0x2F4 */ int PrevEventMask; // checked. a mask of the event types the rider is in; descriptive name
    /* 0x2F8 */ int EventMask; // checked. the mask cPath::getEventsInRange fills; descriptive name
    /* 0x300 */ tPathIntersectInfo AIPathIntersect; // checked. on the AI path
    /* 0x320 */ tPathIntersectInfo TrackPathIntersect; // checked. on the event path
    /* 0x340 */ tRiderDriver Driver; // checked. who steers the rider
    /* 0x344 */ tBoardKind BoardKind; // checked; descriptive name
    /* 0x348 */ int FinishTime; // checked (-1 at the reset); descriptive name
    /* 0x34C */ eMotionState MotionState; // checked. the motion
    /* 0x350 */ int ControlState; // checked. the control
    // Descriptive name. An inline, as retail compares MotionState with two numbers one after the other, which GCC
    // makes a range test for the member itself.
    int getMotion() const { return MotionState; }
    /* 0x354 */ tIntHint GroundHint; // checked. the terrain patch under him, for the next test; descriptive name
    /* 0x36C */ int PrevGridCell; // checked (-1 at the reset); descriptive name
    /* 0x370 */ float Opacity; // checked (1 at the reset); descriptive name
    /* 0x374 */ float FadeAlpha; // checked. the alpha cBlackFadeOverlay draws with; descriptive name
    /* 0x378 */ t3Vector StartPos; // checked. the position at the reset; descriptive name
    /* 0x384 */ char Unknown45C[0xC]; // unchecked
    /* 0x390 */ int AIIndex; // checked. the rider's index
    /* 0x394 */ tRosterEntry* Entry; // checked; descriptive name
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_BOARDERSTATE_H */
