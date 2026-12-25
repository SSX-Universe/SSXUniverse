// Copied from SSX Tricky's decomp (intersect/bxtree.cpp): changed only to run in SSX Online (// ONLINE:); the loading of a tree, and going through its leaves.
#include "common.h"
#include "intersect/bxtree.h"

namespace ssx::online::tricky::game {
// Points the tree at its packed data: two sizes, the header fields, then the levels and the compressed tree.
int bxSphereTree::Load(unsigned char* data, int treeID)
{
    if (data == 0) {
        return 0;
    }
    treeInfo = &staticInfo;
    treeInfo->treeID = treeID;
    treeInfo->refCount = 1;
    treeInfo->lastBufID = 0;
    int compressedSize;
    int bitSize;
    memcpy(&compressedSize, data, 4);
    memcpy(&bitSize, data + 4, 4);
    memcpy(&treeInfo->isCompressed, data + 8, 4);
    memcpy(&treeInfo->depth, data + 0xC, 4);
    memcpy(&treeInfo->rootCenter, data + 0x10, sizeof(t3Vector));
    memcpy(&treeInfo->centerOfMass, data + 0x1C, sizeof(t3Vector));
    memcpy(&treeInfo->momentOfInertia, data + 0x28, sizeof(treeInfo->momentOfInertia));
    memcpy(&treeInfo->invMomentOfInertia, data + 0x4C, sizeof(treeInfo->invMomentOfInertia));
    // One cursor walks the variable part: the levels, the compressed tree, then to the end of the data.
    unsigned char* cursor = data + 0x70;
    treeInfo->levels = ps2_ptr_cast<tLevel*>(cursor);
    cursor += (treeInfo->depth + 1) * sizeof(tLevel);
    treeInfo->cmpTree = cursor;
    cursor += bitSize;
    cursor += compressedSize;
    PlainSize = compressedSize + bitSize; // ONLINE
    if (treeInfo->isCompressed) {
        treeInfo->bitTree = 0;
    } else {
        treeInfo->bitTree = treeInfo->cmpTree;
    }
    transCenter = t4Vector(treeInfo->rootCenter, 1.0f);
    return cursor - data;
}

// Debug drawing: walks the tree down to the given depth and draws each leaf's sphere (green) at its centre.
void bxSphereTree::drawLeaves(int depth, const t4Vector& center, int level, int node, int size, const unsigned char* bits, tLeaf leaf, void* context)
{
    // ONLINE: bits is the unpacked tree and size how many nodes it has; one without any below it is a leaf, as isSphereCollision has it.
    if (node < 0 || node >= size) {
        return;
    }
    if (level < depth && bits[node]) {
        float offset = treeInfo->levels[level + 1].cenOffset;
        for (int i = 0; i < 8; i++) {
            if ((bits[node] >> i) & 1) {
                t4Vector childCenter = center + axis[i] * offset;
                drawLeaves(depth, childCenter, level + 1, node + (i + 1) * treeInfo->levels[level].indexOffset, size, bits, leaf, context);
            }
        }
    } else {
        leaf(context, center, treeInfo->levels[level].radius); // ONLINE: to whoever asks for them
    }
}

// intersect/treedef.cpp: the corners of a cube.
const t4Vector bxSphereTree::axis[8] = {
    t4Vector(-1.0f, -1.0f, -1.0f, 0.0f), t4Vector(-1.0f, -1.0f, 1.0f, 0.0f),
    t4Vector(-1.0f, 1.0f, -1.0f, 0.0f), t4Vector(-1.0f, 1.0f, 1.0f, 0.0f),
    t4Vector(1.0f, -1.0f, -1.0f, 0.0f), t4Vector(1.0f, -1.0f, 1.0f, 0.0f),
    t4Vector(1.0f, 1.0f, -1.0f, 0.0f), t4Vector(1.0f, 1.0f, 1.0f, 0.0f),
};

} // namespace ssx::online::tricky::game
