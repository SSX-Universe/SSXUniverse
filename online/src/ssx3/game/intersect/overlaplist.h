// Copied from SSX 3 (the decomp's src/intersect/overlaplist.h).
#ifndef INTERSECT_OVERLAPLIST_H
#define INTERSECT_OVERLAPLIST_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// The set of world instances overlapping a bound box. Only the methods used by decompiled code are declared.
class cBXNash;
struct tInstanceRecord;
struct tPatchRecord;
class cTypedSpaceNode;
struct tIntersectInfo;
class cWorldIntersectType;
struct tIntHint;

class cOverlapList : public cZeroed {
public:
    // PSP names and signatures: the pointer-and-count forms.
    int terrainIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, tIntHint* hint);
    int staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, bool unknown);
    cOverlapList(cBXNash* nash_)
    {
        nash = nash_;
        deletecount = 0;
        numinstances = 0xFFFFFFFF;
        numpatches = 0xFFFFFFFF;
        numtyped = 0xFFFFFFFF;
    }
    void geteverything(const tBoundBox& box);
    // Intersects the terrain (patches and instances) in the test's box (PSP name and signature).
    float terrainIntersect(cWorldIntersectType& test, tIntersectInfo& info, tIntHint* hint);
    // Collect what is in the box into instances[] (up to 64), typed[] (up to 512), or instances[] and patches[]
    // (PSP names: the PSP class lists them in this order, and the query templates each one inlines are
    // instantiated for the matching callback).
    void getinstances(const tBoundBox& box);
    void gettyped(const tBoundBox& box);
    void getpatchesandinstances(const tBoundBox& box);
    // Intersects the splines near a point: queries a box of the radius around it (PSP name and signature).
    int splineIntersect(const t4Vector& point, tIntersectInfo* info, unsigned int flags, float radius);
    unsigned int getNumTyped() { return numtyped; }
    unsigned int getdeletecount() { return deletecount; } // PSP name
    cTypedSpaceNode* getTyped(int index) { return typed[index]; }

    // Layout from the PSP debug info. Size 0xA14.
    /* 0x000 */ cBXNash* nash;
    /* 0x004 */ unsigned int deletecount;
    /* 0x008 */ unsigned int numinstances;
    /* 0x00C */ tInstanceRecord* instances[64];
    /* 0x10C */ unsigned int numpatches;
    /* 0x110 */ tPatchRecord* patches[64];
    /* 0x210 */ unsigned int numtyped;
    /* 0x214 */ cTypedSpaceNode* typed[512];
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_OVERLAPLIST_H */
