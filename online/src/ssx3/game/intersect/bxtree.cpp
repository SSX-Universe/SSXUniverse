// Copied from SSX 3 (the decomp's src/intersect/bxtree.cpp).
#include "common.h"
#include "outside.h"
#include "eamath.h"
#include "intersect/tree.h"
#include "intersect/riderspheretree.h"
#include "render/graphicsman.h"
#include "argb.h"

namespace ssx::online::ssx3::game {

// Copies the transform and the info block, which treeInfo is pointed at; the scale, worst case and sort
// axes aren't copied.
bxSphereTree& bxSphereTree::operator=(const bxSphereTree& other)
{
    for (int i = 0; i < 8; i++) {
        axis[i] = other.axis[i];
    }
    transCenter = other.transCenter;
    staticInfo = other.staticInfo;
    treeInfo = &staticInfo;
    return *this;
}

// Points the tree at its packed data: two sizes, the header fields, then the levels and the compressed tree.
int bxSphereTree::Load(unsigned char* data, int treeID)
{
    if (data == 0) {
        return 0;
    }
    staticInfo.treeID = treeID;
    staticInfo.lastBufID = 0;
    treeInfo = &staticInfo;
    staticInfo.refCount = 1;
    int compressedSize;
    int bitSize;
    MEM_copy(&compressedSize, data, 4);
    MEM_copy(&bitSize, data + 4, 4);
    MEM_copy(&treeInfo->isCompressed, data + 8, 4);
    MEM_copy(&treeInfo->depth, data + 0xC, 4);
    MEM_copy(&treeInfo->rootCenter, data + 0x10, sizeof(t3Vector));
    MEM_copy(&treeInfo->centerOfMass, data + 0x1C, sizeof(t3Vector));
    MEM_copy(treeInfo->momentOfInertia, data + 0x28, sizeof(treeInfo->momentOfInertia));
    MEM_copy(treeInfo->invMomentOfInertia, data + 0x4C, sizeof(treeInfo->invMomentOfInertia));
    // One cursor walks the variable part: the levels, the compressed tree, then to the end of the data.
    unsigned char* cursor = data + 0x70;
    treeInfo->levels = reinterpret_cast<tLevel*>(cursor);
    cursor += (treeInfo->depth + 1) * sizeof(tLevel);
    treeInfo->cmpTree = cursor;
    cursor += bitSize;
    cursor += compressedSize;
    if (treeInfo->isCompressed) {
        treeInfo->bitTree = 0;
    } else {
        treeInfo->bitTree = treeInfo->cmpTree;
    }
    t4Vector center;
    center.x = treeInfo->rootCenter.x;
    center.y = treeInfo->rootCenter.y;
    center.z = treeInfo->rootCenter.z;
    center.w = 1.0f;
    transCenter = center;
    return cursor - data;
}

bool bxSphereTree::IsRiderTreeCollision(const cRiderSphereTree* rider, t4Vector& hitPos, t4Vector& hitNorm)
{
    decompressTree();
    if (!isSphereCollision(rider->boundCen, rider->boundRad, transCenter, 0, 0, hitPos, hitNorm)) {
        return false;
    }
    if (rider->listLen == 0) {
        return true;
    }
    for (int i = 0; i < rider->listLen; i++) {
        if (isSphereCollision(rider->sphList[i].cen, rider->sphList[i].rad, transCenter, 0, 0, hitPos, hitNorm)) {
            return true;
        }
    }
    return false;
}

// IsTriCollision against the side of the triangle the tree's centre is on.
bool bxSphereTree::Is2SidedTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c,
                                        const t4Vector& normal, t4Vector& hitPos, t4Vector& hitNorm)
{
    float dist = normal * (transCenter - a);
    if (EA::Math::fAbs(dist) > GetRadius()) {
        return false;
    }
    if (dist < 0.0f) {
        return IsTriCollision(a, b, c, normal * -1.0f, hitPos, hitNorm);
    }
    return IsTriCollision(a, b, c, normal, hitPos, hitNorm);
}

// Draws the tree's leaf spheres (debug).
void bxSphereTree::Draw()
{
    decompressTree();
    drawLeaves(treeInfo->depth, transCenter, 0, 0);
}

// Debug drawing: walks the tree down to the given depth and draws each leaf's sphere (green) at its centre.
void bxSphereTree::drawLeaves(int depth, const t4Vector& center, int level, int node)
{
    if (level < depth) {
        float offset = treeInfo->levels[level + 1].cenOffset;
        for (int i = 0; i < 8; i++) {
            if ((treeInfo->bitTree[node] >> i) & 1) {
                t4Vector childCenter = center + axis[i] * offset;
                drawLeaves(depth, childCenter, level + 1, node + (i + 1) * treeInfo->levels[level].indexOffset);
            }
        }
    } else {
        cGraphicsMan::getGraphicsMan()->DrawSphere(center, treeInfo->levels[level].radius * scale, tARGB(1.0f, 0.0f, 1.0f, 0.0f), 4);
    }
}

} // namespace ssx::online::ssx3::game
