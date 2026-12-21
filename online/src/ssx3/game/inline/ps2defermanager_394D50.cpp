// Copied from SSX 3 (the decomp's src/inline/ps2defermanager_394D50.cpp).
// Out-of-line copies of the inlines in ps2defermanager.h (see docs/decomp_workflow.md, "Inline copies"). In retail they
// follow inline/ps2defermanager_394D50.
#include "common.h"
#include "render/ps2defermanager.h"

namespace ssx::online::ssx3::game {

// Constructs the member tables: the draw state of each queued packet and state slot, the hash chain entries, the
// current draw state and the view states. No count is set here.
cPS2DeferManager::cPS2DeferManager()
{
}

// Whether the first four words of two draw states are equal (the texture id word is not compared).
static inline int SameStateWords(const unsigned int* a, const unsigned int* b)
{
    unsigned int i;
    for (i = 0; i < 4; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

// Finds the draw state in the hash chain of the bucket, moving a hit to the front of its chain, or adds it as the next
// of StateSlots (no capacity check) and returns the entry (devvy: cPS2DeferManager::Find).
const cDrawStateList* cPS2DeferManager::Find(const sDrawState* state, unsigned char hash)
{
    cDrawStateList** pp = &mDrawStateBuckets[hash];
    while (*pp != 0) {
        cDrawStateList* entry = *pp;
        if (SameStateWords(reinterpret_cast<const unsigned int*>(&entry->mDrawState),
                           reinterpret_cast<const unsigned int*>(state))) {
            if (entry == mDrawStateBuckets[hash]) {
                return entry;
            }
            *pp = entry->mpNext;
            entry->mpNext = mDrawStateBuckets[hash];
            mDrawStateBuckets[hash] = entry;
            return entry;
        }
        pp = &entry->mpNext;
    }
    cDrawStateList* entry = reinterpret_cast<cDrawStateList*>(&StateSlots[mUsedDrawStates++]);
    entry->mDrawState = *state;
    entry->mpNext = mDrawStateBuckets[hash];
    mDrawStateBuckets[hash] = entry;
    return entry;
}

// Looks up an entry in the hash bucket and moves it to the front of the chain (see ps2defermanager.h).
tDeferEntry* cPS2DeferManager::Find(const cDrawStateList* drawStateList, cTexKey texKey,
                                           unsigned char hash, int unknown)
{
    for (tDeferEntry** link = &Buckets[hash]; *link != 0; link = &(*link)->Next) {
        if ((*link)->isMatch(drawStateList, texKey, unknown)) {
            tDeferEntry* entry = *link;
            if (entry == Buckets[hash]) {
                return entry;
            }
            *link = entry->Next;
            entry->Next = Buckets[hash];
            Buckets[hash] = entry;
            return entry;
        }
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
