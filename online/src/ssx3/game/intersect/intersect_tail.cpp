// Copied from SSX 3 (the decomp's src/intersect/intersect_tail.cpp).
#include "common.h"
#include "intersect/worldsphere.h"
#include "intersect/nash.h"
#include "intersect/nashcallbacks.h"
#include "intersect/bxnash.h"
#include "object/flexrailnode.h"
#include "object/railmodifier.h"
#include "object/spline3d.h"

namespace ssx::online::ssx3::game {

// Twice the radius, or -1 for a low-precision test (PSP name).
float cWorldSphere::GetIdealParam() const
{
    if (mPrecision == kIntPrecision_Low)
        return -1.0f;
    return rad * 2.0f;
}

template void nash::Cell::descend(const OverlapInstancesCallback& callback) const;

template void nash::Cell::descend(const OverlapTypedCallback& callback) const;

template void nash::Cell::descend(const OverlapPatchesAndInstancesCallback& callback) const;

template void nash::Cell::descend(const OverlapEverythingCallback& callback) const;

template void nash::Cell::descend(const TerrainCallback& callback) const;

template void nash::Cell::descend(const StaticObjectCallback& callback) const;

template void nash::Cell::descend(const SplineCallback& callback) const;

// The $I stub of func_003400D8's unit: it runs the construction half of that unit's static initialiser.
// Unnamed (src/intersect/intersect_init): the unit's initialiser; the second argument is compared with 0xFFFF.
void func_003400D8(int unknown1, int unknown2);

void func_00341368()
{
    func_003400D8(1, 0xFFFF);
}

} // namespace ssx::online::ssx3::game
