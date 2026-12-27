// Copied from SSX Tricky's copy in SSX Online (intersect/worldline.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INTERSECT_WORLDLINE_H
#define RIDE1_INTERSECT_WORLDLINE_H

#include "riding.h"
#include "intersect/patchrecord.h"
#include "intersect/worldinttypes.h"

namespace ssx::online::ssx1::ride {
// A line segment test (SSX 3 name and layout, as far as Tricky's code shows it). Size 0xA0.
class cWorldLine : public cWorldIntersectType {
public:
    cWorldLine(const t4Vector& start, const t4Vector& end, float ideal, tIntPrecision precision);
    virtual float GetIdealParam() const;
    /* 0x50 */ t4Vector p0;
    /* 0x60 */ t4Vector dp;
    /* 0x90 */ float idealParam;
};

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INTERSECT_WORLDLINE_H */
