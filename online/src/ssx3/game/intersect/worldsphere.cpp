// Copied from SSX 3 (the decomp's src/intersect/worldsphere.cpp).
#include "common.h"
#include "eamath.h"
#include "intersect/worldsphere.h"
#include "intersect/intersectinfo.h"
#include "intersect/tree.h"

namespace ssx::online::ssx3::game {

bool gIsBoxSphereInt(const t3Vector& boxMin, const t3Vector& boxMax, const t4Vector& center, float radius,
                     t4Vector& normal, t4Vector& dir, float& distance);

cWorldSphere::cWorldSphere(const t4Vector& center, float radius, bool isLow)
{
    if (isLow) {
        mPrecision = kIntPrecision_Low;
    } else {
        mPrecision = kIntPrecision_Med;
    }
    cen = origCen = center;
    origRad = rad = radius;
    t4Vector corner;
    corner.x = center.x + radius;
    corner.y = center.y + radius;
    corner.z = center.z + radius;
    corner.w = 1.0f;
    boxMax = corner;
    corner.x = center.x - radius;
    corner.y = center.y - radius;
    corner.z = center.z - radius;
    corner.w = 1.0f;
    boxMin = corner;
    boxCenter = center;
}

bool cWorldSphere::IsInBoxTransformed(const t3Vector& lo, const t3Vector& hi) const
{
    t4Vector extent(rad, rad, rad, 0.0f);
    t4Vector max = cen + extent;
    t4Vector min = cen - extent;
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

void cWorldSphere::Transform(const t4Matrix& matrix, float scale)
{
    cen = matrix * origCen;
    rad = scale * origRad;
    isTransformed = true;
}

void cWorldSphere::UnTransform()
{
    cen = origCen;
    rad = origRad;
    isTransformed = false;
}

int cWorldSphere::IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* info, int max) const
{
    if (tree->IsSphereCollision(cen, rad, info->Inorm, info->Ipos)) {
        float length = ~info->Inorm;
        info->Iparam = length;
        info->Inorm /= length;
        return 1;
    }
    return 0;
}

int cWorldSphere::IsBoxInt(const t3Vector& min, const t3Vector& max, tIntersectInfo* info, int maxHits) const
{
    return gIsBoxSphereInt(min, max, cen, rad, info->Ipos, info->Inorm, info->Iparam) != 0;
}

bool cWorldSphere::IsTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                            t4Vector& point, t4Vector& hitNormal, float& t) const
{
    float dist;
    if (isIntersectingPlane(normal, p0, dist)) {
        point = cen - normal * dist;
        if (gIsPointInsideTri(p0, p1, p2, point, 0.0001f)) {
            hitNormal = normal;
            t = rad - dist;
            return true;
        }
        if (edgeSphereCollision(p0, p1, p2)) {
            hitNormal = normal;
            t = rad - dist;
            return true;
        }
    }
    return false;
}

bool cWorldSphere::Is2SidedTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2,
                                  const t4Vector& normal, t4Vector& point, t4Vector& hitNormal, float& t) const
{
    t4Vector n = normal;
    float dist;
    if (isIntersectingPlane(normal, p0, dist)) {
        if (dist < 0.0f) {
            dist = -dist;
            n *= -1.0f;
        }
        point = cen - n * dist;
        if (gIsPointInsideTri(p0, p1, p2, point, 0.0001f) || edgeSphereCollision(p0, p1, p2)) {
            hitNormal = n;
            t = rad - dist;
            return true;
        }
    }
    return false;
}

float planeDistance(const t4Vector& a, const t4Vector& b)
{
    return -(a * b);
}

t4Vector closestPointOnLine(const t4Vector& a, const t4Vector& b, const t4Vector& p)
{
    t4Vector toPoint = p - a;
    t4Vector edge = b - a;
    t4Vector dir = !edge;
    float t = dir * toPoint;
    float length = ~edge;
    if (t <= 0.0f) {
        return a;
    }
    if (length <= t) {
        return b;
    }
    t4Vector point = a + dir * t;
    return point;
}

bool cWorldSphere::edgeSphereCollision(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2) const
{
    t4Vector closest;
    t4Vector tri[3] = { p0, p1, p2 };
    for (int i = 0; i < 3; i++) {
        closest = closestPointOnLine(tri[i], tri[(i + 1) % 3], cen);
        t4Vector offset = cen - closest;
        if (~offset < rad) {
            return true;
        }
    }
    return false;
}

bool cWorldSphere::isIntersectingPlane(const t4Vector& normal, const t4Vector& point, float& dist) const
{
    float offset = planeDistance(normal, point);
    dist = normal * cen + offset;
    return EA::Math::fAbs(dist) < rad;
}

} // namespace ssx::online::ssx3::game
