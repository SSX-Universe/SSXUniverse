// Copied from SSX 3 (the decomp's src/replay/replaycache.h).
#ifndef REPLAY_REPLAYCACHE_H
#define REPLAY_REPLAYCACHE_H

#include "common.h"

namespace ssx::online::ssx3::game {

// The commands share their first field: how many frames the command lasts (names from the PSP build).
struct tVoidCmd { // size 0x4
    unsigned int Count : 12;
};

struct tCruiseCmd { // size 0x8
    unsigned int Count : 12;
    unsigned int Reset : 1;
    unsigned int Handplant : 1;
    unsigned int JumpPressed : 1;
    unsigned int JumpHeld : 1;
    unsigned int BoostPressed : 1;
    unsigned int BoostHeld : 1;
    unsigned int AttackLeft : 1;
    unsigned int AttackRight : 1;
    int CruiseTurn : 6;
    int CruiseCrouch : 6;
    int CruiseBrake : 6;
    int BoardPress : 6;

    float getCruiseTurn() const { return CruiseTurn * (1.0f / 31.0f); } // PSP names
    float getCruiseCrouch() const { return CruiseCrouch * (1.0f / 31.0f); }
    float getCruiseBrake() const { return CruiseBrake * (1.0f / 31.0f); }
    float getBoardPress() const { return BoardPress * (1.0f / 31.0f); }
    void setCruiseTurn(float turn) { CruiseTurn = static_cast<int>(turn * 31.0f); } // PSP name
    void setCruiseCrouch(float crouch) { CruiseCrouch = static_cast<int>(crouch * 31.0f); }
    void setCruiseBrake(float brake) { CruiseBrake = static_cast<int>(brake * 31.0f); } // PSP name
    void setBoardPress(float press) { BoardPress = static_cast<int>(press * 31.0f); } // PSP name
};

// One recorded control command. Size 0x8; only the variants decompiled code uses are declared.
union tControlCmd {
    tCruiseCmd CruiseCmd;
    tVoidCmd VoidCmd;
};

} // namespace ssx::online::ssx3::game

#endif /* REPLAY_REPLAYCACHE_H */
