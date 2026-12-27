// Copied from SSX (2000)'s decomp (object/nodesignals.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_NODESIGNALS_H
#define OBJECT_NODESIGNALS_H

#include "common.h"

namespace ssx::online::ssx1::game {
// The signals that scripts and scenes send to an instance's node (cControllerNode::signal). The numbers mean something else to
// each kind of node. Descriptive file name.

// Descriptive names: what a script can tell every node (cControllerNode::signal).
enum tNodeSignal {
    kNodeSignal_Start = 7, // the instance's emitters and spline path go on
    kNodeSignal_Stop = 8,
};

// Descriptive names: how a counter node counts.
enum tCounterSignal {
    kCounterSignal_CountOnce = 1, // each number once
    kCounterSignal_CountInOrder = 2, // and only after the number before it
    kCounterSignal_Count = 3,
};

// Descriptive names: the signals that the animated nodes know.
enum tAnimSignal {
    kAnimSignal_Delay = 1,   // wait for some seconds
    kAnimSignal_Advance = 2, // play some more frames (cAnimDeltaNode)
    kAnimSignal_Combo = 3,   // go over to the second animation (cAnimComboNode)
    kAnimSignal_SetTime = 4, // go to a frame
};

// Descriptive names: what the nodes of object/railmannode.h know besides.
enum tTimerSignal { kTimerSignal_SetTime = 1 };
enum tRailSignal { kRailSignal_Off = 0, kRailSignal_On = 1 };
enum tBoostSignal { kBoostSignal_Restart = 1 };
enum tUVScrollSignal {
    kUVScrollSignal_SetSpeedU = 1,
    kUVScrollSignal_SetSpeedV = 2,
    kUVScrollSignal_SetTimeOn = 3,
    kUVScrollSignal_SetTimeOff = 4,
    kUVScrollSignal_SetU = 5,
    kUVScrollSignal_SetV = 6,
};
enum tTexFlipSignal {
    kTexFlipSignal_SetSpeed = 1,
    kTexFlipSignal_SetTexture = 2,
    kTexFlipSignal_NextTexture = 3,
};
enum tUVScrollTexFlipSignal {
    kUVScrollTexFlipSignal_SetSpeed = 21,
    kUVScrollTexFlipSignal_SetTexture = 22,
    kUVScrollTexFlipSignal_NextTexture = 23,
};
enum tCrackedSignal { kCrackedSignal_SetLife = 1, kCrackedSignal_SetStrength = 2 };
enum tCrowdBoxSignal { kCrowdBoxSignal_Start = 1 };
enum tParticleSignal { kParticleSignal_SetTime = 1 };

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_NODESIGNALS_H */
