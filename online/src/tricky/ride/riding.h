// What every file here starts with. This file is ours: the riding is in a namespace of its own over the copies in ../game,
// some of which are only a part of what the game has under the same name (a course's `cBoarder` is just somebody to touch).
#ifndef RIDE_RIDING_H
#define RIDE_RIDING_H

#include "common.h"
#include "math/vector.h"
#include "ps2/tick.h"

#include <stdlib.h>

namespace ssx::online::tricky::ride {
using namespace game;

inline void MEM_fill(void* dest, unsigned int value, size_t count) { memset(dest, static_cast<int>(value & 0xFF), count); }
inline void MEM_copy(void* dest, const void* source, size_t count) { memcpy(dest, source, count); }

// From main/gamedata.h, for the headers that need it before that one.
enum tRiderId {
    RIDER_NONE = -1,
    RIDER_EDDIE,
    RIDER_KAORI,
    RIDER_LUTHER,
    RIDER_MAC,
    RIDER_MOBY,
    RIDER_ZOE,
    RIDER_JP,
    RIDER_ELISE,
    RIDER_PSYMON,
    RIDER_SEEIAH,
    RIDER_BRODI,
    RIDER_MARISOL,
    RIDER_COUNT
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_RIDING_H */
