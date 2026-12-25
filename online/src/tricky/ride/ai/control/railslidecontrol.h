// Copied from SSX Tricky's decomp (ai/control/railslidecontrol.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_CONTROL_RAILSLIDECONTROL_H
#define RIDE_AI_CONTROL_RAILSLIDECONTROL_H

#include "riding.h"

namespace ssx::online::tricky::ride {
class cBoarder;

// What ai/control/railslidecontrol gives other files; the class is in ai/boarderhandler.h.

// Descriptive name: called when a rider gets on a rail, at the start and the end of each quarter turn on it, and when they
// leave it. Empty.
void onRailslideChange(cBoarder* rider);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_CONTROL_RAILSLIDECONTROL_H */
