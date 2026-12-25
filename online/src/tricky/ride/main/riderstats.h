// Copied from SSX Tricky's decomp (main/riderstats.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_MAIN_RIDERSTATS_H
#define RIDE_MAIN_RIDERSTATS_H

#include "riding.h"

namespace ssx::online::tricky::ride {
// Descriptive names: the columns of kTrickInputs.
enum tTrickInputColumn {
    kTrickCol_Input = 0, // the grab the player asks for, an eInputStates
    kTrickCol_Grab = 1, // and its animations
    kTrickCol_Tweak = 2,
    kTrickCol_Uber = 3, // kAID_Invalid for a grab without one
    kNumTrickCols = 4,

    kNumTrickRows = 15 // the grabs of one trick set
};
// Descriptive name: the trick inputs, by trick set and board kind. The first four grabs of each are the basic ones.
extern int kTrickInputs[12][3][kNumTrickRows][kNumTrickCols];

} // namespace ssx::online::tricky::ride

#endif /* RIDE_MAIN_RIDERSTATS_H */
