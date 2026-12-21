// Copied from SSX 3 (the decomp's src/intersect/worldrider.cpp).
#include "common.h"
#include "intersect/worldrider.h"
#include "vector.h"
#include "intersect/intersectinfo.h"
#include "intersect/tree.h"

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

bool cWorldRider::IsInBoxTransformed(const t3Vector& min, const t3Vector& max) const
{
    t4Vector r(st->boundRad, st->boundRad, st->boundRad, 0.0f);
    t4Vector lo = st->boundCen - r;
    t4Vector hi = st->boundCen + r;
    return max.x >= lo.x && min.x <= hi.x && max.y >= lo.y && min.y <= hi.y && max.z >= lo.z && min.z <= hi.z;
}

void cWorldRider::Transform(const t4Matrix& matrix, float scale)
{
    localTree = *st;
    st = &localTree;
    localTree.ApplyTransform(matrix, scale);
    isTransformed = true;
}

void cWorldRider::UnTransform()
{
    st = origSt;
    isTransformed = false;
}

float cWorldRider::GetIdealParam() const
{
    return mPrecision != kIntPrecision_Low ? st->boundRad * 2.0f : -1.0f;
}

bool cWorldRider::IsTriInt(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n, t4Vector& ipos,
                      t4Vector& inorm, float& param) const
{
    t4Vector overlap;
    bool retVal = st->IsTriCollision(a, b, c, n, overlap, ipos);
    if (retVal) {
        param = ~overlap;
        inorm = overlap / param;
    }
    return retVal;
}

bool cWorldRider::Is2SidedTriInt(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n, t4Vector& ipos,
                      t4Vector& inorm, float& param) const
{
    t4Vector overlap;
    bool retVal = st->Is2SidedTriCollision(a, b, c, n, overlap, ipos);
    if (retVal) {
        param = ~overlap;
        inorm = overlap / param;
    }
    return retVal;
}

int cWorldRider::IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* ti, int num) const
{
    if (tree->IsRiderTreeCollision(st, ti->Inorm, ti->Ipos)) {
        ti->Iparam = ~ti->Inorm;
        ti->Inorm /= ti->Iparam;
        return 1;
    }
    return 0;
}

int cWorldRider::IsBoxInt(const t3Vector& bMin, const t3Vector& bMax, tIntersectInfo* ti, int num) const
{
    if (st->IsBoxCollision(bMin, bMax, ti->Inorm, ti->Ipos)) {
        ti->Iparam = ~ti->Inorm;
        ti->Inorm /= ti->Iparam;
        return 1;
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
