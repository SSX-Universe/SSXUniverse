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
class bxSphereTree;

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
    bool IsPatchInt(const tPatchRecord* patch, tAIFwdDiff* diff, t4Vector& point, t4Vector& normal, float& dist,
                    t2Vector& uv, tIntHint* hint);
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
    virtual void Transform(const t4Matrix& matrix, float scale);
    virtual void UnTransform();
    // The hit parameter this test prefers when several hits are found.
    virtual float GetIdealParam() const;
    // Slots 4-9 (PSP names and signatures, in the order of cWorldLine's retail vtable).
    virtual bool IsTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                          t4Vector& point, t4Vector& hitNormal, float& t) const;
    virtual bool Is2SidedTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                                t4Vector& point, t4Vector& hitNormal, float& t) const;
    // Intersects a sphere tree, filling in up to max hits; returns the number of hits.
    virtual int IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* info, int max) const;
    // Intersects the box with corners min and max, filling in up to max hits; returns the number of hits.
    virtual int IsBoxInt(const t3Vector& min, const t3Vector& max, tIntersectInfo* info, int maxHits) const;
    virtual void IntersectSubPatch(const tPatchRecord* patch, float& u, float& v, t4Vector& point, t4Vector& normal,
                                   float& t) const;
    virtual bool IsInBoxTransformed(const t3Vector& min, const t3Vector& max) const;

    // Intersects a polygon collision mesh, filling in up to max hits; returns the number of hits (PSP name and
    // signature).
    int IsMeshInt(tPolyModelMesh* mesh, bool flag, tIntersectInfo* info, int max);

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
    void Transform(const t4Matrix& matrix, float scale);
    void UnTransform();
    bool IsTriInt(const t4Vector& v0, const t4Vector& v1, const t4Vector& v2, const t4Vector& normal,
                  t4Vector& point, t4Vector& hitNormal, float& t) const;
    bool Is2SidedTriInt(const t4Vector& v0, const t4Vector& v1, const t4Vector& v2, const t4Vector& normal,
                        t4Vector& point, t4Vector& hitNormal, float& t) const;
    bool IsInBoxTransformed(const t3Vector& min, const t3Vector& max) const;
    float GetIdealParam() const;
    int IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* info, int max) const;
    int IsBoxInt(const t3Vector& bMin, const t3Vector& bMax, tIntersectInfo* ti, int num) const;
    void IntersectSubPatch(const tPatchRecord* patch, float& u, float& v, t4Vector& point, t4Vector& normal,
                           float& t) const;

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

// Inline bodies; their out-of-line copies are in inline/worldinttypes_340A08.cpp.

// The base class default (PSP name and signature): the PSP's body is only an assert, compiled out in retail.
// cWorldLine overrides it; cWorldSphere's vtable keeps this one.
inline void cWorldIntersectType::IntersectSubPatch(const tPatchRecord* patch, float& u, float& v, t4Vector& point,
                                            t4Vector& normal, float& t) const
{
}

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_WORLDINTTYPES_H */
