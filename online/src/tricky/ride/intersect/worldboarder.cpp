// Copied from SSX Tricky's decomp (intersect/worldboarder.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "intersect/worldboarder.h"
#include "intersect/tree.h"
#include "math/eamath.h"

#include <algorithm>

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

bool cWorldBoarder::IsTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2,
                             const t4Vector& normal, t4Vector& point, t4Vector& hitNormal, float& param) const
{
    t4Vector overlap;
    bool hit;
    if (FrontOnly) {
        hit = st->IsTriFrontCollision(p0, p1, p2, normal, overlap, point);
    } else {
        hit = st->IsTriCollision(p0, p1, p2, normal, overlap, point);
    }
    if (hit) {
        param = ~overlap;
        if (!(param > 0.0f)) return false; // ONLINE: only just touching, which has no way out and no normal
        hitNormal = overlap / param;
    }
    return hit;
}

bool cWorldBoarder::Is2SidedTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2,
                                   const t4Vector& normal, t4Vector& point, t4Vector& hitNormal, float& param) const
{
    t4Vector overlap;
    bool hit = st->Is2SidedTriCollision(p0, p1, p2, normal, overlap, point);
    if (hit) {
        param = ~overlap;
        if (!(param > 0.0f)) return false; // ONLINE: as above
        hitNormal = overlap / param;
    }
    return hit;
}

bool cWorldBoarder::IsBoxInt(const t3Vector& bMin, const t3Vector& bMax, t4Vector* point, t4Vector* hitNormal,
                             float* param) const
{
    t4Vector overlap;
    bool hit = st->IsBoxCollision(bMin, bMax, overlap, *point);
    if (hit) {
        *param = ~overlap;
        if (!(*param > 0.0f)) return false; // ONLINE: as above
        *hitNormal = overlap / *param;
    }
    return hit;
}

// ONLINE: cWorldIntersectType::IsPatchInt (intersect/worldinttypes.cpp) for a body, without the hint: only lines give one. The
// points are the engine's, and what the game keeps of each cell is worked out each time.
bool cWorldBoarder::IsPatchInt(std::span<const Vec3, 100> points, t4Vector& point, t4Vector& normal, float& t) const
{
    // At low precision a cell takes in 3 by 3 of the patch's 9 by 9 cells, whose corners are in rows of 10.
    const int step = Precision == kIntPrecision_Low ? 3 : 1;
    const int cells = 9 / step;
    const auto at = [&](int i, int j) {
        const Vec3 p = points[i * step * 10 + j * step] * 100.0f;
        return t4Vector(p.x, p.y, p.z, 1.0f);
    };
    for (int i = 0; i < cells; i++) {
        for (int j = 0; j < cells; j++) {
            const t4Vector v00 = at(i, j), v10 = at(i + 1, j), v01 = at(i, j + 1), v11 = at(i + 1, j + 1);
            const auto apart = [&](float a, float b, float c, float d, float low, float high) {
                return std::max(std::max(a, b), std::max(c, d)) <= low || std::min(std::min(a, b), std::min(c, d)) >= high;
            };
            if (apart(v00.Vector.X, v10.Vector.X, v01.Vector.X, v11.Vector.X, boxMin.Vector.X, boxMax.Vector.X) ||
                apart(v00.Vector.Y, v10.Vector.Y, v01.Vector.Y, v11.Vector.Y, boxMin.Vector.Y, boxMax.Vector.Y) ||
                apart(v00.Vector.Z, v10.Vector.Z, v01.Vector.Z, v11.Vector.Z, boxMin.Vector.Z, boxMax.Vector.Z)) {
                continue;
            }
            const auto meets = [&](const t4Vector& a, const t4Vector& b, const t4Vector& c) {
                const t4Vector cross = (a - b) % (b - c);
                return ~cross > 1e-3f && IsTriInt(a, b, c, !cross, point, normal, t); // the engine's patches may have cells of no size
            };
            if (meets(v11, v10, v01) || meets(v01, v10, v00)) {
                return true;
            }
        }
    }
    return false;
}

// ONLINE: instanceIntersect (intersect/intersect.cpp) for one mesh, which is what each of the engine's solid things is, with
// cWorldIntersectType::IsMeshInt and bxSphereTree::IsRiderTreeCollision (intersect/bxtree.cpp).
bool cWorldBoarder::IsSolidInt(const SolidShape& shape, const Placement& place, float size, t4Vector& point, t4Vector& normal, float& t) const
{
    // The test is moved into the mesh's space, and a hit back into the world.
    cBoarderSphereTree tree = *st;
    const auto into = [&](const t4Vector& v) {
        const Vec3 to = Vec3{v.Vector.X, v.Vector.Y, v.Vector.Z} - place.offset * 100.0f;
        return t4Vector(Dot(to, place.x) / size, Dot(to, place.y) / size, Dot(to, place.z) / size, 1.0f);
    };
    tree.boundCen = into(tree.boundCen);
    tree.boundRad /= size;
    for (int i = 0; i < tree.Count; i++) {
        tree.Spheres[i].Center = into(tree.Spheres[i].Center);
        tree.Spheres[i].Radius /= size;
    }
    cWorldBoarder test = *this;
    test.st = &tree;
    const auto four = [](Vec3 v, float times, float w) { return t4Vector(v.x * times, v.y * times, v.z * times, w); };
    bool hit = false;
    if (!shape.balls.empty()) {
        // Every sphere counts here, not only the active ones.
        const auto meets = [&](const t4Vector& center, float radius) {
            for (const Ball& leaf : shape.balls) {
                t4Vector delta = center - four(leaf.centre, 100.0f, 1.0f);
                float sum = radius + leaf.radius * 100.0f;
                float distSq = delta * delta;
                if (distSq < sum * sum && distSq > 0.0f) {
                    normal = !delta;
                    t = sum - EA::Math::fSqrt(distSq);
                    point = center - normal * (radius - t);
                    return true;
                }
            }
            return false;
        };
        hit = meets(tree.boundCen, tree.boundRad);
        if (hit && tree.Count != 0) {
            hit = false;
            for (int i = 0; i < tree.Count && !hit; i++) {
                hit = meets(tree.Spheres[i].Center, tree.Spheres[i].Radius);
            }
        }
    } else if (shape.faces.empty()) {
        const Vec3 low = shape.low * 100.0f, high = shape.high * 100.0f;
        hit = test.IsBoxInt(t3Vector(low.x, low.y, low.z), t3Vector(high.x, high.y, high.z), &point, &normal, &t);
    } else {
        const Vec3 middle = Vec3{tree.boundCen.Vector.X, tree.boundCen.Vector.Y, tree.boundCen.Vector.Z} * 0.01f;
        const float reach = tree.boundRad * 0.01f;
        const auto apart = [&](float a, float b, float c, float from) { return std::max(a, std::max(b, c)) < from - reach || std::min(a, std::min(b, c)) > from + reach; };
        t4Vector hitPoint;
        t4Vector hitDir;
        float depth;
        float ideal = GetIdealParam();
        float best = 1.0e30f; // no hit yet
        for (const auto& face : shape.faces) {
            const Vec3 a = shape.points[face[0]], b = shape.points[face[1]], c = shape.points[face[2]];
            if (apart(a.x, b.x, c.x, middle.x) || apart(a.y, b.y, c.y, middle.y) || apart(a.z, b.z, c.z, middle.z)) {
                continue;
            }
            const Vec3 cross = Cross(b - a, c - a);
            if (!(Length(cross) > 1e-7f)) {
                continue;
            }
            const t4Vector out = four(Normalised(cross), 1.0f, 0.0f);
            const t4Vector v0 = four(a, 100.0f, 1.0f), v1 = four(b, 100.0f, 1.0f), v2 = four(c, 100.0f, 1.0f);
            const bool meets = shape.bothSides ? test.Is2SidedTriInt(v0, v1, v2, out, hitPoint, hitDir, depth) : test.IsTriInt(v0, v1, v2, out, hitPoint, hitDir, depth);
            if (!meets) {
                continue;
            }
            if (EA::Math::fAbs(depth - ideal) < EA::Math::fAbs(best - ideal)) {
                point = hitPoint;
                normal = hitDir;
                t = depth;
                if (ideal < 0.0f) {
                    best = depth;
                    break;
                }
            }
            best = depth; // the original does this for every hit, not only for a better one
        }
        hit = best != 1.0e30f;
    }
    if (!hit) {
        return false;
    }
    const Vec3 p = place.offset * 100.0f + (place.x * point.Vector.X + place.y * point.Vector.Y + place.z * point.Vector.Z) * size;
    const Vec3 n = place.x * normal.Vector.X + place.y * normal.Vector.Y + place.z * normal.Vector.Z;
    point = four(p, 1.0f, 1.0f);
    normal = four(n, 1.0f, 0.0f);
    t *= size;
    return true;
}

float cWorldBoarder::GetIdealParam() const
{
    return Precision != kIntPrecision_Low ? st->boundRad * 2.0f : -1.0f;
}

} // namespace ssx::online::tricky::ride
