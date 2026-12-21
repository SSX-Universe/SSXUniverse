// Copied from SSX 3 (the decomp's src/intersect/worldrider.h).
#ifndef INTERSECT_WORLDRIDER_H
#define INTERSECT_WORLDRIDER_H

#include "common.h"
#include "intersect/worldinttypes.h"
#include "intersect/riderspheretree.h"

namespace ssx::online::ssx3::game {

// A rider's collision spheres used as a world intersection shape (PSP names and layout). Size 0x320.
class cWorldRider : public cWorldIntersectType {
public:
    cWorldRider(cRiderSphereTree* tree, bool isLow);
    // The last slot: cWorldIntersectType has no virtual destructor, so this one is new here.
    virtual ~cWorldRider();
    // Goes back to the rider tree the shape was built from (PSP name).
    void UnTransform();
    void Transform(const t4Matrix& matrix, float scale);
    float GetIdealParam() const;
    int IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* ti, int num) const;
    bool IsTriInt(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n, t4Vector& ipos,
                  t4Vector& inorm, float& param) const;
    bool Is2SidedTriInt(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n, t4Vector& ipos,
                        t4Vector& inorm, float& param) const;
    int IsBoxInt(const t3Vector& bMin, const t3Vector& bMax, tIntersectInfo* ti, int num) const;
    bool IsInBoxTransformed(const t3Vector& min, const t3Vector& max) const;

    /* 0x60 */ cRiderSphereTree* st;
    /* 0x64 */ cRiderSphereTree* origSt;
    /* 0x70 */ cRiderSphereTree localTree;
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_WORLDRIDER_H */
