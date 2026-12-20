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
    float GetIdealParam() const;
    const cRiderSphereTree* spheres() const { return st; }

    /* 0x60 */ cRiderSphereTree* st;
    /* 0x64 */ cRiderSphereTree* origSt;
    /* 0x70 */ cRiderSphereTree localTree;
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_WORLDRIDER_H */
