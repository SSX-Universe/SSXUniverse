// Copied from SSX Tricky's decomp (intersect/tree.h): changed only to run in SSX Online (// ONLINE:); a tree's data only.
#ifndef INTERSECT_TREE_H
#define INTERSECT_TREE_H

#include "common.h"
#include "math/matrix3.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {
// Unpacks a run-length encoded tree into dest; returns the unpacked size.
// ONLINE: writes no more than room bytes, and gives 0 for a tree that has more.
int sphTreeUnRLE(unsigned char* dest, unsigned char* src, int room);

// One level of a sphere tree. Size 0xC.
struct tLevel {
    /* 0x0 */ float radius;
    /* 0x4 */ float cenOffset;
    /* 0x8 */ int indexOffset;
};

// A sphere tree's shared data. Size 0x80.
struct tSphTreeInfo {
    /* 0x00 */ int treeID;
    /* 0x04 */ int lastBufID;
    /* 0x08 */ int isCompressed;
    /* 0x0C */ int depth;
    /* 0x10 */ int refCount;
    /* 0x14 */ t3Vector rootCenter;
    /* 0x20 */ ps2::ptr32<tLevel> levels;
    /* 0x24 */ ps2::ptr32<unsigned char> cmpTree;
    /* 0x28 */ ps2::ptr32<unsigned char> bitTree;
    /* 0x2C */ t3Vector centerOfMass;
    /* 0x38 */ t3Matrix momentOfInertia;
    /* 0x5C */ t3Matrix invMomentOfInertia;
};

} // namespace ssx::online::tricky::game

#endif /* INTERSECT_TREE_H */
