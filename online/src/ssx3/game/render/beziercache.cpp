// Copied from SSX 3 (the decomp's src/render/beziercache.cpp).
#include "common.h"
#include "outside.h"
#include "render/beziercache.h"
#include "eamath.h"
#include "render/ps2bezierman.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

tBezierCache::tBezierCache()
{
    m4x4CacheRecord = 0;
    m6x6CacheRecord = 0;
    m8x8CacheRecord = 0;
}

// Allocates the tables for numN entries and blocksN normal blocks per level (4x4, 6x6 and 8x8 grids), frees every
// entry and block, and fills the curve parameter rows.
void tBezierCache::Init(int num0, int num1, int num2, int blocks0, int blocks1, int blocks2)
{
    float u;
    mCacheSize[0] = num0;
    mCacheSize[1] = num1;
    mCacheSize[2] = num2;
    m4x4CacheRecord = new char[num0 * sizeof(tBezierCacheEntry)];
    m6x6CacheRecord = new char[num1 * sizeof(tBezierCacheEntry)];
    m8x8CacheRecord = new char[num2 * sizeof(tBezierCacheEntry)];
    mCacheRecord[0] = reinterpret_cast<tBezierCacheEntry*>(m4x4CacheRecord);
    mCacheRecord[1] = reinterpret_cast<tBezierCacheEntry*>(m6x6CacheRecord);
    mCacheRecord[2] = reinterpret_cast<tBezierCacheEntry*>(m8x8CacheRecord);
    MEM_fill(m4x4CacheRecord, 0, num0 * sizeof(tBezierCacheEntry));
    MEM_fill(m6x6CacheRecord, 0, num1 * sizeof(tBezierCacheEntry));
    MEM_fill(m8x8CacheRecord, 0, num2 * sizeof(tBezierCacheEntry));

    m4x4FreeList = new int[num0];
    m6x6FreeList = new int[num1];
    m8x8FreeList = new int[num2];
    mFreeList[0] = m4x4FreeList;
    mFreeList[1] = m6x6FreeList;
    mFreeList[2] = m8x8FreeList;
    mFreeListSP[0] = 0;
    mFreeListSP[1] = 0;
    mFreeListSP[2] = 0;
    for (int i = 0; i < num0; i++) {
        mFreeList[0][mFreeListSP[0]++] = i;
    }
    for (int i = 0; i < num1; i++) {
        mFreeList[1][mFreeListSP[1]++] = i;
    }
    for (int i = 0; i < num2; i++) {
        mFreeList[2][mFreeListSP[2]++] = i;
    }

    m4x4PosCache = (new tBezierGrid<t3Vector, 4>[num0])->V[0];
    m6x6PosCache = (new tBezierGrid<t3Vector, 6>[num1])->V[0];
    m8x8PosCache = (new tBezierGrid<t3Vector, 8>[num2])->V[0];
    m4x4UVCache = (new tBezierGrid<t2Vector, 4>[num0])->V[0];
    m6x6UVCache = (new tBezierGrid<t2Vector, 6>[num1])->V[0];
    m8x8UVCache = (new tBezierGrid<t2Vector, 8>[num2])->V[0];
    m4x4LMUVCache = (new tBezierGrid<t2Vector, 4>[num0])->V[0];
    m6x6LMUVCache = (new tBezierGrid<t2Vector, 6>[num1])->V[0];
    m8x8LMUVCache = (new tBezierGrid<t2Vector, 8>[num2])->V[0];

    for (int i = 0; i < 4; i++) {
        u = i * (1.0f / 3.0f);
        m4x4BezST[i] = t4Vector(u * u * u, u * u, u, 1.0f);
    }
    for (int i = 0; i < 6; i++) {
        u = i * (1.0f / 5.0f);
        m6x6BezST[i] = t4Vector(u * u * u, u * u, u, 1.0f);
    }
    for (int i = 0; i < 8; i++) {
        u = i * (1.0f / 7.0f);
        m8x8BezST[i] = t4Vector(u * u * u, u * u, u, 1.0f);
    }
    mBezST[0] = m4x4BezST;
    mBezST[1] = m6x6BezST;
    mBezST[2] = m8x8BezST;
    mGridSize[0] = 4;
    mGridSize[1] = 6;
    mGridSize[2] = 8;
    mNrmCacheSize[0] = blocks0;
    mNrmCacheSize[1] = blocks1;
    mNrmCacheSize[2] = blocks2;

    for (int level = 0; level < 3; level++) {
        for (int i = 0; i < mCacheSize[level]; i++) {
            mCacheRecord[level][i].NrmBlock = -1;
        }
    }

    if (blocks0 > 0) {
        m4x4NrmCache = (new tBezierGrid<t3Vector, 4>[blocks0])->V[0];
    }
    if (blocks1 > 0) {
        m6x6NrmCache = (new tBezierGrid<t3Vector, 6>[blocks1])->V[0];
    }
    if (blocks2 > 0) {
        m8x8NrmCache = (new tBezierGrid<t3Vector, 8>[blocks2])->V[0];
    }
    if (blocks0 > 0) {
        m4x4FreeNrmList = new int[blocks0];
    }
    if (blocks1 > 0) {
        m6x6FreeNrmList = new int[blocks1];
    }
    if (blocks2 > 0) {
        m8x8FreeNrmList = new int[blocks2];
    }
    mFreeNrmList[0] = m4x4FreeNrmList;
    mFreeNrmList[1] = m6x6FreeNrmList;
    mFreeNrmList[2] = m8x8FreeNrmList;
    mFreeNrmListSP[0] = 0;
    mFreeNrmListSP[1] = 0;
    mFreeNrmListSP[2] = 0;
    for (int i = 0; i < blocks0; i++) {
        mFreeNrmList[0][mFreeNrmListSP[0]++] = i;
    }
    for (int i = 0; i < blocks1; i++) {
        mFreeNrmList[1][mFreeNrmListSP[1]++] = i;
    }
    for (int i = 0; i < blocks2; i++) {
        mFreeNrmList[2][mFreeNrmListSP[2]++] = i;
    }

    for (int i = 0; i < 4; i++) {
        u = i * (1.0f / 3.0f);
        m4x4BezdST[i] = t4Vector(u * (3.0f * u), 2.0f * u, 1.0f, 0.0f);
    }
    for (int i = 0; i < 6; i++) {
        u = i * (1.0f / 5.0f);
        m6x6BezdST[i] = t4Vector(u * (3.0f * u), 2.0f * u, 1.0f, 0.0f);
    }
    for (int i = 0; i < 8; i++) {
        u = i * (1.0f / 7.0f);
        m8x8BezdST[i] = t4Vector(u * (3.0f * u), 2.0f * u, 1.0f, 0.0f);
    }
    mBezdST[0] = m4x4BezdST;
    mBezdST[1] = m6x6BezdST;
    mBezdST[2] = m8x8BezdST;
}

// Frees the buffers.
void tBezierCache::Purge()
{
    if (m4x4CacheRecord) {
        delete[] m4x4CacheRecord;
    }
    if (m6x6CacheRecord) {
        delete[] m6x6CacheRecord;
    }
    if (m8x8CacheRecord) {
        delete[] m8x8CacheRecord;
    }
    m4x4CacheRecord = 0;
    m6x6CacheRecord = 0;
    m8x8CacheRecord = 0;
    if (m4x4FreeList) {
        delete[] m4x4FreeList;
    }
    if (m6x6FreeList) {
        delete[] m6x6FreeList;
    }
    if (m8x8FreeList) {
        delete[] m8x8FreeList;
    }
    m4x4FreeList = 0;
    m6x6FreeList = 0;
    m8x8FreeList = 0;
    if (m4x4PosCache) {
        delete[] m4x4PosCache;
    }
    if (m6x6PosCache) {
        delete[] m6x6PosCache;
    }
    if (m8x8PosCache) {
        delete[] m8x8PosCache;
    }
    m4x4PosCache = 0;
    m6x6PosCache = 0;
    m8x8PosCache = 0;
    if (m4x4UVCache) {
        delete[] m4x4UVCache;
    }
    if (m6x6UVCache) {
        delete[] m6x6UVCache;
    }
    if (m8x8UVCache) {
        delete[] m8x8UVCache;
    }
    m4x4UVCache = 0;
    m6x6UVCache = 0;
    m8x8UVCache = 0;
    if (m4x4LMUVCache) {
        delete[] m4x4LMUVCache;
    }
    if (m6x6LMUVCache) {
        delete[] m6x6LMUVCache;
    }
    if (m8x8LMUVCache) {
        delete[] m8x8LMUVCache;
    }
    m4x4LMUVCache = 0;
    m6x6LMUVCache = 0;
    m8x8LMUVCache = 0;
    if (m4x4NrmCache) {
        delete[] m4x4NrmCache;
    }
    if (m6x6NrmCache) {
        delete[] m6x6NrmCache;
    }
    if (m8x8NrmCache) {
        delete[] m8x8NrmCache;
    }
    m4x4NrmCache = 0;
    m6x6NrmCache = 0;
    m8x8NrmCache = 0;
    if (m4x4FreeNrmList) {
        delete[] m4x4FreeNrmList;
    }
    if (m6x6FreeNrmList) {
        delete[] m6x6FreeNrmList;
    }
    if (m8x8FreeNrmList) {
        delete[] m8x8FreeNrmList;
    }
    m4x4FreeNrmList = 0;
    m6x6FreeNrmList = 0;
    m8x8FreeNrmList = 0;
}

// Empties every level's tables and refills the free lists.
void tBezierCache::Reset()
{
    int num0 = mCacheSize[0];
    int num1 = mCacheSize[1];
    int num2 = mCacheSize[2];
    MEM_fill(m4x4CacheRecord, 0, num0 * 12);
    MEM_fill(m6x6CacheRecord, 0, num1 * 12);
    MEM_fill(m8x8CacheRecord, 0, num2 * 12);
    mFreeListSP[0] = 0;
    mFreeListSP[1] = 0;
    mFreeListSP[2] = 0;
    for (int i = 0; i < num0; i++) {
        mFreeList[0][mFreeListSP[0]++] = i;
    }
    for (int i = 0; i < num1; i++) {
        mFreeList[1][mFreeListSP[1]++] = i;
    }
    for (int i = 0; i < num2; i++) {
        mFreeList[2][mFreeListSP[2]++] = i;
    }
    int blocks0 = mNrmCacheSize[0];
    int blocks1 = mNrmCacheSize[1];
    int blocks2 = mNrmCacheSize[2];
    for (int level = 0; level < 3; level++) {
        for (int i = 0; i < mCacheSize[level]; i++) {
            mCacheRecord[level][i].NrmBlock = -1;
            mCacheRecord[level][i].Flags = 0;
            mCacheRecord[level][i].Patch = 0;
        }
    }
    mFreeNrmListSP[0] = 0;
    mFreeNrmListSP[1] = 0;
    mFreeNrmListSP[2] = 0;
    for (int i = 0; i < blocks0; i++) {
        mFreeNrmList[0][mFreeNrmListSP[0]++] = i;
    }
    for (int i = 0; i < blocks1; i++) {
        mFreeNrmList[1][mFreeNrmListSP[1]++] = i;
    }
    for (int i = 0; i < blocks2; i++) {
        mFreeNrmList[2][mFreeNrmListSP[2]++] = i;
    }
}

// A bicubic patch point from (u^3, u^2, u) and (v^3, v^2, v); the constant terms are 1.
void tBezierCache::evalPatchPoint(const t3Vector& u, const float (*m)[4][4], const t3Vector& v, t3Vector& out)
{
    out.x = (m[0][0][0] * u.x + m[0][1][0] * u.y + m[0][2][0] * u.z + m[0][3][0]) * v.x
        + (m[1][0][0] * u.x + m[1][1][0] * u.y + m[1][2][0] * u.z + m[1][3][0]) * v.y
        + (m[2][0][0] * u.x + m[2][1][0] * u.y + m[2][2][0] * u.z + m[2][3][0]) * v.z
        + (m[3][0][0] * u.x + m[3][1][0] * u.y + m[3][2][0] * u.z + m[3][3][0]);
    out.y = (m[0][0][1] * u.x + m[0][1][1] * u.y + m[0][2][1] * u.z + m[0][3][1]) * v.x
        + (m[1][0][1] * u.x + m[1][1][1] * u.y + m[1][2][1] * u.z + m[1][3][1]) * v.y
        + (m[2][0][1] * u.x + m[2][1][1] * u.y + m[2][2][1] * u.z + m[2][3][1]) * v.z
        + (m[3][0][1] * u.x + m[3][1][1] * u.y + m[3][2][1] * u.z + m[3][3][1]);
    out.z = (m[0][0][2] * u.x + m[0][1][2] * u.y + m[0][2][2] * u.z + m[0][3][2]) * v.x
        + (m[1][0][2] * u.x + m[1][1][2] * u.y + m[1][2][2] * u.z + m[1][3][2]) * v.y
        + (m[2][0][2] * u.x + m[2][1][2] * u.y + m[2][2][2] * u.z + m[2][3][2]) * v.z
        + (m[3][0][2] * u.x + m[3][1][2] * u.y + m[3][2][2] * u.z + m[3][3][2]);
}

// A bicubic patch point from two four-term parameter vectors.
void tBezierCache::evalPatchPoint(const t4Vector& u, const float (*m)[4][4], const t4Vector& v, t3Vector& out)
{
    out.x = (m[0][0][0] * u.x + m[0][1][0] * u.y + m[0][2][0] * u.z + m[0][3][0] * u.w) * v.x
        + (m[1][0][0] * u.x + m[1][1][0] * u.y + m[1][2][0] * u.z + m[1][3][0] * u.w) * v.y
        + (m[2][0][0] * u.x + m[2][1][0] * u.y + m[2][2][0] * u.z + m[2][3][0] * u.w) * v.z
        + (m[3][0][0] * u.x + m[3][1][0] * u.y + m[3][2][0] * u.z + m[3][3][0] * u.w) * v.w;
    out.y = (m[0][0][1] * u.x + m[0][1][1] * u.y + m[0][2][1] * u.z + m[0][3][1] * u.w) * v.x
        + (m[1][0][1] * u.x + m[1][1][1] * u.y + m[1][2][1] * u.z + m[1][3][1] * u.w) * v.y
        + (m[2][0][1] * u.x + m[2][1][1] * u.y + m[2][2][1] * u.z + m[2][3][1] * u.w) * v.z
        + (m[3][0][1] * u.x + m[3][1][1] * u.y + m[3][2][1] * u.z + m[3][3][1] * u.w) * v.w;
    out.z = (m[0][0][2] * u.x + m[0][1][2] * u.y + m[0][2][2] * u.z + m[0][3][2] * u.w) * v.x
        + (m[1][0][2] * u.x + m[1][1][2] * u.y + m[1][2][2] * u.z + m[1][3][2] * u.w) * v.y
        + (m[2][0][2] * u.x + m[2][1][2] * u.y + m[2][2][2] * u.z + m[2][3][2] * u.w) * v.z
        + (m[3][0][2] * u.x + m[3][1][2] * u.y + m[3][2][2] * u.z + m[3][3][2] * u.w) * v.w;
}

// The four partial sums of a patch evaluation: the patch's 16 coefficient rows (m_fBm0 to m_fBm3 read as one
// array of t4Vectors) in groups of four, each group combined with the components of row:
// partial[k] = bm[4k] * row.x + bm[4k + 1] * row.y + bm[4k + 2] * row.z + bm[4k + 3] * row.w.
static inline void PatchPartials(const t4Vector* bm, const t4Vector& row, t4Vector* partial)
{
    for (int k = 0; k < 4; k++) {
        partial[k] = bm[4 * k] * row.x + bm[4 * k + 1] * row.y + bm[4 * k + 2] * row.z + bm[4 * k + 3] * row.w;
    }
}

// The patch point from the partial sums and the other direction's row:
// partial[0] * row.x + partial[1] * row.y + partial[2] * row.z + partial[3] * row.w.
static inline t4Vector PatchCombine(const t4Vector* partial, const t4Vector& row)
{
    return partial[0] * row.x + partial[1] * row.y + partial[2] * row.z + partial[3] * row.w;
}

// Writes the level's grid of positions: evaluates the patch's coefficient rows (m_fBm0 to m_fBm3) with the
// level's basis rows in both directions (devvy: evalPatchPositions; the normals are BuildNormals).
void tBezierCache::BuildPositions(const tPatchRecord* patch, t3Vector* out, int level)
{
    int num = mGridSize[level];
    t4Vector* rows = mBezST[level];
    int i;
    const t4Vector* bm = reinterpret_cast<const t4Vector*>(&patch->m_fBm0);
    t4Vector partial[4];
    for (i = 0; i < num; i++) {
        PatchPartials(bm, rows[i], partial);
        for (int j = 0; j < num; j++) {
            t4Vector point = PatchCombine(partial, rows[j]);
            *out++ = reinterpret_cast<const t3Vector&>(point);
        }
    }
}

// Writes the level's grid of texture coordinates, interpolated between the patch's four corners.
void tBezierCache::BuildUVs(const tPatchRecord* patch, t2Vector* out, int level)
{
    int num = mGridSize[level];
    t2Vector left = patch->m_fUV0[0];
    t2Vector right = patch->m_fUV0[1];
    t2Vector leftEnd = patch->m_fUV0[2];
    t2Vector rightEnd = patch->m_fUV0[3];
    float scale = 1.0f / (num - 1);
    t2Vector leftStep = (leftEnd - left) * scale;
    t2Vector rightStep = (rightEnd - right) * scale;
    for (int i = 0; i < num; i++) {
        t2Vector uv = left;
        t2Vector step = (right - left) * scale;
        for (int j = 0; j < num; j++) {
            *out++ = uv;
            uv += step;
        }
        left += leftStep;
        right += rightStep;
    }
}

// Writes the level's grid of light map coordinates over the patch's rectangle.
void tBezierCache::BuildLightmapUVs(const tPatchRecord* patch, t2Vector* out, int level)
{
    int num = mGridSize[level];
    t2Vector start = patch->m_fMapScale[0];
    t2Vector step = patch->m_fMapScale[1];
    float scale = 1.0f / (num - 1);
    step.x *= scale;
    step.y *= scale;
    for (int i = 0; i < num; i++) {
        t2Vector uv = start;
        for (int j = 0; j < num; j++) {
            *out++ = uv;
            uv.y += step.y;
        }
        start.x += step.x;
    }
}

// Writes the level's grid of unit normals: evaluates the patch's coefficient rows (m_fBm0 to m_fBm3) with the derivative
// rows in one direction and the plain rows in the other, then again the other way round; each normal is the cross
// product of the two tangents, scaled to unit length (left as it is when its length is 0).
void tBezierCache::BuildNormals(const tPatchRecord* patch, t3Vector* out, int level)
{
    int num = mGridSize[level];
    t4Vector* rows = mBezST[level];
    t4Vector* derivatives = mBezdST[level];
    t3Vector* normal = out;
    int i;
    const t4Vector* bm = reinterpret_cast<const t4Vector*>(&patch->m_fBm0);
    t4Vector partial[4];
    for (i = 0; i < num; i++) {
        PatchPartials(bm, derivatives[i], partial);
        for (int j = 0; j < num; j++) {
            t4Vector point = PatchCombine(partial, rows[j]);
            *normal++ = reinterpret_cast<const t3Vector&>(point);
        }
    }
    normal = out;
    for (i = 0; i < num; i++) {
        PatchPartials(bm, rows[i], partial);
        for (int j = 0; j < num; j++) {
            t4Vector point = PatchCombine(partial, derivatives[j]);
            *normal = !(reinterpret_cast<const t3Vector&>(point) % *normal);
            normal++;
        }
    }
}

void portPatchCached(int level, int index); // ONLINE: port/graphics_patch.cpp

int tBezierCache::CachePatch(const tPatchRecord* patch, int level, int view, bool flag)
{
    int index;
    if (mFreeListSP[level] > 0) {
        index = mFreeList[level][--mFreeListSP[level]];
    } else {
        index = -1;
    }
    // PORT: with the cache full retail went on with index -1 and wrote in front of its grids. In AR the whole
    // course is in view, so the cache does fill; the patch is skipped this frame instead (DrawPatches leaves an
    // entry below 0 uncached and draws nothing for it).
    if (index < 0) {
        return -1;
    }
    int slot = index;
    t3Vector* pos;
    switch (level) {
    case 0:
        pos = m4x4PosCache + index * 16;
        break;
    case 1:
        pos = m6x6PosCache + slot * 36;
        break;
    case 2:
        pos = m8x8PosCache + index * 64;
        break;
    default:
        pos = 0;
        break;
    }
    t2Vector* uv;
    switch (level) {
    case 0:
        uv = m4x4UVCache + index * 16;
        break;
    case 1:
        uv = m6x6UVCache + slot * 36;
        break;
    case 2:
        uv = m8x8UVCache + index * 64;
        break;
    default:
        uv = 0;
        break;
    }
    t2Vector* lightMap;
    switch (level) {
    case 0:
        lightMap = m4x4LMUVCache + index * 16;
        break;
    case 1:
        lightMap = m6x6LMUVCache + slot * 36;
        break;
    case 2:
        lightMap = m8x8LMUVCache + index * 64;
        break;
    default:
        lightMap = 0;
        break;
    }
    portPatchCached(level, slot); // ONLINE
    BuildPositions(patch, pos, level);
    BuildUVs(patch, uv, level);
    BuildLightmapUVs(patch, lightMap, level);
    tBezierCacheEntry* entry = mCacheRecord[level] + slot;
    tPatchRecord* record = const_cast<tPatchRecord*>(patch);
    entry->Patch = record;
    short* patchSlots = reinterpret_cast<short*>(record->m_sCacheRecord);
    patchSlots[level] = index;
    entry->Flags |= 0xC;
    entry->Flags |= 1 << view;
    if (flag && mFreeNrmListSP[level] <= 0) {
        flag = false; // PORT: no free normal block (retail read in front of the list); no reflection pass
        entry->NrmBlock = -1;
    }
    if (flag) {
        int block = mFreeNrmList[level][--mFreeNrmListSP[level]];
        t3Vector* normals;
        switch (level) {
        case 0:
            normals = m4x4NrmCache + block * 16;
            break;
        case 1:
            normals = m6x6NrmCache + block * 36;
            break;
        case 2:
            normals = m8x8NrmCache + block * 64;
            break;
        default:
            normals = 0;
            break;
        }
        BuildNormals(patch, normals, level);
        entry->NrmBlock = block;
    }
    return index;
}

void tBezierCache::markUsed(int count, const tPatchEntry* entries, int level, int view)
{
    unsigned int mask = (1 << view) | 0xC;
    for (int i = 0; i < count; i++) {
        int index = entries[i].mCache;
        if (index >= 0) {
            tBezierCacheEntry* entry = mCacheRecord[level] + index;
            entry->Flags |= mask;
        }
    }
}

void tBezierCache::markUsed(int count, const tMixedPatchEntry* entries, int level, int view)
{
    unsigned int mask = (1 << view) | 0xC;
    for (int i = 0; i < count; i++) {
        int index = entries[i].mCache;
        if (index >= 0) {
            tBezierCacheEntry* entry = mCacheRecord[level] + index;
            entry->Flags |= mask;
        }
    }
}

// Ages the cache entries: an entry flagged 4 or 8 loses that flag, an entry with other flags set is released (its
// patch forgets it and its indices go back to the free lists).
void tBezierCache::Age()
{
    int level;
    for (level = 0; level < 3; level++) {
        int i;
        int count = mCacheSize[level];
        tBezierCacheEntry* list = mCacheRecord[level];
        for (i = 0; i < count; i++) {
            tBezierCacheEntry* entry = &list[i];
            int flags = entry->Flags;
            if (flags & 4) {
                entry->Flags = flags & ~4;
            } else if (flags & 8) {
                entry->Flags = flags & ~8;
            } else if (flags != 0) {
                entry->Flags = 0;
                short* patchSlots = reinterpret_cast<short*>(&entry->Patch->m_sCacheRecord[0]);
                patchSlots[level] = -1;
                if (entry->NrmBlock >= 0) {
                    mFreeNrmList[level][mFreeNrmListSP[level]++] = entry->NrmBlock;
                    entry->NrmBlock = -1;
                }
                mFreeList[level][mFreeListSP[level]++] = i;
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
