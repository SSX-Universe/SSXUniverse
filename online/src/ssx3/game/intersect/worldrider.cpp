// Copied from SSX 3 (the decomp's src/intersect/worldrider.cpp).
#include "common.h"
#include "intersect/worldrider.h"
#include "vector.h"
#include "intersect/intersectinfo.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The test's box is the tree's masked bounds; low precision for the low-detail test.
cWorldRider::cWorldRider(cRiderSphereTree* tree, bool isLow)
{
    origSt = tree;
    st = tree;
    mPrecision = isLow ? kIntPrecision_Low : kIntPrecision_Med;
    tree->GetMaskBoundBox(boxMin, boxMax);
    boxCenter = (boxMin + boxMax) * 0.5f;
}

cWorldRider::~cWorldRider()
{
}

float cWorldRider::GetIdealParam() const
{
    return mPrecision != kIntPrecision_Low ? st->boundRad * 2.0f : -1.0f;
}

} // namespace ssx::online::ssx3::game
