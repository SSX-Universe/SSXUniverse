// Copied from SSX 3 (the decomp's src/intersect/aifwddiff.cpp).
#include "common.h"
#include "intersect/bxnash.h"
#include "intersect/aifwddiff.h"
#include "outside.h"
#include "world/worldcache.h"
#include "render/vu0patch.h"

namespace ssx::online::ssx3::game {

cAIFwdDiffCache::cAIFwdDiffCache()
{
    mCache = 0;
    mAgeQueue = 0;
    mPatchHash = 0;
    mHashSize = 0;
}

cAIFwdDiffCache::~cAIFwdDiffCache()
{
    if (mCache != 0) {
        delete[] mCache;
    }
    if (mPatchHash != 0) {
        delete[] mPatchHash;
    }
}

// Allocates the cache and its hash table, and links the entries into a circular age queue.
void cAIFwdDiffCache::Init(int size)
{
    mCache = new tAIFwdDiff[size];
    for (int i = 0; i < size; i++) {
        mCache[i].mNext = &mCache[i] + 1;
        mCache[i].mPrev = &mCache[i] - 1;
        mCache[i].mKey = 0xFFFFFFFF;
    }
    mCache[0].mPrev = mCache + size - 1;
    mCache[size - 1].mNext = mCache;
    mAgeQueue = mCache;
    mHashSize = 2 * size + 13;
    mPatchHash = new (kOnlineClear) tAIFwdDiff*[mHashSize];
}

// Returns the patch's cached forward differences. The hash chains are sorted by key; on a miss the
// oldest entry is taken from the age queue, rehashed under the patch's key and tesselated again.
void cAIFwdDiffCache::GetFwdDiff(const tPatchRecord& patch, tAIFwdDiff** diff)
{
    unsigned int key = patch.m_RID.m_ID;
    unsigned int hash = key % mHashSize;
    tAIFwdDiff* entry = mPatchHash[hash];

    while (entry) {
        if (key < entry->mKey) {
            break;
        }
        if (entry->mKey == key) {
            MoveToAgeQueueTail(entry);
            *diff = entry;
            return;
        }
        entry = entry->mHashLink;
    }

    entry = mAgeQueue;
    RemoveFromHash(entry);
    entry->mKey = key;
    AddToHash(entry);
    mAgeQueue = entry->mNext;
    TesselatePatch(patch, entry);
    *diff = entry;
}

// The age queue is circular: mAgeQueue is the oldest entry and its mPrev the newest. Moving the head just
// advances the queue; otherwise the entry is unlinked and put back in front of the head (the tail).
void cAIFwdDiffCache::MoveToAgeQueueTail(tAIFwdDiff* diff)
{
    if (mAgeQueue == diff) {
        mAgeQueue = diff->mNext;
        return;
    }
    if (mAgeQueue->mPrev == diff) {
        return;
    }
    diff->mPrev->mNext = diff->mNext;
    diff->mNext->mPrev = diff->mPrev;
    diff->mPrev = mAgeQueue->mPrev;
    diff->mNext = mAgeQueue;
    mAgeQueue->mPrev->mNext = diff;
    mAgeQueue->mPrev = diff;
}

// Unlinks the entry with diff's key from its sorted hash chain (unused entries have key -1). The PSP build's
// loop shape: cur is taken inside a top-tested loop and a larger key breaks out (to an assert there).
void cAIFwdDiffCache::RemoveFromHash(tAIFwdDiff* diff)
{
    if (diff->mKey == 0xFFFFFFFF) {
        return;
    }
    unsigned int key = diff->mKey;
    tAIFwdDiff** link = &mPatchHash[key % mHashSize];
    while (*link) {
        tAIFwdDiff* cur = *link;
        if (key < cur->mKey) {
            break;
        }
        if (cur->mKey == key) {
            *link = cur->mHashLink;
            return;
        }
        link = &(*link)->mHashLink;
    }
}

// Each hash chain is kept sorted by key.
void cAIFwdDiffCache::AddToHash(tAIFwdDiff* diff)
{
    unsigned int key = diff->mKey;
    tAIFwdDiff** link = &mPatchHash[key % mHashSize];
    tAIFwdDiff* cur;
    for (;;) {
        cur = *link;
        if (cur == 0 || key < cur->mKey) {
            *link = diff;
            diff->mHashLink = cur;
            return;
        }
        link = &cur->mHashLink;
    }
}

// Runs the patch's basis through the VU0 tesselation program, resets the cells while it runs, then copies the
// 10 x 10 points back (PSP name; the PSP evaluates the patch in C).
void cAIFwdDiffCache::TesselatePatch(const tPatchRecord& patch, tAIFwdDiff* diff)
{
    tVu0Patch* vu0 = &gVu0Patch;
    vu0->LoadBasis(&patch.m_fBm0);
    InitializeCache(diff);
    vu0->GetVi1();
    vu0->ReadResults(diff->mVertex[0]);
}

// Marks every cell of the patch as not yet computed.
void cAIFwdDiffCache::InitializeCache(tAIFwdDiff* diff)
{
    tAIFwdInfo* info = &diff->mInfo[0][0];
    int n = 80;
    do {
        info->mNorm0.x = 1.0e10f;
        info->mNorm1.x = 1.0e10f;
        info->mMin.x = 1.0e10f;
        info++;
    } while (n-- > 0);
    info = &diff->mLowInfo[0][0];
    n = 8;
    do {
        info->mNorm0.x = 1.0e10f;
        info->mNorm1.x = 1.0e10f;
        info->mMin.x = 1.0e10f;
        info++;
    } while (n-- > 0);
}

} // namespace ssx::online::ssx3::game
