// Copied from SSX (2000)'s decomp (intersect/riderspheretree.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "intersect/worldboarder.h"
#include "math/eamath.h"
#include <string.h>
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Whether point lies inside the triangle a, b, c (intersect/treedef.cpp). ONLINE: as the game's micro code works it out.
static bool gIsPointInsideTri(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& point, float)
{
    t4Vector ab = b - a;
    t4Vector n = ab % (c - a);
    return (ab % (point - a)) * n >= 0.0f && ((c - b) % (point - b)) * n >= 0.0f && ((a - c) % (point - c)) * n >= 0.0f;
}

// Whether a sphere touches a box from the inside of one of its slabs: for each axis on which the centre lies within the
// box's other two extents, takes the nearer face the sphere reaches (intersect/treedef.cpp).
static bool gIsBoxSphereInt(const t3Vector& bMin, const t3Vector& bMax, const t4Vector& cen, float rad, t4Vector& ipos,
                     t4Vector& inorm, float& param)
{
    const float kBoxSphereInfinity = 1e30f;
    float minP;
    float maxP;
    param = kBoxSphereInfinity;
    if (cen.Vector.Y >= bMin.Vector.Y && cen.Vector.Y <= bMax.Vector.Y &&
        cen.Vector.Z >= bMin.Vector.Z && cen.Vector.Z <= bMax.Vector.Z) {
        minP = cen.Vector.X - bMin.Vector.X + rad;
        maxP = bMax.Vector.X - cen.Vector.X + rad;
        if (minP >= 0.0f && maxP >= 0.0f) {
            if (minP < param) {
                ipos = cen;
                ipos.Vector.X = bMin.Vector.X;
                param = minP;
                inorm = t4Vector(-1.0f, 0.0f, 0.0f, 0.0f);
            }
            if (maxP < param) {
                ipos = cen;
                ipos.Vector.X = bMax.Vector.X;
                param = maxP;
                inorm = t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
            }
        }
    }
    if (cen.Vector.X >= bMin.Vector.X && cen.Vector.X <= bMax.Vector.X &&
        cen.Vector.Z >= bMin.Vector.Z && cen.Vector.Z <= bMax.Vector.Z) {
        minP = cen.Vector.Y - bMin.Vector.Y + rad;
        maxP = bMax.Vector.Y - cen.Vector.Y + rad;
        if (minP >= 0.0f && maxP >= 0.0f) {
            if (minP < param) {
                ipos = cen;
                ipos.Vector.Y = bMin.Vector.Y;
                param = minP;
                inorm = t4Vector(0.0f, -1.0f, 0.0f, 0.0f);
            }
            if (maxP < param) {
                ipos = cen;
                ipos.Vector.Y = bMax.Vector.Y;
                param = maxP;
                inorm = t4Vector(0.0f, 1.0f, 0.0f, 0.0f);
            }
        }
    }
    if (cen.Vector.Y >= bMin.Vector.Y && cen.Vector.Y <= bMax.Vector.Y &&
        cen.Vector.X >= bMin.Vector.X && cen.Vector.X <= bMax.Vector.X) {
        minP = cen.Vector.Z - bMin.Vector.Z + rad;
        maxP = bMax.Vector.Z - cen.Vector.Z + rad;
        if (minP >= 0.0f && maxP >= 0.0f) {
            if (minP < param) {
                ipos = cen;
                ipos.Vector.Z = bMin.Vector.Z;
                param = minP;
                inorm = t4Vector(0.0f, 0.0f, -1.0f, 0.0f);
            }
            if (maxP < param) {
                ipos = cen;
                ipos.Vector.Z = bMax.Vector.Z;
                param = maxP;
                inorm = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
            }
        }
    }
    return param != kBoxSphereInfinity;
}

extern const float kBoarderSphereMasses[18]; // the masses of a boarder's collision spheres

cBoarderSphereTree::cBoarderSphereTree()
{
}

cBoarderSphereTree::cBoarderSphereTree(const cBoarderSphereTree& other)
{
    *this = other;
}

// Sets the spheres' radii and turns them all on; the bounding sphere's radius is 100 times size.
void cBoarderSphereTree::init(float size)
{
    sphMask = 0xFFFFFFFF;
    Count = 18;
    MEM_fill(Spheres, 0, sizeof(Spheres));
    Spheres[0].Radius = 25.0f;
    Spheres[1].Radius = 20.0f;
    Spheres[2].Radius = 15.0f;
    Spheres[3].Radius = 15.0f;
    Spheres[4].Radius = 15.0f;
    Spheres[5].Radius = 15.0f;
    Spheres[6].Radius = 10.0f;
    Spheres[7].Radius = 10.0f;
    Spheres[8].Radius = 25.0f;
    Spheres[9].Radius = 25.0f;
    Spheres[10].Radius = 20.0f;
    Spheres[11].Radius = 20.0f;
    Spheres[12].Radius = 30.0f;
    Spheres[13].Radius = 30.0f;
    Spheres[14].Radius = 20.0f;
    Spheres[15].Radius = 20.0f;
    Spheres[16].Radius = 20.0f;
    Spheres[17].Radius = 20.0f;
    boundRad = size * 100.0f;
}

// Sets the rider's bones, whose places Update reads.
void cBoarderSphereTree::setBones(t4Matrix* bones)
{
    Bones = bones;
}

// Copies the bounding sphere and all 18 spheres.
cBoarderSphereTree& cBoarderSphereTree::operator=(const cBoarderSphereTree& other)
{
    Bones = other.Bones;
    boundRad = other.boundRad;
    boundCen = other.boundCen;
    Count = other.Count;
    sphMask = other.sphMask;
    MEM_copy(Spheres, other.Spheres, sizeof(Spheres));
    return *this;
}

cBoarderSphereTree::~cBoarderSphereTree()
{
}

// Moves the spheres to the bones; the last four lie on the line through spheres 12 and 13.
void cBoarderSphereTree::Update()
{
    Spheres[0].Center = getMatrixPosition(Bones[2]);
    ASSERT(Spheres[0].Center.w() == 1.0f);
    Spheres[1].Center = getMatrixPosition(Bones[4]);
    ASSERT(Spheres[1].Center.w() == 1.0f);
    Spheres[2].Center = getMatrixPosition(Bones[6]);
    ASSERT(Spheres[2].Center.w() == 1.0f);
    Spheres[3].Center = getMatrixPosition(Bones[10]);
    ASSERT(Spheres[3].Center.w() == 1.0f);
    Spheres[4].Center = getMatrixPosition(Bones[7]);
    ASSERT(Spheres[4].Center.w() == 1.0f);
    Spheres[5].Center = getMatrixPosition(Bones[11]);
    ASSERT(Spheres[5].Center.w() == 1.0f);
    Spheres[6].Center = getMatrixPosition(Bones[8]);
    ASSERT(Spheres[6].Center.w() == 1.0f);
    Spheres[7].Center = getMatrixPosition(Bones[12]);
    ASSERT(Spheres[7].Center.w() == 1.0f);
    Spheres[8].Center = getMatrixPosition(Bones[13]);
    ASSERT(Spheres[8].Center.w() == 1.0f);
    Spheres[9].Center = getMatrixPosition(Bones[16]);
    ASSERT(Spheres[9].Center.w() == 1.0f);
    Spheres[10].Center = getMatrixPosition(Bones[14]);
    ASSERT(Spheres[10].Center.w() == 1.0f);
    Spheres[11].Center = getMatrixPosition(Bones[17]);
    ASSERT(Spheres[11].Center.w() == 1.0f);
    Spheres[12].Center = getMatrixPosition(Bones[15]);
    ASSERT(Spheres[12].Center.w() == 1.0f);
    Spheres[13].Center = getMatrixPosition(Bones[18]);
    ASSERT(Spheres[13].Center.w() == 1.0f);
    boundCen = (Spheres[8].Center + Spheres[9].Center) * 0.5f;
    ASSERT(boundCen.w() == 1.0f);
    t4Vector direction = !(Spheres[12].Center - Spheres[13].Center);
    t4Vector middle = (Spheres[12].Center + Spheres[13].Center) * 0.5f;
    ASSERT(middle.w() == 1.0f);
    ASSERT(direction.w() == 0.0f);
    Spheres[14].Center = middle + direction * 70.0f;
    ASSERT(Spheres[14].Center.w() == 1.0f);
    Spheres[15].Center = middle + direction * -70.0f;
    ASSERT(Spheres[15].Center.w() == 1.0f);
    Spheres[16].Center = middle + direction * 45.0f;
    ASSERT(Spheres[16].Center.w() == 1.0f);
    Spheres[17].Center = middle + direction * -45.0f;
    ASSERT(Spheres[17].Center.w() == 1.0f);
    for (int i = 0; i < Count; i++) {
        ASSERT(Spheres[i].Center.Vector.W == 1.0f);
    }
}

// Moves all the spheres by an offset.
void cBoarderSphereTree::ApplyOffset(const t4Vector& offset)
{
    boundCen += offset;
    for (int i = 0; i < Count; i++) {
        Spheres[i].Center += offset;
    }
}

// Adds up a boarder's collision spheres: their mass, its centre and the inertia matrix about it.
void getMassProperties(const cBoarderSphereTree* spheres, float& mass, t4Vector& center, float* inertia)
{
    mass = 0.0f;
    center = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    MEM_fill(inertia, 0, 9 * sizeof(float));
    for (int i = 0; i < spheres->Count; i++) {
        mass += kBoarderSphereMasses[i];
        center += spheres->Spheres[i].Center * kBoarderSphereMasses[i];
    }
    center /= mass;
    for (int i = 0; i < spheres->Count; i++) {
        t3Vector at;
        t4Vector offset = spheres->Spheres[i].Center - center;
        float weight = kBoarderSphereMasses[i];
        at = asVector3(offset);
        inertia[0] += weight * (at.Vector.Y * at.Vector.Y + at.Vector.Z * at.Vector.Z);
        inertia[4] += weight * (at.Vector.Z * at.Vector.Z + at.Vector.X * at.Vector.X);
        inertia[8] += weight * (at.Vector.X * at.Vector.X + at.Vector.Y * at.Vector.Y);
        inertia[3] -= weight * (at.Vector.X * at.Vector.Y);
        inertia[6] -= weight * (at.Vector.X * at.Vector.Z);
        inertia[1] -= weight * (at.Vector.X * at.Vector.Y);
        inertia[7] -= weight * (at.Vector.Y * at.Vector.Z);
        inertia[2] -= weight * (at.Vector.X * at.Vector.Z);
        inertia[5] -= weight * (at.Vector.Y * at.Vector.Z);
    }
}

// The masses of a boarder's collision spheres.
extern const float kBoarderSphereMasses[18] = {
    4.0f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 4.0f, 4.0f, 2.0f, 2.0f, 2.0f, 2.0f, 3.0f, 3.0f, 3.0f,
    3.0f,
};

// The box around all the spheres, active or not, and the centre of the bounding sphere.
void cBoarderSphereTree::GetBoundBox(tBoundBox& box) const
{
    box.MaxPoint = boundCen;
    box.MinPoint = box.MaxPoint;
    int count = Count;
    for (int i = 0; i < count; i++) {
        const tBoarderSphere* s = &Spheres[i];
        ASSERT(s->Center.w() == 1.0f);
        ASSERT(s->Center.w() == 1.0f);
        float r = s->Radius;
        float v;
        if ((v = s->Center.Vector.X - r) < box.MinPoint.Vector.X) {
            box.MinPoint.Vector.X = v;
        }
        if ((v = s->Center.Vector.Y - r) < box.MinPoint.Vector.Y) {
            box.MinPoint.Vector.Y = v;
        }
        if ((v = s->Center.Vector.Z - r) < box.MinPoint.Vector.Z) {
            box.MinPoint.Vector.Z = v;
        }
        if (box.MaxPoint.Vector.X < (v = s->Center.Vector.X + r)) {
            box.MaxPoint.Vector.X = v;
        }
        if (box.MaxPoint.Vector.Y < (v = s->Center.Vector.Y + r)) {
            box.MaxPoint.Vector.Y = v;
        }
        if (box.MaxPoint.Vector.Z < (v = s->Center.Vector.Z + r)) {
            box.MaxPoint.Vector.Z = v;
        }
    }
}

// The box around the masked spheres (or the bounding sphere when no mask is set).
void cBoarderSphereTree::GetMaskBoundBox(t4Vector& min, t4Vector& max) const
{
    min.x() = 1e10f;
    min.y() = 1e10f;
    min.z() = 1e10f;
    min.w() = 1.0f;
    max.x() = -1e10f;
    max.y() = -1e10f;
    max.z() = -1e10f;
    max.w() = 1.0f;
    if (sphMask == 0) {
        min = boundCen - t4Vector(boundRad, boundRad, boundRad, 0.0f);
        max = boundCen + t4Vector(boundRad, boundRad, boundRad, 0.0f);
        return;
    }
    for (int i = 0; i < Count; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        t4Vector v(Spheres[i].Radius, Spheres[i].Radius, Spheres[i].Radius, 1.0f);
        t4Vector lo = Spheres[i].Center - v;
        if (lo.Vector.X < min.x()) {
            min.x() = lo.Vector.X;
        }
        if (lo.Vector.Y < min.y()) {
            min.y() = lo.Vector.Y;
        }
        if (lo.Vector.Z < min.z()) {
            min.z() = lo.Vector.Z;
        }
        lo = Spheres[i].Center + v;
        if (lo.Vector.X > max.x()) {
            max.x() = lo.Vector.X;
        }
        if (lo.Vector.Y > max.y()) {
            max.y() = lo.Vector.Y;
        }
        if (lo.Vector.Z > max.z()) {
            max.z() = lo.Vector.Z;
        }
    }
}

// Tests the bounding spheres, then each of this tree's spheres against each of the other's. On the first overlap,
// direction gets the push that takes the other tree out of this one. position is meant to be the contact point, but the
// original goes from the centre of this tree's sphere away from the other's, so it lies on the sphere's far side.
bool cBoarderSphereTree::IsRiderCollision(const cBoarderSphereTree& other, t4Vector& direction, t4Vector& position)
{
    t4Vector diff;
    float rad = other.boundRad + boundRad;
    diff = other.boundCen - boundCen;
    float distSq = diff * diff;
    float radSq = rad * rad;
    if (distSq < radSq) {
        for (int i = 0; i < Count; i++) {
            for (int j = 0; j < other.Count; j++) {
                rad = other.Spheres[j].Radius + Spheres[i].Radius;
                diff = other.Spheres[j].Center - Spheres[i].Center;
                distSq = diff * diff;
                radSq = rad * rad;
                if (distSq < radSq) {
                    t4Vector normal = !diff;
                    float depth = rad - EA::Math::fSqrt(distSq);
                    direction = normal * depth;
                    position = Spheres[i].Center - normal * (Spheres[i].Radius - depth);
                    return true;
                }
            }
        }
    }
    return false;
}

// Descriptive name: whether the sphere (squared radius radSq) reaches the segment from p along edge: v is the sphere's
// centre relative to p and vv its squared length.
static inline bool EdgeHitsSphere(const t4Vector& v, float vv, const t4Vector& edge, float radSq)
{
    float length = ~edge;
    float t = (v * edge) / length;
    if (t < 0.0f) {
        return false;
    }
    float perpSq = vv - t * t;
    if (radSq < perpSq) {
        return false;
    }
    if (length < t - EA::Math::fSqrt(radSq - perpSq)) {
        return false;
    }
    return true;
}

// Descriptive name: whether the sphere at centre with radius touches the triangle a, b, c: point (the centre dropped
// onto the plane) is inside it, the corner a is within the radius, or one of the three edges is.
static inline int SphereTouchesTri(const t4Vector& centre, float radius, const t4Vector& a, const t4Vector& b,
                                   const t4Vector& c, const t4Vector& point)
{
    if (gIsPointInsideTri(a, b, c, point, 0.0001f)) {
        return 1;
    }
    float radSq = radius * radius;
    t4Vector v = centre - a;
    float vv = v * v;
    if (vv < radSq) {
        return 1;
    }
    if (EdgeHitsSphere(v, vv, b - a, radSq)) {
        return 1;
    }
    if (EdgeHitsSphere(v, vv, c - a, radSq)) {
        return 1;
    }
    t4Vector w = centre - b;
    if (EdgeHitsSphere(w, w * w, c - b, radSq)) {
        return 1;
    }
    return 0;
}


// Tests the active spheres against a one-sided triangle; reports the deepest overlap (PSP name and signature).
bool cBoarderSphereTree::IsTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n,
                                      t4Vector& overlap, t4Vector& ipos)
{
    float dist = n * (boundCen - a);
    float radius = boundRad;
    if (radius < EA::Math::fAbs(dist)) {
        return false;
    }
    t4Vector point = boundCen - n * dist;
    if (!SphereTouchesTri(boundCen, radius, a, b, c, point)) {
        return false;
    }
    if (sphMask == 0) {
        overlap = n * (radius - dist);
        ipos = point;
        return true;
    }
    float best = 1.0e10f;
    for (int i = 0; i < Count; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        dist = n * (Spheres[i].Center - a);
        radius = Spheres[i].Radius;
        if (dist < radius && dist < best) {
            point = Spheres[i].Center - n * dist;
            if (SphereTouchesTri(Spheres[i].Center, radius, a, b, c, point)) {
                overlap = n * (radius - dist);
                ipos = point;
                best = dist;
            }
        }
    }
    return best != 1.0e10f;
}

// IsTriCollision for a tree whose centre must be in front of the triangle.
bool cBoarderSphereTree::IsTriFrontCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n,
                                      t4Vector& overlap, t4Vector& ipos)
{
    float dist = n * (boundCen - a);
    float radius = boundRad;
    if (dist < 0.0f) {
        return false;
    }
    if (radius < dist) {
        return false;
    }
    t4Vector point = boundCen - n * dist;
    if (!SphereTouchesTri(boundCen, radius, a, b, c, point)) {
        return false;
    }
    if (sphMask == 0) {
        overlap = n * (radius - dist);
        ipos = point;
        return true;
    }
    float best = 1.0e10f;
    for (int i = 0; i < Count; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        dist = n * (Spheres[i].Center - a);
        radius = Spheres[i].Radius;
        if (dist < radius && dist < best) {
            point = Spheres[i].Center - n * dist;
            if (SphereTouchesTri(Spheres[i].Center, radius, a, b, c, point)) {
                overlap = n * (radius - dist);
                ipos = point;
                best = dist;
            }
        }
    }
    return best != 1.0e10f;
}

// Tests the active spheres against a triangle from either side (the normal is flipped when the bound sphere is
// behind it); reports the deepest overlap (PSP name and signature).
bool cBoarderSphereTree::Is2SidedTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c,
                                              const t4Vector& n, t4Vector& overlap, t4Vector& ipos)
{
    t4Vector flipped = n;
    float dist = flipped * (boundCen - a);
    float radius = boundRad;
    if (radius < EA::Math::fAbs(dist)) {
        return false;
    }
    if (dist < 0.0f) {
        dist = -dist;
        flipped = -flipped;
    }
    t4Vector point = boundCen - flipped * dist;
    if (!SphereTouchesTri(boundCen, radius, a, b, c, point)) {
        return false;
    }
    if (sphMask == 0) {
        overlap = flipped * (radius - dist);
        ipos = point;
        return true;
    }
    float best = 1.0e10f;
    for (int i = 0; i < Count; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        dist = flipped * (Spheres[i].Center - a);
        radius = Spheres[i].Radius;
        if (dist < radius && dist < best) {
            point = Spheres[i].Center - flipped * dist;
            if (SphereTouchesTri(Spheres[i].Center, radius, a, b, c, point)) {
                overlap = flipped * (radius - dist);
                ipos = point;
                best = dist;
            }
        }
    }
    return best != 1.0e10f;
}

// Tests the box against the bounding sphere, then once more for each active sphere (retail passes the bounding
// sphere again each time), keeping the deepest hit.
bool cBoarderSphereTree::IsBoxCollision(const t3Vector& bMin, const t3Vector& bMax, t4Vector& overlap, t4Vector& ipos)
{
    t4Vector position;
    t4Vector normal;
    float depth;
    if (!gIsBoxSphereInt(bMin, bMax, boundCen, boundRad, position, normal, depth)) {
        return false;
    }
    if (sphMask == 0) {
        overlap = normal * depth;
        ipos = position;
        return true;
    }
    float best = -1.0f;
    for (int i = 0; i < Count; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        if (gIsBoxSphereInt(bMin, bMax, boundCen, boundRad, position, normal, depth) && depth > best) {
            overlap = normal * depth;
            ipos = position;
            best = depth;
        }
    }
    return best != -1.0f;
}

} // namespace ssx::online::ssx1::ride
