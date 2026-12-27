// Copied from SSX (2000)'s decomp (replay/recordheader.h): changed only to run in SSX Online (// ONLINE:); the replay itself is left out.
#ifndef REPLAY_RECORDHEADER_H
#define REPLAY_RECORDHEADER_H

#include "common.h"

namespace ssx::online::ssx1::game {
// What every saved state begins with. Nothing saves them here.
class cReplayRecordHeader {
public:
    /* 0x00 */ int StateMarker;
    /* 0x04 */ int StateSize;
};

} // namespace ssx::online::ssx1::game

#endif /* REPLAY_RECORDHEADER_H */
