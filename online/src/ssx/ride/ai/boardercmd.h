// Copied from SSX (2000)'s decomp (ai/boardercmd.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_BOARDERCMD_H
#define RIDE1_AI_BOARDERCMD_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// Descriptive file name (the real one isn't known).

// Descriptive name: a stick pushed all the way, in a tControlCmd.
enum  {
    kFullStick = 31,
};

// What the player's pad or the computer tells a rider to do in one frame. getControlCmd fills in the struct of the control the
// rider is in, and that control reads it; cReplayCache records it. The type's name is SSX 3's; the members have the names of the
// controls the player has for them (eInputStates, eInputAxes), or SSX Tricky's. Turns and the like go from -kFullStick to
// kFullStick and the getters return them as -1 to 1; late spins and flips are -1, 0 or 1. The flags that have getters are read
// as ints: retail shifts them out of the word with an arithmetic shift.
union tControlCmd {
    // Also for the bump, the jump, the landings, riding fakie and coming out of the gate.
    struct {
        unsigned int Reset : 1;
        unsigned int JumpPressed : 1;
        unsigned int JumpHeld : 1;
        unsigned int AutoPop : 1; // winds up and jumps by itself
        unsigned int BoostHeld : 1;
        unsigned int BoostPressed : 1;
        unsigned int ShoveLeft : 1;
        unsigned int ShoveRight : 1;
        int CruiseTurn : 6;
        int CruiseCrouch : 6;
        int CruiseBrake : 6;

        float getCruiseTurn() const { return CruiseTurn / 31.0f; }
        float getCruiseCrouch() const { return CruiseCrouch / 31.0f; }
        float getCruiseBrake() const { return CruiseBrake / 31.0f; }
        int getAutoPop() const { return (*ps2_ptr_cast<const int*>(this) >> 3) & 1; }
        int getBoostHeld() const { return (*ps2_ptr_cast<const int*>(this) >> 4) & 1; }
        int getBoostPressed() const { return (*ps2_ptr_cast<const int*>(this) >> 5) & 1; }
        int getShoveLeft() const { return (*ps2_ptr_cast<const int*>(this) >> 6) & 1; }
        int getShoveRight() const { return (*ps2_ptr_cast<const int*>(this) >> 7) & 1; }
    } CruiseCmd;
    struct {
        unsigned int Reset : 1;
        unsigned int JumpPressed : 1;
        unsigned int JumpHeld : 1;
        unsigned int AutoPop : 1;
        unsigned int SpinMode : 1; // RailBalance turns the rider on the rail
        unsigned int BoostHeld : 1;
        int RailBalance : 6;
        int CruiseCrouch : 6;
        int RailSpin : 6;

        float getRailBalance() const { return RailBalance / 31.0f; }
        float getCruiseCrouch() const { return CruiseCrouch / 31.0f; }
        float getRailSpin() const { return RailSpin / 31.0f; }
        int getAutoPop() const { return (*ps2_ptr_cast<const int*>(this) >> 3) & 1; }
        int getBoostHeld() const { return (*ps2_ptr_cast<const int*>(this) >> 5) & 1; }
    } RailslideCmd;
    struct {
        unsigned int Reset : 1;
        unsigned int JumpHeld : 1;
        unsigned int JumpAbort : 1;
        unsigned int BoostHeld : 1;
        int PrewindSpin : 6;
        int PrewindFlip : 6;
        int PrewindTurn : 6;

        float getPrewindSpin() const { return PrewindSpin / 31.0f; }
        float getPrewindFlip() const { return PrewindFlip / 31.0f; }
        float getPrewindTurn() const { return PrewindTurn / 31.0f; }
        int getBoostHeld() const { return (*ps2_ptr_cast<const int*>(this) >> 3) & 1; }
    } PrewindCmd;
    struct {
        unsigned int GrabPressed : 1; // any grab
        unsigned int Reset : 1;
        int CruiseCrouch : 6;
        int CruiseTurn : 6;
        int PrewindSpin : 6;
        int PrewindFlip : 6;

        float getCruiseCrouch() const { return CruiseCrouch / 31.0f; }
        float getCruiseTurn() const { return CruiseTurn / 31.0f; }
        float getPrewindSpin() const { return PrewindSpin / 31.0f; }
        float getPrewindFlip() const { return PrewindFlip / 31.0f; }
    } NaturalAirCmd;
    struct {
        unsigned int GrabID : 8; // the grab held, kIS_CanadianBacon to kIS_NoGrab
        unsigned int Reset : 1;
        unsigned int Tweak : 1;
        unsigned int LateSpinMode : 1; // Spin and Flip make a late spin, not LateSpin and LateFlip
        unsigned int RandomGrab : 1;
        int Spin : 6;
        int Flip : 6;
        int LateSpin : 2;
        int LateFlip : 2;

        float getSpin() const { return Spin / 31.0f; }
        float getFlip() const { return Flip / 31.0f; }
        int getTweak() const { return (*ps2_ptr_cast<const int*>(this) >> 9) & 1; }
    } SpinCmd;
    // Descriptive name: for CS_Air.
    struct {
        unsigned int GrabID : 8;
        unsigned int Reset : 1;
        unsigned int Tweak : 1;
        unsigned int LateSpinMode : 1; // AirTurn and AirTilt start a late spin, not LateSpin and LateFlip
        unsigned int ShoveLeft : 1;
        unsigned int ShoveRight : 1;
        unsigned int RandomGrab : 1;
        int AirTurn : 6;
        int AirTilt : 6;
        int LateSpin : 2;
        int LateFlip : 2;

        float getAirTurn() const { return AirTurn / 31.0f; }
        float getAirTilt() const { return AirTilt / 31.0f; }
        int getTweak() const { return (*ps2_ptr_cast<const int*>(this) >> 9) & 1; }
        int getShoveLeft() const { return (*ps2_ptr_cast<const int*>(this) >> 11) & 1; }
        int getShoveRight() const { return (*ps2_ptr_cast<const int*>(this) >> 12) & 1; }
    } AirCmd;
    struct {
        unsigned int Reset : 1;
        int AirTurn : 6;
        int AirTilt : 6;

        float getAirTurn() const { return AirTurn / 31.0f; }
        float getAirTilt() const { return AirTilt / 31.0f; }
    } WipeoutCmd;
    struct {
        int Anticipate : 6;

        float getAnticipate() const { return Anticipate / 31.0f; }
    } GateCmd;
    struct {
        unsigned int Continue : 1;
    } LessonWaitCmd;
    unsigned int Data[1]; // all of it, to compare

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
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_BOARDERCMD_H */
