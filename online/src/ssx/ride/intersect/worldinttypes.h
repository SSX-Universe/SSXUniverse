// Copied from SSX (2000)'s decomp (intersect/worldinttypes.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INTERSECT_WORLDINTTYPES_H
#define RIDE1_INTERSECT_WORLDINTTYPES_H

#include "riding.h"
#include "intersect/patchrecord.h"
#include "math/matrix.h"
#include "math/vector.h"

namespace ssx::online::ssx1::ride {
enum tIntPrecision {
    kIntPrecision_Low = 0,
    kIntPrecision_Med = 1,
    kIntPrecision_High = 2,
};

// A remembered patch for the next intersection test (SSX 3 name; this game's layout, from
// cWorldIntersectType::IsPatchInt). Size 0x18.
struct tIntHint {
    void Clear()
    {
        mPatch = 0;
        mU = 0;
        mV = 0;
        GroupIndex = 0xFFFF;
        NodeIndex = 0xFFFF;
        PatchIndex = 0xFFFF;
        mFirstTri = false;
        mPrecision = kIntPrecision_Low;
    }

    /* 0x00 */ const tPatchRecord* mPatch;
    /* 0x04 */ unsigned short mU;
    /* 0x06 */ unsigned short mV;
    /* 0x08 */ unsigned short GroupIndex; // the terrain group, the node in it and the patch in that; descriptive names
    /* 0x0A */ unsigned short NodeIndex;
    /* 0x0C */ unsigned short PatchIndex;
    /* 0x10 */ bool mFirstTri;
    /* 0x14 */ tIntPrecision mPrecision;
};

// ONLINE: without the tests on triangles, patches and boxes, which this engine's own ground does (online::Ground).
// The base of a world object's intersection shape (SSX 3's names). Size 0x50: the vtable pointer sits at 0x40.
class cWorldIntersectType {
public:
    virtual ~cWorldIntersectType() {}
    // The hit parameter this test prefers when several hits are found; negative for any hit.
    virtual float GetIdealParam() const = 0;
    // Descriptive name: whether a hit with this normal doesn't count.
    virtual bool IsIgnored(const t4Vector& normal, float t) { return false; }
    /* 0x00 */ tIntPrecision Precision;
    /* 0x10 */ t4Vector boxMax;
    /* 0x20 */ t4Vector boxMin;
    /* 0x30 */ t4Vector boxCenter;
    // vtable pointer at 0x40
};

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INTERSECT_WORLDINTTYPES_H */
