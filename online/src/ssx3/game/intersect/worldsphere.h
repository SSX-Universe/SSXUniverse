// Copied from SSX 3 (the decomp's src/intersect/worldsphere.h).
#ifndef INTERSECT_WORLDSPHERE_H
#define INTERSECT_WORLDSPHERE_H

#include "common.h"
#include "intersect/worldinttypes.h"

namespace ssx::online::ssx3::game {

// A sphere test against the world (names and layout from the PSP build). Size 0xA0.
class cWorldSphere : public cWorldIntersectType {
public:
    cWorldSphere(const t4Vector& center, float radius, bool isLow);

    virtual void Transform(const t4Matrix& matrix, float scale);
    virtual void UnTransform();
    virtual float GetIdealParam() const;
    virtual bool IsTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                          t4Vector& point, t4Vector& hitNormal, float& t) const;
    virtual bool Is2SidedTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                                t4Vector& point, t4Vector& hitNormal, float& t) const;
    virtual int IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* info, int max) const;
    virtual int IsBoxInt(const t3Vector& min, const t3Vector& max, tIntersectInfo* info, int maxHits) const;
    virtual bool IsInBoxTransformed(const t3Vector& min, const t3Vector& max) const;

    // Whether the sphere reaches the plane through point with this normal; dist is the centre's distance from it.
    bool isIntersectingPlane(const t4Vector& normal, const t4Vector& point, float& dist) const;
    bool edgeSphereCollision(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2) const;

    /* 0x60 */ t4Vector cen;
    /* 0x70 */ float rad;
    /* 0x80 */ t4Vector origCen;
    /* 0x90 */ float origRad;
};

// Unnamed (see docs/unnamed_symbols.md): minus the dot product of the two vectors (the plane offset).
float planeDistance(const t4Vector& a, const t4Vector& b);

// Unnamed (see docs/unnamed_symbols.md): the point of the segment a-b closest to p.
t4Vector closestPointOnLine(const t4Vector& a, const t4Vector& b, const t4Vector& p);

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_WORLDSPHERE_H */
