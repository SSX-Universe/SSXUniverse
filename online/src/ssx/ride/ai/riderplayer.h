// Copied from SSX (2000)'s decomp (ai/riderplayer.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_RIDERPLAYER_H
#define RIDE1_AI_RIDERPLAYER_H

#include "riding.h"
#include "math/eamath.h"
#include "ai/boarderanim.h"

namespace ssx::online::ssx1::ride {
// What the rider's controls and motions use of objects that other units declare (descriptive file name).

class cBoarder;
class cSkelSequenceList;

int removeExtraClips(cSkelSequenceList* clips);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_RIDERPLAYER_H */
