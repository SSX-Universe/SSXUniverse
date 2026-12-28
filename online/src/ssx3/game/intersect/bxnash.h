// Copied from SSX 3 (the decomp's src/intersect/bxnash.h).
#ifndef INTERSECT_BXNASH_H
#define INTERSECT_BXNASH_H

#include "common.h"
#include "intersect/nash.h"

namespace ssx::online::ssx3::game {
struct tPatchRecord;

struct tAIFwdDiff;
class cWorldIntersectType;
struct tIntersectInfo;
struct tIntHint;
struct tInstanceRecord;
struct tSplineSegmentRecord;
struct tBoundBox;

// PSP names and signatures.
namespace intersect {
// Intersects the test with one instance, writing up to max hits to info; returns the number of hits.
int instanceIntersect(cWorldIntersectType& test, tInstanceRecord* inst, tIntersectInfo* info, int max, int flags);
// Finds the point of the segment nearest pos; if it beats the hit so far, records it in info.
void staticSplineSegmentIntersect(tSplineSegmentRecord* segment, const tBoundBox& box, const t4Vector& pos,
                                  bool& hit, float& dist, tIntersectInfo* info);
} // namespace intersect

// Caches forward-difference data for the AI's terrain tests. Only what decompiled code uses is declared.
class cAIFwdDiffCache {
public:
    void GetFwdDiff(const tPatchRecord& patch, tAIFwdDiff** diff); // PSP name
    // PSP names.
    void MoveToAgeQueueTail(tAIFwdDiff* diff);
    void RemoveFromHash(tAIFwdDiff* diff);
    void AddToHash(tAIFwdDiff* diff);
    void InitializeCache(tAIFwdDiff* diff);
    void TesselatePatch(const tPatchRecord& patch, tAIFwdDiff* diff);
    cAIFwdDiffCache();
    ~cAIFwdDiffCache();
    void Init(int size);

    /* 0x0 */ tAIFwdDiff* mCache;
    /* 0x4 */ tAIFwdDiff* mAgeQueue;
    /* 0x8 */ tAIFwdDiff** mPatchHash;
    /* 0xC */ unsigned int mHashSize;
};

// The world's collision octree (nash::Nash) plus the AI's forward-difference cache. Size 0xA8.
// Only the members used by decompiled code are declared.
class cBXNash : public nash::Nash {
public:
    cBXNash() { TheAIFwdDiffCache = 0; }
    // PSP names and signatures: the pointer-and-count forms run the nash query with the callback.
    // ONLINE: virtual, for a course that isn't the game's own world.
    virtual ~cBXNash() {}
    virtual bool isWorld() const { return true; }
    // ONLINE: such a course's own game says what a rider's hit makes of the thing (course_life.h), before anything comes of it.
    virtual void metObject(int rider, const t4Vector& velocity, tIntersectInfo& info) {}
    virtual bool givesWay(const tInstanceRecord* instance) const { return false; }
    // ONLINE: whether the thing is of a course whose rails pass so close to things that riders brush against them.
    virtual bool isByRails(const tInstanceRecord*) const { return false; }
    virtual int terrainIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, tIntHint* hint);
    virtual int staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, bool unknown);
    float staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo& info, bool unknown);
    void initTheAIFwdDiffCache();
    void purgeTheAIFwdDiffCache();
    // Returns the parameter of the terrain hit nearest the test's ideal one and copies that hit to info, or -1 (PSP name).
    float terrainIntersect(cWorldIntersectType& test, tIntersectInfo& info, tIntHint* hint);
    // Finds the ground below a point (PSP name and signature); false when there is none.
    bool getGroundHeight(const t4Vector& pos, t4Vector& groundPos, t4Vector& groundNormal);
    // The nearest spline hit within radius of point (unnamed form of cOverlapList::splineIntersect over the tree).
    virtual int splineIntersect(const t4Vector& point, tIntersectInfo* info, unsigned int flags, float radius);

    /* 0xA4 */ cAIFwdDiffCache* TheAIFwdDiffCache;
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_BXNASH_H */
