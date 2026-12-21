// Copied from SSX 3 (the decomp's src/render/beziercache.h).
#ifndef RENDER_BEZIERCACHE_H
#define RENDER_BEZIERCACHE_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct tPatchRecord;
struct tPatchEntry;
struct tMixedPatchEntry;

// One 12-byte entry of the cache's per-level tables (no source name; descriptive member names).
struct tBezierCacheEntry {
    /* 0x0 */ tPatchRecord* Patch;
    /* 0x4 */ unsigned int Flags; // a bit per view the entry was used in, and 4 and 8 (Age clears them in turn)
    /* 0x8 */ int NrmBlock; // the entry's block of the normal cache; -1 when unused
};

// One square grid of n x n vectors, as the cache allocates them per entry or block (no source name). The empty
// constructor matters: retail runs the nested constructor loops for each grid.
template <class T, int n>
struct tBezierGrid {
    tBezierGrid() {}

    T V[n][n];
};

// The cache that cPS2BezierMan holds at 0x10 (render/beziercache; no source name). Size 0x320, 16-byte aligned
// (Init stores its parameter tables with sq). Its arrays have one element per detail level; the levels'
// grids are 4, 6 and 8 vertices square. Init allocates everything and fills the tables.
struct tBezierCache {
    tBezierCache();
    // Unnamed (see docs/unnamed_symbols.md).
    void Init(int a, int b, int c, int d, int e, int f); // descriptive name
    void Purge(); // descriptive name
    void Reset(); // descriptive name
    void evalPatchPoint(const t3Vector& u, const float (*m)[4][4], const t3Vector& v, t3Vector& out);
    void evalPatchPoint(const t4Vector& u, const float (*m)[4][4], const t4Vector& v, t3Vector& out);
    // Unnamed (not decompiled yet): fills the positions of an entry's grid (CachePatch).
    void BuildPositions(const tPatchRecord* patch, t3Vector* out, int level); // descriptive name
    void BuildUVs(const tPatchRecord* patch, t2Vector* out, int level); // descriptive name
    void BuildLightmapUVs(const tPatchRecord* patch, t2Vector* out, int level); // descriptive name
    // Unnamed (not decompiled yet): fills the normals of a block's grid (CachePatch).
    void BuildNormals(const tPatchRecord* patch, t3Vector* out, int level); // descriptive name
    // Unnamed (cPS2BezierMan::DrawPatches): gets the patch a cache entry at level and returns its index (-1 if
    // none is free).
    int CachePatch(const tPatchRecord* patch, int level, int view, bool flag);
    // Unnamed: marks the cache entries of count list entries as used in this view (bit view, and 0xC).
    void markUsed(int count, const tPatchEntry* entries, int level, int view);
    void markUsed(int count, const tMixedPatchEntry* entries, int level, int view);
    void Age(); // unnamed; DrawPatches calls it in view 0

    // The July 17 asserts name mCacheSize, mFreeListSP, mNrmCacheSize, mFreeNrmListSP and the m4x4CacheRecord set
    // ("m4x4CacheRecord == NULL" in beziercache.cpp). The other per-size members are named after their memory
    // tracker labels in the same way ("4x4CacheRecord" etc.); those and the per-level arrays are descriptive names.
    /* 0x000 */ int mCacheSize[3];                     // entries per level
    /* 0x00C */ char* m4x4CacheRecord;                 // the entry buffers, 12 bytes per entry
    /* 0x010 */ char* m6x6CacheRecord;
    /* 0x014 */ char* m8x8CacheRecord;
    /* 0x018 */ tBezierCacheEntry* mCacheRecord[3];    // descriptive name: the same buffers as entries
    /* 0x024 */ int* m4x4FreeList;                     // descriptive names (labels "4x4FreeList" etc.)
    /* 0x028 */ int* m6x6FreeList;
    /* 0x02C */ int* m8x8FreeList;
    /* 0x030 */ int* mFreeList[3];                     // descriptive name: the same, free entry indices
    /* 0x03C */ int mFreeListSP[3];                    // number of free entry indices
    // Descriptive names (labels "4x4PosCache", "4x4UVCache", "4x4LMUVCache" etc.): a 4x4/6x6/8x8 grid per entry.
    /* 0x048 */ t3Vector* m4x4PosCache;
    /* 0x04C */ t3Vector* m6x6PosCache;
    /* 0x050 */ t3Vector* m8x8PosCache;
    /* 0x054 */ t2Vector* m4x4UVCache;
    /* 0x058 */ t2Vector* m6x6UVCache;
    /* 0x05C */ t2Vector* m8x8UVCache;
    /* 0x060 */ t2Vector* m4x4LMUVCache;
    /* 0x064 */ t2Vector* m6x6LMUVCache;
    /* 0x068 */ t2Vector* m8x8LMUVCache;
    // Per level, one (u^3, u^2, u, 1) row for each grid step u = i / (n - 1). Descriptive names, after the July 17
    // accessors cPS2BezierMan::GetBezST and GetBezdST, which return mBezST[0] and mBezdST[0].
    /* 0x070 */ t4Vector m4x4BezST[4];
    /* 0x0B0 */ t4Vector m6x6BezST[6];
    /* 0x110 */ t4Vector m8x8BezST[8];
    /* 0x190 */ t4Vector* mBezST[3];                   // m4x4BezST, m6x6BezST and m8x8BezST
    /* 0x19C */ int mGridSize[3];                      // descriptive name: grid vertices along one side, 4, 6 and 8
    /* 0x1A8 */ int mNrmCacheSize[3];                  // blocks per level
    // Descriptive names (labels "4x4NrmCache" and "4x4FreeNrmList" etc.).
    /* 0x1B4 */ t3Vector* m4x4NrmCache;                // a grid per block
    /* 0x1B8 */ t3Vector* m6x6NrmCache;
    /* 0x1BC */ t3Vector* m8x8NrmCache;
    /* 0x1C0 */ int* m4x4FreeNrmList;
    /* 0x1C4 */ int* m6x6FreeNrmList;
    /* 0x1C8 */ int* m8x8FreeNrmList;
    /* 0x1CC */ int* mFreeNrmList[3];                  // the same, free block indices
    /* 0x1D8 */ int mFreeNrmListSP[3];                 // number of free block indices
    // Per level, the derivative rows (3u^2, 2u, 1, 0) (descriptive names).
    /* 0x1F0 */ t4Vector m4x4BezdST[4];
    /* 0x230 */ t4Vector m6x6BezdST[6];
    /* 0x290 */ t4Vector m8x8BezdST[8];
    /* 0x310 */ t4Vector* mBezdST[3];                  // m4x4BezdST, m6x6BezdST and m8x8BezdST
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_BEZIERCACHE_H */
