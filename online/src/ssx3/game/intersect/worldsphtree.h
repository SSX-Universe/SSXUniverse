// Copied from SSX 3 (the decomp's src/intersect/worldsphtree.h).
#ifndef INTERSECT_WORLDSPHTREE_H
#define INTERSECT_WORLDSPHTREE_H

#include "common.h"
#include "intersect/tree.h"
#include "intersect/worldinttypes.h"

namespace ssx::online::ssx3::game {

// A sphere tree used as a world object's intersection shape. Size 0x70.
class cWorldSphTree : public cWorldIntersectType {
public:
    cWorldSphTree(bxSphereTree* tree, bool isLow);
    float GetIdealParam() const;
    // False when the box around the tree's bounding sphere lies wholly to one side of the box lo to hi.
    bool IsInBoxTransformed(const t3Vector& lo, const t3Vector& hi) const;
    void Transform(const t4Matrix& matrix, float scale);
    virtual ~cWorldSphTree(); // the last slot (cWorldIntersectType's destructor isn't virtual)
    // Goes back to the tree the shape was built from.
    void UnTransform();
    int IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* ti, int num) const;
    int IsBoxInt(const t3Vector& bMin, const t3Vector& bMax, tIntersectInfo* ti, int num) const;
    bool IsTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                  t4Vector& point, t4Vector& hitNormal, float& t) const;
    bool Is2SidedTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                        t4Vector& point, t4Vector& hitNormal, float& t) const;

    /* 0x60 */ bxSphereTree* st;
    /* 0x64 */ bxSphereTree* origSt;
    /* 0x68 */ bxSphereTree* localTree;
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_WORLDSPHTREE_H */
