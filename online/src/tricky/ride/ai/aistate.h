// Copied from SSX Tricky's decomp (ai/aistatehandler.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_AISTATE_H
#define RIDE_AI_AISTATE_H

#include "riding.h"

namespace ssx::online::tricky::ride {
class cAI;

// ONLINE: cRaceHandler's, of which this is all that is needed.
// Every sixth tick puts the riders in order, and says how far each computer rider may be ahead of a player or behind.
void UpdateRankingPlacement(cAI& ai);
void UpdateGroupAI(cAI& ai);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_AISTATE_H */
