// Copied from SSX 3 (the decomp's src/intersect/tree.cpp).
#include "common.h"
#include "intersect/tree.h"
#include "intersect/worldinttypes.h"
#include "outside.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// The eight starting axes (PSP name).
extern const t4Vector gSphTreeAlignAxis[8];
// Shell sort gap sizes (unnamed; see docs/unnamed_symbols.md).

bool gIsBoxSphereInt(const t3Vector& boxMin, const t3Vector& boxMax, const t4Vector& center, float radius,
                     t4Vector& normal, t4Vector& dir, float& distance);
void BXSORT_shell(int num, int* keys, int* values);

// The shell sort gaps sortKeys steps through.
int kShellSortGaps[] = {
    1, 4, 13, 40, 121, 364, 1093,
    3280, 9841, 29524, 88573, 265720, 797161, 2147483647
};

unsigned char** SphereTree::buffers = 0;
int* SphereTree::bufID = 0;
int SphereTree::bufNum = 0;
int SphereTree::bufPtr = 0;
unsigned char** SphereTree::bigBuffers = 0;
int* SphereTree::bigBufID = 0;
int SphereTree::bigBufNum = 0;
int SphereTree::bigBufPtr = 0;
int SphereTree::bigBufDepth = 0;

SphereTree::SphereTree()
{
    treeInfo = 0;
    init();
}

void SphereTree::init()
{
    for (int i = 0; i < 8; i++) {
        axis[i] = gSphTreeAlignAxis[i];
    }
    transCenter = t4Vector::Origin;
    scale = 1.0f;
}

// The root sphere's radius, scaled.
float SphereTree::GetRadius() const
{
    return treeInfo->levels->radius * scale;
}

// Half the radius of the deepest level, scaled.
float SphereTree::GetResolution() const
{
    return treeInfo->levels[treeInfo->depth].radius * scale * 0.5f;
}

// Puts the centre at the root centre plus the offset.
void SphereTree::AddOffset(const t4Vector& offset)
{
    transCenter = t4Vector(treeInfo->rootCenter, 1.0f) + offset;
}

void SphereTree::MoveOffset(const t4Vector& offset)
{
    transCenter += offset;
}

// Like TransformRel, but from the starting axes and the root centre.
void SphereTree::TransformAbs(const t4Matrix& matrix, float s)
{
    for (int i = 0; i < 4; i++) {
        axis[i] = matrix * (gSphTreeAlignAxis[i] * s);
        axis[7 - i] = axis[i] * -1.0f;
    }
    const t3Vector& center = treeInfo->rootCenter;
    transCenter = matrix * t4Vector(t3Vector(center.x * s, center.y * s, center.z * s), 1.0f);
    scale = s;
}

// 99.32%: f0/f1 swapped in the tail (docs/problematic_functions.md).
// Rotates the first four axes by the matrix, mirrors them into the other four, then moves the centre.
void SphereTree::TransformRel(const t4Matrix& matrix, float s)
{
    for (int i = 0; i < 4; i++) {
        axis[i] = (matrix * axis[i]) * s;
        axis[7 - i] = axis[i] * -1.0f;
    }
    t4Vector result;
    {
        t4Vector center = matrix * transCenter;
        t4Vector factor;
        factor.x = s;
        factor.y = s;
        factor.z = s;
        factor.w = 1.0f;
        result.x = center.x * factor.x;
        result.y = center.y * factor.y;
        result.z = center.z * factor.z;
        result.w = center.w;
    }
    transCenter = result;
    scale *= s;
}

bool SphereTree::IsSphereCollision(const t4Vector& center, float radius, t4Vector& hitPos, t4Vector& hitNorm)
{
    decompressTree();
    return isSphereCollision(center, radius, transCenter, 0, 0, hitPos, hitNorm);
}

bool SphereTree::IsBoxCollision(const t3Vector& boxMin, const t3Vector& boxMax, t4Vector& hitPos, t4Vector& hitNorm)
{
    decompressTree();
    return isBoxCollision(boxMin, boxMax, transCenter, 0, 0, hitPos, hitNorm);
}

bool SphereTree::IsPlaneCollision(const t4Vector& plane, t4Vector& hitPos, t4Vector& hitNorm)
{
    decompressTree();
    t4Vector direction;
    t4Vector normal = plane;
    normal.w = 0.0f;
    direction = normal;
    populateSortAxis(direction);
    worstCase = 0.0f;
    checkPlaneCollision(plane, transCenter, 0, 0, hitPos, hitNorm);
    return worstCase < 0.0f;
}

bool SphereTree::IsTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& normal,
                                t4Vector& hitPos, t4Vector& hitNorm)
{
    decompressTree();
    populateSortAxis(normal);
    worstCase = 0.0f;
    checkTriCollision(a, b, c, normal, transCenter, 0, 0, hitPos, hitNorm);
    return worstCase < 0.0f;
}

bool SphereTree::IsTreeCollision(SphereTree& other, t4Vector& hitPos, t4Vector& hitNorm)
{
    decompressTree();
    other.decompressTree();
    return isTreeCollision(other, transCenter, 0, 0, hitPos, hitNorm);
}

// Walks this tree's nodes, testing each child sphere against the other tree.
bool SphereTree::isTreeCollision(const SphereTree& other, const t4Vector& nodeCenter, int level, int node,
                                 t4Vector& hitPos, t4Vector& hitNorm) const
{
    unsigned char bits = treeInfo->bitTree[node];
    if (level < treeInfo->depth && level < 4 && bits) {
        float offset = treeInfo->levels[level + 1].cenOffset;
        for (int i = 0; i < 8; i++) {
            if ((bits >> i) & 1) {
                t4Vector childCenter;
                childCenter = nodeCenter + axis[i] * offset;
                if (other.isSphereCollision(childCenter, treeInfo->levels[level].radius * scale, other.transCenter, 0, 0,
                                            hitPos, hitNorm)) {
                    if (isTreeCollision(other, childCenter, level + 1, node + (i + 1) * treeInfo->levels[level].indexOffset,
                                        hitPos, hitNorm)) {
                        return true;
                    }
                }
            }
        }
        return false;
    }
    return true;
}

// Tests the sphere against this node. A leaf in contact sets hitPos to the overlap vector and hitNorm to the
// contact point (PSP names overlap and loc).
// 87.30%: scheduling around the vector.h asm (docs/problematic_functions.md).
bool SphereTree::isSphereCollision(const t4Vector& center, float radius, const t4Vector& nodeCenter, int level,
                                   int node, t4Vector& hitPos, t4Vector& hitNorm) const
{
    float sum = radius + treeInfo->levels[level].radius * scale;
    t4Vector delta = center - nodeCenter;
    float distSq = delta * delta;
    if (distSq < sum * sum) {
        float distance;
        unsigned char bits = treeInfo->bitTree[node];
        if (level < treeInfo->depth && bits) {
            distance = treeInfo->levels[level + 1].cenOffset;
            for (int i = 0; i < 8; i++) {
                if ((bits >> i) & 1) {
                    t4Vector childCenter = nodeCenter + axis[i] * distance;
                    if (isSphereCollision(center, radius, childCenter, level + 1,
                                          (i + 1) * treeInfo->levels[level].indexOffset + node, hitPos, hitNorm)) {
                        return true;
                    }
                }
            }
            return false;
        }
        t4Vector dir = !delta;
        distance = sum - EA::Math::fSqrt(distSq);
        hitPos = dir * distance;
        hitNorm = center - dir * (radius - distance);
        return true;
    }
    return false;
}

bool SphereTree::isBoxCollision(const t3Vector& boxMin, const t3Vector& boxMax, const t4Vector& nodeCenter, int level,
                                int node, t4Vector& hitPos, t4Vector& hitNorm) const
{
    t4Vector normal;
    t4Vector dir;
    float distance;
    if (!gIsBoxSphereInt(boxMin, boxMax, nodeCenter, treeInfo->levels[level].radius * scale, normal, dir, distance)) {
        return false;
    }
    unsigned char bits = treeInfo->bitTree[node];
    if (level < treeInfo->depth && bits) {
        float offset = treeInfo->levels[level + 1].cenOffset;
        for (int i = 0; i < 8; i++) {
            if ((bits >> i) & 1) {
                t4Vector childCenter = nodeCenter + axis[i] * offset;
                if (isBoxCollision(boxMin, boxMax, childCenter, level + 1,
                                   (i + 1) * treeInfo->levels[level].indexOffset + node, hitPos, hitNorm)) {
                    return true;
                }
            }
        }
        return false;
    }
    hitNorm = normal;
    hitPos = dir * distance;
    return true;
}

void SphereTree::checkPlaneCollision(const t4Vector& plane, const t4Vector& nodeCenter, int level, int node,
                                     t4Vector& hitPos, t4Vector& hitNorm)
{
    float planeDist = plane * nodeCenter;
    float nodeRadius = treeInfo->levels[level].radius * scale;
    if (!(planeDist < nodeRadius + worstCase)) {
        return;
    }
    float distance;
    unsigned char bits = treeInfo->bitTree[node];
    if (level < treeInfo->depth && bits) {
        distance = treeInfo->levels[level + 1].cenOffset;
        for (int i = 0; i < 8; i++) {
            int k = sortAxis[i];
            if ((bits >> k) & 1) {
                t4Vector childCenter = nodeCenter + axis[k] * distance;
                checkPlaneCollision(plane, childCenter, level + 1, (k + 1) * treeInfo->levels[level].indexOffset + node,
                                    hitPos, hitNorm);
            }
        }
        return;
    }
    distance = planeDist - nodeRadius;
    if (distance < worstCase) {
        // The plane normal with w cleared (built in a temporary, likely an inline helper in the original).
        t4Vector normal;
        {
            t4Vector direction = plane;
            direction.w = 0.0f;
            normal = direction;
        }
        hitPos = normal * distance;
        hitNorm = nodeCenter - normal * planeDist;
        worstCase = distance;
    }
}

bool SphereTree::isSphereInsideTri(const t4Vector& a, const t4Vector& b, const t4Vector& c,
                                   const t4Vector& center, float) const
{
    return gIsPointInsideTri(a, b, c, center, 0.0001f);
}

// Does the ray from the sphere's offset v (squared length vv) along dir pass within sqrt(rr) of the sphere's centre,
// inside the segment's length? An out-of-line function in the PSP build; inlined here.
static inline bool tree_raySphereIntersect(const t4Vector& v, float vv, const t4Vector& dir, float rr)
{
    float length = ~dir;
    float proj = (v * dir) / length;
    if (proj < 0.0f) {
        return false;
    }
    float distSq = vv - proj * proj;
    if (rr < distSq) {
        return false;
    }
    if (length < proj - EA::Math::fSqrt(rr - distSq)) {
        return false;
    }
    return true;
}

// 89.90%: scheduling and register choice around the vector.h asm (docs/problematic_functions.md).
void SphereTree::checkTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& normal,
                                   const t4Vector& nodeCenter, int level, int node, t4Vector& hitPos, t4Vector& hitNorm)
{
    float planeDist = normal * (nodeCenter - a);
    float radius = treeInfo->levels[level].radius * scale;
    if (level == 0 && planeDist < 0.0f) {
        return;
    }
    if (!(planeDist < radius + worstCase)) {
        return;
    }
    bool leaf = false;
    int bits = treeInfo->bitTree[node];
    if (!(level < treeInfo->depth && level < 3 && bits)) {
        leaf = true;
    }
    t4Vector planePoint = nodeCenter - normal * planeDist;
    if (!isSphereInsideTri(a, b, c, planePoint, radius)) {
        if (leaf) {
            return;
        }
        if (radius < 20.0f) {
            return;
        }
        // Big spheres can still touch the triangle's corner a or one of its edges.
        t4Vector fromA = nodeCenter - a;
        float radiusSq = radius * radius;
        float distSqA = fromA * fromA;
        if (radiusSq < distSqA) {
            t4Vector edgeAB = b - a;
            bool miss = !tree_raySphereIntersect(fromA, distSqA, edgeAB, radiusSq);
            if (miss) {
                t4Vector edgeAC = c - a;
                miss = !tree_raySphereIntersect(fromA, distSqA, edgeAC, radiusSq);
                if (miss) {
                    t4Vector fromB = nodeCenter - b;
                    float distSqB = fromB * fromB;
                    t4Vector edgeBC = c - b;
                    miss = !tree_raySphereIntersect(fromB, distSqB, edgeBC, radiusSq);
                    if (miss) {
                        return;
                    }
                }
            }
        }
    }
    if (!leaf) {
        float offset = treeInfo->levels[level + 1].cenOffset;
        for (int i = 0; i < 8; i++) {
            int k = sortAxis[i];
            if ((bits >> k) & 1) {
                t4Vector childCenter = nodeCenter + axis[k] * offset;
                checkTriCollision(a, b, c, normal, childCenter, level + 1,
                                  (k + 1) * treeInfo->levels[level].indexOffset + node, hitPos, hitNorm);
            }
        }
        return;
    }
    float distance = planeDist - radius;
    if (distance < worstCase) {
        hitPos = normal * -distance;
        hitNorm = planePoint;
        worstCase = distance;
    }
}

// Shell sort of the keys, largest first, carrying the values along. kShellSortGaps holds the gaps.
void BXSORT_shell(int num, int* keys, int* values)
{
    int h = 1;
    while (kShellSortGaps[h] < num) {
        h++;
    }
    int gap;
    do {
        gap = kShellSortGaps[--h];
        for (int i = gap; i < num; i++) {
            int key = keys[i];
            int value = values[i];
            int j = i - gap;
            do {
                if (!(keys[j] < key)) {
                    break;
                }
                keys[j + gap] = keys[j];
                values[j + gap] = values[j];
                j -= gap;
            } while (j >= 0);
            keys[j + gap] = key;
            values[j + gap] = value;
        }
    } while (gap > 1);
}

// Orders the eight axes by how far they point against the direction.
void SphereTree::populateSortAxis(const t4Vector& direction)
{
    int keys[8];
    t4Vector scaled = direction * -1000.0f;
    for (int i = 0; i < 4; i++) {
        int key = static_cast<int>(axis[i] * scaled);
        keys[i] = key;
        keys[7 - i] = -key;
        sortAxis[i] = i;
        sortAxis[7 - i] = 7 - i;
    }
    BXSORT_shell(8, keys, sortAxis);
}

// Allocates the node buffers shared by the trees: each holds every node of a tree down to the given depth.
void SphereTree::initCache(int numBuffers, int depth, int numBigBuffers, int bigDepth)
{
    bigBufDepth = bigDepth;
    int size = 0;
    int bigSize = 0;
    int i;
    int levelSize = 1;
    for (i = 0; i <= depth; i++) {
        size += levelSize;
        levelSize *= 8;
    }
    levelSize = 1;
    for (i = 0; i <= bigBufDepth; i++) {
        bigSize += levelSize;
        levelSize *= 8;
    }
    buffers = 0;
    bufID = 0;
    bigBuffers = 0;
    bigBufID = 0;
    if (numBuffers != 0) {
        buffers = new unsigned char*[numBuffers];
        bufID = new int[numBuffers];
    }
    if (numBigBuffers != 0) {
        bigBuffers = new unsigned char*[numBigBuffers];
        bigBufID = new int[numBigBuffers];
    }
    for (i = 0; i < numBuffers; i++) {
        buffers[i] = new unsigned char[size];
        bufID[i] = -1;
    }
    for (i = 0; i < numBigBuffers; i++) {
        bigBuffers[i] = new unsigned char[bigSize];
        bigBufID[i] = -1;
    }
    bufNum = numBuffers;
    bufPtr = 0;
    bigBufNum = numBigBuffers;
    bigBufPtr = 0;
}

void SphereTree::purgeCache()
{
    if (buffers) {
        for (int i = 0; i < bufNum; i++) {
            if (buffers[i]) {
                delete[] buffers[i];
            }
        }
        delete[] buffers;
        buffers = 0;
    }
    if (bufID) {
        delete[] bufID;
        bufID = 0;
    }
    if (bigBuffers) {
        for (int i = 0; i < bigBufNum; i++) {
            if (bigBuffers[i]) {
                delete[] bigBuffers[i];
            }
        }
        delete[] bigBuffers;
        bigBuffers = 0;
    }
    if (bigBufID) {
        delete[] bigBufID;
        bigBufID = 0;
    }
}

// Returns the tree's unpacked bits from the cache (the small one, or the big one for deep trees), unpacking it
// into the next buffer round-robin when its last buffer has been reused.
unsigned char* SphereTree::AllocBuf(tSphTreeInfo* info)
{
    int treeID = info->treeID;
    int* last = &info->lastBufID;
    if (info->depth < bigBufDepth) {
        if (bufID[*last] == treeID) {
            return buffers[*last];
        }
        for (int i = 0; i < bufNum; i++) {
            if (bufID[i] == treeID) {
                *last = i;
                return buffers[i];
            }
        }
        sphTreeUnRLE(buffers[bufPtr], info->cmpTree);
        bufID[bufPtr] = treeID;
        *last = bufPtr;
        bufPtr++;
        bufPtr %= bufNum;
        return buffers[*last];
    } else {
        if (bigBufID[*last] == treeID) {
            return bigBuffers[*last];
        }
        for (int i = 0; i < bigBufNum; i++) {
            if (bigBufID[i] == treeID) {
                *last = i;
                return bigBuffers[i];
            }
        }
        sphTreeUnRLE(bigBuffers[bigBufPtr], info->cmpTree);
        bigBufID[bigBufPtr] = treeID;
        *last = bigBufPtr;
        bigBufPtr++;
        bigBufPtr %= bigBufNum;
        return bigBuffers[*last];
    }
}

} // namespace ssx::online::ssx3::game
