// Copied from SSX 3 (the decomp's src/intersect/worldsphtree.cpp).
#include "common.h"
#include "intersect/intersectinfo.h"
#include "intersect/tree.h"
#include "intersect/worldsphtree.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

cWorldSphTree::cWorldSphTree(bxSphereTree* tree, bool isLow)
{
    if (isLow) {
        mPrecision = kIntPrecision_Low;
    } else {
        mPrecision = kIntPrecision_Med;
    }
    st = origSt = tree;
    t4Vector center = tree->transCenter;
    float radius = tree->GetRadius();
    t4Vector corner;
    corner.x = center.x + radius;
    corner.y = center.y + radius;
    corner.z = center.z + radius;
    corner.w = 1.0f;
    boxCenter = center;
    boxMax = corner;
    corner.x = center.x - radius;
    corner.y = center.y - radius;
    corner.z = center.z - radius;
    corner.w = 1.0f;
    boxMin = corner;
    localTree = new bxSphereTree;
}

cWorldSphTree::~cWorldSphTree()
{
    delete localTree;
}

bool cWorldSphTree::IsInBoxTransformed(const t3Vector& lo, const t3Vector& hi) const
{
    t4Vector extent(st->GetRadius(), st->GetRadius(), st->GetRadius(), 0.0f);
    t4Vector max = st->transCenter + extent;
    t4Vector min = st->transCenter - extent;
    if ((lo.x > max.x && min.x < lo.x) || (hi.x < max.x && hi.x < min.x)) {
        return false;
    }
    if ((lo.y > max.y && min.y < lo.y) || (hi.y < max.y && hi.y < min.y)) {
        return false;
    }
    if ((lo.z > max.z && min.z < lo.z) || (hi.z < max.z && hi.z < min.z)) {
        return false;
    }
    return true;
}

// The shape's diameter, or -1 when it has no precision level.
float cWorldSphTree::GetIdealParam() const
{
    return mPrecision != kIntPrecision_Low ? st->GetRadius() * 2.0f : -1.0f;
}

// Transforms a local copy of the tree and uses that from now on.
void cWorldSphTree::Transform(const t4Matrix& matrix, float scale)
{
    *localTree = *st;
    st = localTree;
    localTree->TransformRel(matrix, scale);
    isTransformed = true;
}

void cWorldSphTree::UnTransform()
{
    st = origSt;
    isTransformed = false;
}

bool cWorldSphTree::IsTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                             t4Vector& point, t4Vector& hitNormal, float& t) const
{
    t4Vector offset;
    bool hit = st->IsTriCollision(p0, p1, p2, normal, offset, point);
    if (hit) {
        t = ~offset;
        hitNormal = offset / t;
    }
    return hit;
}

bool cWorldSphTree::Is2SidedTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                                   t4Vector& point, t4Vector& hitNormal, float& t) const
{
    t4Vector offset;
    bool hit = st->Is2SidedTriCollision(p0, p1, p2, normal, offset, point);
    if (hit) {
        t = ~offset;
        hitNormal = offset / t;
    }
    return hit;
}

int cWorldSphTree::IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* ti, int num) const
{
    if (st->IsTreeCollision(*tree, ti->Inorm, ti->Ipos)) {
        ti->Iparam = ~ti->Inorm;
        ti->Inorm /= ti->Iparam;
        return 1;
    }
    return 0;
}

int cWorldSphTree::IsBoxInt(const t3Vector& bMin, const t3Vector& bMax, tIntersectInfo* ti, int num) const
{
    if (st->IsBoxCollision(bMin, bMax, ti->Inorm, ti->Ipos)) {
        ti->Iparam = ~ti->Inorm;
        ti->Inorm /= ti->Iparam;
        return 1;
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
