// Copied from SSX Tricky's decomp (ai/boardercmd.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_BOARDERCMD_H
#define RIDE_AI_BOARDERCMD_H

#include "riding.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).

// Descriptive name: a stick pushed all the way, in a tControlCmd.
enum { kFullStick = 31 };

// Descriptive name: the value of a direction that is -1, 0 or 1.
#define commandDirection(value) ((value) == -1 ? -1.0f : (value) == 1 ? 1.0f : 0.0f)

// What the player's pad or the computer tells a rider to do in one frame. getControlCmd fills in the struct of the control the
// rider is in, and that control reads it; cReplayCache records it. The names are those of SSX 3's commands where it has them, or
// of the controls the player has for them (eInputStates, eInputAxes). Turns and the like go from -kFullStick to kFullStick and
// the getters return them as -1 to 1; directions are -1, 0 or 1.
union tControlCmd {
    // Also for the bump, the jump, the landings, riding fakie and coming out of the gate.
    struct {
        unsigned int Reset : 1;
        unsigned int JumpPressed : 1;
        unsigned int JumpHeld : 1;
        unsigned int BoostHeld : 1;
        unsigned int BoostPressed : 1;
        int CruiseTurn : 6;
        int CruiseCrouch : 6;
        int CruiseBrake : 6;
        int ShoveSide : 2;
        int ShoveFwd : 2;

        float getCruiseTurn() const { return CruiseTurn / static_cast<float>(kFullStick); }
        float getCruiseCrouch() const { return CruiseCrouch / static_cast<float>(kFullStick); }
        float getCruiseBrake() const { return CruiseBrake / static_cast<float>(kFullStick); }
        float getShoveSide() const { return commandDirection(ShoveSide); }
        float getShoveFwd() const { return commandDirection(ShoveFwd); }
    } CruiseCmd;
    struct {
        unsigned int Reset : 1;
        unsigned int JumpPressed : 1;
        unsigned int JumpHeld : 1;
        unsigned int SpinMode : 1; // RailBalance turns the rider on the rail
        unsigned int BoostHeld : 1;
        int RailBalance : 6;
        int CruiseCrouch : 6;
        int RailSpin : 6;

        float getRailBalance() const { return RailBalance / static_cast<float>(kFullStick); }
        float getCruiseCrouch() const { return CruiseCrouch / static_cast<float>(kFullStick); }
        float getRailSpin() const { return RailSpin / static_cast<float>(kFullStick); }
    } RailslideCmd;
    struct {
        unsigned int Reset : 1;
        unsigned int JumpHeld : 1;
        unsigned int JumpAbort : 1;
        unsigned int BoostHeld : 1;
        unsigned int TurnMode : 1; // PrewindSpin turns the rider instead of winding up
        int PrewindSpin : 6;
        int PrewindFlip : 6;
        int PrewindTurn : 6;

        float getPrewindSpin() const { return PrewindSpin / static_cast<float>(kFullStick); }
        float getPrewindFlip() const { return PrewindFlip / static_cast<float>(kFullStick); }
        float getPrewindTurn() const { return PrewindTurn / static_cast<float>(kFullStick); }
    } PrewindCmd;
    struct {
        unsigned int GrabPressed : 1; // any grab
        unsigned int Reset : 1;
        int CruiseCrouch : 6;
        int CruiseTurn : 6;
        int PrewindSpin : 6;
        int PrewindFlip : 6;
        int ShoveSide : 2;
        int ShoveFwd : 2;

        float getCruiseCrouch() const { return CruiseCrouch / static_cast<float>(kFullStick); }
        float getCruiseTurn() const { return CruiseTurn / static_cast<float>(kFullStick); }
        float getPrewindSpin() const { return PrewindSpin / static_cast<float>(kFullStick); }
        float getPrewindFlip() const { return PrewindFlip / static_cast<float>(kFullStick); }
        float getShoveSide() const { return commandDirection(ShoveSide); }
        float getShoveFwd() const { return commandDirection(ShoveFwd); }
    } NaturalAirCmd;
    struct {
        unsigned int GrabID : 8; // the grab held, kIS_CanadianBacon to kIS_NoGrab
        unsigned int Reset : 1;
        unsigned int Tweak : 1;
        unsigned int LateSpinMode : 1; // Spin and Flip start a late spin, not LateSpin and LateFlip
        unsigned int RandomGrab : 1;
        int Spin : 2;
        int Flip : 2;
        int LateSpin : 2;
        int LateFlip : 2;
        int AirTurn : 2;
        int AirTilt : 2;
        int ShoveSide : 2;
        int ShoveFwd : 2;

        float getSpin() const { return commandDirection(Spin); }
        float getFlip() const { return commandDirection(Flip); }
        float getLateSpin() const { return commandDirection(LateSpin); }
        float getLateFlip() const { return commandDirection(LateFlip); }
        float getAirTurn() const { return commandDirection(AirTurn); }
        float getAirTilt() const { return commandDirection(AirTilt); }
        float getShoveSide() const { return commandDirection(ShoveSide); }
        float getShoveFwd() const { return commandDirection(ShoveFwd); }
    } SpinCmd;
    struct {
        unsigned int Reset : 1;
        int AirTurn : 6;
        int AirTilt : 6;
    } WipeoutCmd;
    struct {
        int Anticipate : 6;

        float getAnticipate() const { return Anticipate / static_cast<float>(kFullStick); }
    } GateCmd;
    struct {
        unsigned int Continue : 1;
    } LessonWaitCmd;
    unsigned int Data[1]; // all of it, to compare

    // Descriptive name: hits the rider on one side, -1 left or 1 right.
    void setAttack(int side) { CruiseCmd.ShoveSide = side; }

    bool operator!=(const tControlCmd& cmd) const
    {
        for (int i = 0; i < 1; i++) {
            if (Data[i] != cmd.Data[i]) {
                return true;
            }
        }
        return false;
    }
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDERCMD_H */
