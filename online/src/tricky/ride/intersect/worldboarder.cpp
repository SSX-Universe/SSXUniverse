// Copied from SSX Tricky's decomp (intersect/worldboarder.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "intersect/worldboarder.h"
#include "intersect/tree.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).

// The test's box is the tree's bounds (SSX 3's body).
cWorldBoarder::cWorldBoarder(cBoarderSphereTree* tree, bool isLow)
{
    st = tree;
    Precision = isLow ? kIntPrecision_Low : kIntPrecision_Med;
    tree->GetMaskBoundBox(boxMin, boxMax);
    boxCenter = 0.5f * (boxMin + boxMax);
    HasIgnoredNormal = false;
    FrontOnly = false;
}

bool cWorldBoarder::IsIgnored(const t4Vector& normal, float t)
{
    return HasIgnoredNormal != 0 && normal * IgnoredNormal > 0.8f;
}

float cWorldBoarder::GetIdealParam() const
{
    return Precision != kIntPrecision_Low ? st->boundRad * 2.0f : -1.0f;
}

} // namespace ssx::online::tricky::ride
