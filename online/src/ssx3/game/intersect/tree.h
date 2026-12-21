// Copied from SSX 3 (the decomp's src/intersect/tree.h).
#ifndef INTERSECT_TREE_H
#define INTERSECT_TREE_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct t4Matrix;
class cRiderSphereTree;

// Unpacks a run-length encoded tree into dest; returns the unpacked size (PSP name).
int sphTreeUnRLE(unsigned char* dest, unsigned char* src);

// One level of a sphere tree (PSP layout). Size 0xC.
struct tLevel {
    /* 0x0 */ float radius;
    /* 0x4 */ float cenOffset;
    /* 0x8 */ int indexOffset;
};

// A sphere tree's shared data (PSP layout; the PSP's two t3Matrix members are float[9] here). Size 0x80.
struct tSphTreeInfo {
    /* 0x00 */ int treeID;
    /* 0x04 */ int lastBufID;
    /* 0x08 */ int isCompressed;
    /* 0x0C */ int depth;
    /* 0x10 */ int refCount;
    /* 0x14 */ t3Vector rootCenter;
    /* 0x20 */ tLevel* levels;
    /* 0x24 */ unsigned char* cmpTree;
    /* 0x28 */ unsigned char* bitTree;
    /* 0x2C */ t3Vector centerOfMass;
    /* 0x38 */ float momentOfInertia[9];
    /* 0x5C */ float invMomentOfInertia[9];
};

// A tree of bounding spheres. Only the members used by decompiled code are declared.
class SphereTree {
public:
    SphereTree();
    void init();
    float GetRadius() const;
    static void initCache(int numBuffers, int depth, int numBigBuffers, int bigDepth);
    static void purgeCache();
    void TransformRel(const t4Matrix& matrix, float scale);
    void TransformAbs(const t4Matrix& matrix, float scale);
    void AddOffset(const t4Vector& offset);
    void MoveOffset(const t4Vector& offset);
    float GetResolution() const;
    bool IsSphereCollision(const t4Vector& center, float radius, t4Vector& hitPos, t4Vector& hitNorm);
    bool IsTreeCollision(SphereTree& other, t4Vector& hitPos, t4Vector& hitNorm);
    bool IsPlaneCollision(const t4Vector& plane, t4Vector& hitPos, t4Vector& hitNorm);
    bool IsTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& normal,
                        t4Vector& hitPos, t4Vector& hitNorm);
    bool IsBoxCollision(const t3Vector& boxMin, const t3Vector& boxMax, t4Vector& hitPos, t4Vector& hitNorm);
    bool isSphereCollision(const t4Vector& center, float radius, const t4Vector& nodeCenter, int level, int node,
                           t4Vector& hitPos, t4Vector& hitNorm) const;
    bool isBoxCollision(const t3Vector& boxMin, const t3Vector& boxMax, const t4Vector& nodeCenter, int level,
                        int node, t4Vector& hitPos, t4Vector& hitNorm) const;
    bool isTreeCollision(const SphereTree& other, const t4Vector& nodeCenter, int level, int node,
                         t4Vector& hitPos, t4Vector& hitNorm) const;
    void checkTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& normal,
                           const t4Vector& nodeCenter, int level, int node, t4Vector& hitPos, t4Vector& hitNorm);
    void checkPlaneCollision(const t4Vector& plane, const t4Vector& nodeCenter, int level, int node,
                             t4Vector& hitPos, t4Vector& hitNorm);
    bool isSphereInsideTri(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& center,
                           float radius) const;
    void populateSortAxis(const t4Vector& direction);
    static unsigned char* AllocBuf(tSphTreeInfo* info);

    // Compressed trees are unpacked into a cache buffer before use.
    void decompressTree()
    {
        if (treeInfo->isCompressed) {
            treeInfo->bitTree = AllocBuf(treeInfo);
        }
    }

    /* 0x00 */ t4Vector axis[8];
    /* 0x80 */ t4Vector transCenter;
    /* 0x90 */ float scale;
    /* 0x94 */ float worstCase;
    /* 0x98 */ tSphTreeInfo* treeInfo;
    /* 0x9C */ int sortAxis[8]; // pads the class to 0xC0

    static unsigned char** buffers;
    static int* bufID;
    static int bufNum;
    static int bufPtr;
    static unsigned char** bigBuffers;
    static int* bigBufID;
    static int bigBufNum;
    static int bigBufPtr;
    static int bigBufDepth;
};

// The PSP build's bxSphereTree adds its info block after the base.
class bxSphereTree : public SphereTree {
public:
    bxSphereTree& operator=(const bxSphereTree& other);
    // Reads the tree from data; returns the number of bytes read (0 if data is null).
    int Load(unsigned char* data, int treeID);
    // True when the rider's bounding sphere and one of its collision spheres touch the tree (PSP name).
    bool IsRiderTreeCollision(const cRiderSphereTree* rider, t4Vector& hitPos, t4Vector& hitNorm);
    bool Is2SidedTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& normal,
                              t4Vector& hitPos, t4Vector& hitNorm);
    void Draw(); // PSP name
    void drawLeaves(int depth, const t4Vector& center, int level, int node); // PSP name

    /* 0xC0 */ tSphTreeInfo staticInfo;
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_TREE_H */
