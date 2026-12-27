// Copied from SSX (2000)'s decomp (intersect/bxtree.h): changed only to run in SSX Online (// ONLINE:); without the tests, which the ride has its own for.
#ifndef INTERSECT_BXTREE_H
#define INTERSECT_BXTREE_H

#include "intersect/tree.h"

namespace ssx::online::ssx1::game {
// A sphere tree with its own copy of the tree's information.
class bxSphereTree {
public:
    // Reads the tree from data; returns the number of bytes read (0 if data is null).
    int Load(unsigned char* data, int treeID);
    // ONLINE: what the game drew its leaves with (debug) hands them out.
    typedef void (*tLeaf)(void* context, const t4Vector& center, float radius);
    void drawLeaves(int depth, const t4Vector& center, int level, int node, int size, const unsigned char* bits, tLeaf leaf, void* context);

    ps2::ptr32<tSphTreeInfo> treeInfo; // SphereTree has these two and axis
    t4Vector transCenter;
    static const t4Vector axis[8]; // ONLINE: never turned, so the starting ones
    /* 0xD0 */ tSphTreeInfo staticInfo;
    int PlainSize; // ONLINE: how many bytes the tree has in the file
};

} // namespace ssx::online::ssx1::game

#endif /* INTERSECT_BXTREE_H */
