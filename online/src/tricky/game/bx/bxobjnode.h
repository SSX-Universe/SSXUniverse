// Copied from SSX Tricky's decomp (bx/bxobjnode.h): changed only to run in SSX Online (// ONLINE:); the kinds of nodes only.
#ifndef BX_BXOBJNODE_H
#define BX_BXOBJNODE_H

#include "common.h"

namespace ssx::online::tricky::game {
// The types of object node: what a script's command asks for and what a replay frame stores. The type's name and the prefix are
// SSX 3's (its numbers differ), the names are the classes'. The ones with 0x100 are the animated objects.
enum tObjNodeType {
    ATYPE_ROLLER = 0,
    ATYPE_DEBOUNCE = 2,
    ATYPE_DEAD = 5,
    ATYPE_COUNTER = 6,
    ATYPE_BOOST = 7,
    ATYPE_TIMER = 8,
    ATYPE_RAIL = 9,
    ATYPE_UVSCROLL = 10,
    ATYPE_TEXFLIP = 11,
    ATYPE_FENCE = 12,
    ATYPE_FLAG = 13,
    ATYPE_CRACKED = 14,
    ATYPE_LAPBOOST = 15,
    ATYPE_RANDOMBOOST = 16,
    ATYPE_CROWDBOX = 17,
    ATYPE_ZBOOST = 18,
    ATYPE_UVSCROLLTEXFLIP = 19,
    ATYPE_MESHANIM = 20,
    ATYPE_TRICKTRIGGER = 21,
    ATYPE_PARTICLE = 22,
    ATYPE_MOVIE = 23,
    ATYPE_TUBEENDBOOST = 24,
    ATYPE_ANIMOBJECT = 0x100,
    ATYPE_ANIMDELTA = 0x101,
    ATYPE_ANIMCOMBO = 0x102,
    ATYPE_ANIMTEXFLIP = 0x103,
    ATYPE_CAMERA = 1000,
    ATYPE_SCRIPT = 1001,
    ATYPE_SPLINEPATH = 1002,
    ATYPE_EMITTER = 1003,
    ATYPE_COLLIDEEMITTER = 1004,
    ATYPE_RAILMAN = 1005,
    ATYPE_RESTORE = 1006,
    ATYPE_BOARDER = 1007,
};

} // namespace ssx::online::tricky::game

#endif /* BX_BXOBJNODE_H */
