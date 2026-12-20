// Copied from SSX 3 (the decomp's src/intersect/worldinttypes.h).
#ifndef INTERSECT_WORLDINTTYPES_H
#define INTERSECT_WORLDINTTYPES_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {
struct tIntHint;
struct tAIFwdDiff;
struct tPatchRecord;
struct tPolyModelMesh;

struct t4Matrix;

enum tIntPrecision {
    kIntPrecision_Low = 0,
    kIntPrecision_Med = 1,
    kIntPrecision_High = 2,
};

// A remembered patch for the next intersection test (PSP names and layout). Size 0x10.
struct tIntHint {
    void Clear() // PSP name
    {
        mPatch = 0;
        mU = 0;
        mV = 0;
        mFirstTri = false;
        mPrecision = kIntPrecision_Low;
    }

    /* 0x0 */ const tPatchRecord* mPatch;
    /* 0x4 */ unsigned short mU;
    /* 0x6 */ unsigned short mV;
    /* 0x8 */ bool mFirstTri;
    /* 0xC */ tIntPrecision mPrecision;
};

// The base of a world object's intersection shape (names from the PSP build). Size 0x60. Only the members
// used by decompiled code are declared.
struct tIntersectInfo;

class cWorldIntersectType {
public:
    // PSP name and signature.
    // True when the box min-max overlaps the test's box (PSP names; the PSP's assert is compiled out).
    bool IsInBox(const t3Vector& min, const t3Vector& max) const
    {
        bool inside = false;
        if (boxMax.x > min.x && boxMin.x < max.x && boxMax.y > min.y && boxMin.y < max.y && boxMax.z > min.z &&
            boxMin.z < max.z) {
            inside = true;
        }
        return inside;
    }
    bool IsInBox(const t4Vector& min, const t4Vector& max) const
    {
        bool inside = false;
        if (boxMax.x > min.x && boxMin.x < max.x && boxMax.y > min.y && boxMin.y < max.y && boxMax.z > min.z &&
            boxMin.z < max.z) {
            inside = true;
        }
        return inside;
    }
    cWorldIntersectType()
    {
        useRejectNormal = false;
        isTransformed = false;
    }

    // Slots 1-3 of the retail vtable (PSP names, in PSP declaration order).
    // The hit parameter this test prefers when several hits are found.
    virtual float GetIdealParam() const = 0;
    virtual ~cWorldIntersectType() {}
    // ONLINE: which of the three shapes it is.
    virtual const class cWorldLine* line() const { return 0; }
    virtual const class cRiderSphereTree* spheres() const { return 0; }
    virtual const class bxSphereTree* tree() const { return 0; }
    // Slots 4-9 (PSP names and signatures, in the order of cWorldLine's retail vtable).
    // Intersects a sphere tree, filling in up to max hits; returns the number of hits.
    // Intersects the box with corners min and max, filling in up to max hits; returns the number of hits.

    // Intersects a polygon collision mesh, filling in up to max hits; returns the number of hits (PSP name and
    // signature).

    /* 0x00 */ tIntPrecision mPrecision;
    /* 0x04 */ bool isTransformed;
    /* 0x08 */ bool useRejectNormal;
    /* 0x10 */ t4Vector rejectNormal;
    /* 0x20 */ t4Vector boxMax;
    /* 0x30 */ t4Vector boxMin;
    /* 0x40 */ t4Vector boxCenter;
    // vtable pointer at 0x50
};

// A line segment test from p0 along dp (PSP names and layout). Size 0xB0. Only what decompiled code uses is
// declared.
class cWorldLine : public cWorldIntersectType {
public:
    cWorldLine(const t4Vector& start, const t4Vector& end, float ideal, tIntPrecision precision);
    float GetIdealParam() const;
    const cWorldLine* line() const { return this; }

    /* 0x60 */ t4Vector p0;
    /* 0x70 */ t4Vector dp;
    /* 0x80 */ t4Vector origP0;
    /* 0x90 */ t4Vector origDp;
    /* 0xA0 */ float idealParam;
};

// Whether point lies inside the triangle abc, within epsilon (defined in intersect/worldinttypes).
bool gIsPointInsideTri(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& point, float epsilon);

// Inline bodies (their out-of-line copies are in inline/worldinttypes_340A08).
inline float cWorldLine::GetIdealParam() const
{
    return idealParam;
}

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_WORLDINTTYPES_H */
