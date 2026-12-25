// Copied from SSX Tricky's decomp (intersect/worldinttypes.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_INTERSECT_WORLDINTTYPES_H
#define RIDE_INTERSECT_WORLDINTTYPES_H

#include "riding.h"
#include "intersect/inthint.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "intersect/bxtree.h"
#include "intersect/patchrecord.h"

namespace ssx::online::tricky::ride {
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

} // namespace ssx::online::tricky::ride

#endif /* RIDE_INTERSECT_WORLDINTTYPES_H */
