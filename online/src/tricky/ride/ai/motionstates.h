// Copied from SSX Tricky's decomp (ai/motionstates.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_MOTIONSTATES_H
#define RIDE_AI_MOTIONSTATES_H

#include "riding.h"
#include "intersect/intersectinfo.h"
#include "math/vector.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::ride {
// Descriptive file name. The saved states of the rider's motions and controls, apart from ai/boarderhandler.h: in retail's files
// that have all of them, their type names come from the first declarations, before cBoarderCache's (replay/replay,
// main/gamedata).

// The saved states. Each derives from cReplayRecordHeader (their type info).
class cAirMotionState : public cReplayRecordHeader {
public:
    /* 0x08 */ char Unknown08[0x18]; // saved in the replay, but nothing else uses it
};

class cGroundMotionState : public cReplayRecordHeader {
public:
    /* 0x08 */ float ChatterTime; // where the board is in its chatter, in radians
};

class cRailSlideMotionState : public cReplayRecordHeader {
public:
    /* 0x08 */ float RailLeanAngle; // radians
    /* 0x0C */ float RailTime; // the seconds on the rail
};

class cWipeoutMotionState : public cReplayRecordHeader {
public:
    /* 0x08 */ float InAirSec; // the seconds since the body last touched something
    /* 0x0C */ float WipeoutSec; // the seconds since the fall
    /* 0x10 */ float OnGroundSec; // the seconds of touching the ground
    // How much the body is turned about the rider's side and about their forward axis. Nothing sets them.
    /* 0x14 */ float InputFlip;
    /* 0x18 */ float InputRoll;
    /* 0x20 */ tCollideInfo Hit; // what made the rider fall
};

class cWipeOutRecoverMotionState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Unknown08; // set to 0 as the motion starts and ends; nothing reads it
};

class cBumpControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ float BumpAngle; // how far a hard bump turns the rider, in radians
    /* 0x0C */ float BumpAngleDone; // how much of it is done
};

class cCruiseControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ float LookBehindSec; // the seconds since lookBehind last had something to do
    /* 0x0C */ float TauntSec; // the same for tauntRider
    /* 0x10 */ int IsJumpHeld; // whether a jump was started here and is still held
};

class cFinishLineControlState : public cReplayRecordHeader {
public:
    // SSX 3's names, but for kFINISH_Stand (descriptive), which it doesn't have.
    enum eFinishState {
        kFINISH_Brake = 0,
        kFINISH_IntoStance = 1, // comes to rest
        kFINISH_Stand = 2, // stands up from the ride
        kFINISH_Reaction = 3, // is glad or angry about the result
        kFINISH_Done = 4,
    };

    /* 0x08 */ int FinishState; // eFinishState
    /* 0x0C */ int FinishFrames; // the frames since the finish line
};

class cResetWaitControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ float WaitSec; // the seconds waited
    /* 0x0C */ float ResetHeight; // how high over the path the rider is put
    /* 0x10 */ float ResetAhead; // how far ahead on the path
    /* 0x14 */ int Unknown14; // -1 or the last argument of startReset; nothing reads it
};

class cLessonWaitControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Unknown08; // set to 0, nothing reads it
};

class cGateAnticipateControlState : public cReplayRecordHeader {
public:
    // SSX 3's names (its cGateControlState).
    /* 0x08 */ float HeldAtExtremeSec;
    /* 0x0C */ float CurThrustMin;
    /* 0x10 */ float CurThrustMax;
};

class cLandNormalControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ float LandCrouch; // how deep the rider goes down for the landing, 0.25 to 1
};

class cNaturalAirControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ float StartLean; // the rider's lean when they left the ground
};

class cPrewindControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ int IsAborted; // whether the jump was called off and the rider unwinds
};

// Descriptive names: the slide a turn on a rail ends in (eRailslideMode has the same in another order).
enum tRailTurn { kRailTurn_None, kRailTurn_ToBS, kRailTurn_ToFS, kRailTurn_ToRiding, kRailTurn_ToFakie };

class cRailSlideControlState : public cReplayRecordHeader {
public:
    /* 0x08 */ int RailTurn; // tRailTurn
    /* 0x0C */ int TurnedAngle; // how far the rider has turned on this rail, in degrees
    /* 0x10 */ int IsJumpHeld; // whether a jump was started here and is still held
};

class cSpinControlState : public cReplayRecordHeader {
public:
    // SSX 3's names (its PSP version).
    enum eSpinState {
        kSS_Into = 0,
        kSS_Cycle = 1,
        kSS_OutOf = 2,
    };

    /* 0x08 */ int SpinState; // eSpinState
    // The animations out of a spin turn the rider half round: how far the animation was, and the angle it still has to turn.
    /* 0x0C */ float OutOfSpinPercent;
    /* 0x10 */ float OutOfSpinAngle;
    // The speeds are in radians a second. The limits of the spin come closer to 0 with the time; the limit on the side the spin
    // began to doesn't fall below the least speed.
    /* 0x14 */ float MaxSpinSpeed;
    /* 0x18 */ float MinSpinSpeed;
    /* 0x1C */ float LeastSpinSpeed;
    /* 0x20 */ float MaxFlipSpeed;
    /* 0x24 */ float MinFlipSpeed;
    /* 0x28 */ float LeastFlipSpeed;
    /* 0x2C */ float SpinSpeed;
    /* 0x30 */ float FlipSpeed;
    /* 0x34 */ float LandTurnAngle; // what is left of the turn that lays the board along the slope (getAirTurn)
    /* 0x40 */ t4Vector LandTurnAxis;
    // The most that a frame may still correct the spin and the flip by, out of a spin.
    /* 0x50 */ float SpinStepLimit;
    /* 0x54 */ float FlipStepLimit;
    /* 0x58 */ bool IsLateSpin; // whether the spin was started in the air
    /* 0x5C */ int IsAirAdjusting; // whether the stick moves the rider's body in the air
    /* 0x60 */ int IsAirAdjFlipped; // whether forward and back are the other way round for that
    /* 0x64 */ int HasChangedFakie; // whether the rider was turned round in the air, to land fakie or not
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_MOTIONSTATES_H */
