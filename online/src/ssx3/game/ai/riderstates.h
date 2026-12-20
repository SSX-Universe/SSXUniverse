// Copied from SSX 3 (the decomp's src/ai/riderstates.h).
#ifndef AI_RIDERSTATES_H
#define AI_RIDERSTATES_H

namespace ssx::online::ssx3::game {

// The rider's motion and control states, apart from cRiderHandler so that rider.h and the motion and control
// classes can use them without including riderhandler.h (which needs a complete cRider).

enum eMotionState {
    MS_Ground = 0,
    MS_Air = 1,
    MS_Wipeout = 2,
    MS_Static = 3,
    MS_Railslide = 4,
    MS_Handplant = 5,
    MS_Num = 6,
};

enum eControlState {
    CS_Cruise = 0,
    CS_BoardPress = 1,
    CS_Prewind = 2,
    CS_Bump = 3,
    CS_NaturalAir = 4,
    CS_Spin = 5,
    CS_Gate = 6,
    CS_Railslide = 7,
    CS_Wipeout = 8,
    CS_Reset = 9,
    CS_FinishLine = 10,
    CS_Handplant = 11,
    CS_UberGrind = 12,
    CS_Void = 13,
    CS_Num = 14,
};

// One name per eControlState (PSP name).
extern const char* const ControlStateNames[];
// One name per eMotionState: a file-static array in the PSP build (no symbol), 0x18 bytes before ControlStateNames.
extern const char* D_00459D70[];

} // namespace ssx::online::ssx3::game

#endif /* AI_RIDERSTATES_H */
