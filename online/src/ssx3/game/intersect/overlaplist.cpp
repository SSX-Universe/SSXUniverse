// Copied from SSX 3 (the decomp's src/intersect/overlaplist.cpp).
#include "common.h"
#include "intersect/intersectorder.h"
#include "intersect/overlaplist.h"
#include "intersect/intersectinfo.h"
#include "outside.h"
#include "intersect/worldinttypes.h"
#include "eamath.h"
#include "object/railmodifier.h"
#include "object/spline3d.h"

namespace ssx::online::ssx3::game {

// ONLINE: what is near is looked up by the course itself (cBXNash, outside.h).
int cOverlapList::terrainIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, tIntHint* hint)
{
    return nash->terrainIntersect(test, info, max, hint);
}

float cOverlapList::terrainIntersect(cWorldIntersectType& test, tIntersectInfo& info, tIntHint* hint)
{
    tIntersectInfo hits[64];
    int count = terrainIntersect(test, hits, 64, hint);
    if (count == 0) {
        return -1.0f;
    }

    int best = 0;
    float ideal = test.GetIdealParam();
    float bestDist = EA::Math::fAbs(hits[0].Iparam - ideal);
    for (int i = 1; i < count; i++) {
        float dist = EA::Math::fAbs(hits[i].Iparam - ideal);
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        } else if (dist == bestDist) {
            if (orderIntersectInfo(hits[i], hits[best])) {
                best = i;
            }
        }
    }
    info = hits[best];
    return info.Iparam;
}

float cBXNash::terrainIntersect(cWorldIntersectType& test, tIntersectInfo& info, tIntHint* hint)
{
    tIntersectInfo hits[64];
    int count = terrainIntersect(test, hits, 64, hint);
    if (count == 0) {
        return -1.0f;
    }

    int best = 0;
    float ideal = test.GetIdealParam();
    float bestDist = EA::Math::fAbs(hits[0].Iparam - ideal);
    for (int i = 1; i < count; i++) {
        float dist = EA::Math::fAbs(hits[i].Iparam - ideal);
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        } else if (dist == bestDist) {
            if (orderIntersectInfo(hits[i], hits[best])) {
                best = i;
            }
        }
    }
    info = hits[best];
    return info.Iparam;
}

float cBXNash::staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo& info, bool includeridable)
{
    tIntersectInfo hits[128];
    int count = staticObjectIntersect(test, hits, 128, includeridable);
    if (count == 0) {
        return -1.0f;
    }

    int best = 0;
    float ideal = test.GetIdealParam();
    float bestDist = EA::Math::fAbs(hits[0].Iparam - ideal);
    for (int i = 1; i < count; i++) {
        float dist = EA::Math::fAbs(hits[i].Iparam - ideal);
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        } else if (dist == bestDist) {
            if (orderIntersectInfo(hits[i], hits[best])) {
                best = i;
            }
        }
    }
    info = hits[best];
    return info.Iparam;
}

int cOverlapList::staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, bool unknown)
{
    return nash->staticObjectIntersect(test, info, max, unknown);
}

int cOverlapList::splineIntersect(const t4Vector& point, tIntersectInfo* info, unsigned int flags, float radius)
{
    return nash->splineIntersect(point, info, flags, radius);
}

} // namespace ssx::online::ssx3::game
