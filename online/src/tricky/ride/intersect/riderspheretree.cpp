// Copied from SSX Tricky's decomp (intersect/riderspheretree.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "intersect/worldboarder.h"
#include "math/eamath.h"
#include "intersect/riderspheretree.h"

namespace ssx::online::tricky::ride {
// Descriptive name: The masses of a boarder's collision spheres.
extern const float kBoarderSphereMasses[18];

cBoarderSphereTree::cBoarderSphereTree()
{
}

cBoarderSphereTree::cBoarderSphereTree(const cBoarderSphereTree& other)
{
    *this = other;
}

// Sets the spheres' radii (Update shows where each one is) and turns them all on; the bounding sphere's radius is 100 times size.
void cBoarderSphereTree::init(float size)
{
    sphMask = 0xFFFFFFFF;
    Count = NUM_BOARDER_SPHERES;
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

void cBoarderSphereTree::setBones(t4Matrix* bones)
{
    Bones = bones;
}

// Copies the bounding sphere and all the others.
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

// Moves the spheres to the joints of the skeleton (tRiderJoint has their names); the last four lie on the line through the
// two feet, along the board.
void cBoarderSphereTree::Update()
{
    Spheres[0].Center = getMatrixPosition(Bones[2]); // the back
    Spheres[1].Center = getMatrixPosition(Bones[4]); // the head
    Spheres[2].Center = getMatrixPosition(Bones[6]); // the elbows
    Spheres[3].Center = getMatrixPosition(Bones[10]);
    Spheres[4].Center = getMatrixPosition(Bones[7]); // the wrists
    Spheres[5].Center = getMatrixPosition(Bones[11]);
    Spheres[6].Center = getMatrixPosition(Bones[8]); // the hands
    Spheres[7].Center = getMatrixPosition(Bones[12]);
    Spheres[8].Center = getMatrixPosition(Bones[13]); // the hips
    Spheres[9].Center = getMatrixPosition(Bones[16]);
    Spheres[10].Center = getMatrixPosition(Bones[14]); // the knees
    Spheres[11].Center = getMatrixPosition(Bones[17]);
    Spheres[12].Center = getMatrixPosition(Bones[15]); // the feet
    Spheres[13].Center = getMatrixPosition(Bones[18]);
    boundCen = 0.5f * (Spheres[8].Center + Spheres[9].Center);
    t4Vector direction = !(Spheres[12].Center - Spheres[13].Center);
    t4Vector middle = 0.5f * (Spheres[12].Center + Spheres[13].Center);
    Spheres[14].Center = middle + 70.0f * direction;
    Spheres[15].Center = middle + -70.0f * direction;
    Spheres[16].Center = middle + 45.0f * direction;
    Spheres[17].Center = middle + -45.0f * direction;
    for (int i = 0; i < Count; i++) { // the game has this empty loop
    }
}

void cBoarderSphereTree::ApplyOffset(const t4Vector& offset)
{
    boundCen += offset;
    for (int i = 0; i < Count; i++) {
        Spheres[i].Center += offset;
    }
}

// Descriptive name: adds up the mass of a rider's collision spheres, and works out its centre and the inertia about it.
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
        float weight = kBoarderSphereMasses[i];
        t3vect at;
        t4Vector offset = spheres->Spheres[i].Center - center;
        at = *ps2_ptr_cast<const t3vect*>(&offset);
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

void cBoarderSphereTree::GetBoundBox(tBoundBox& box) const
{
    box.MinPoint = box.MaxPoint = boundCen;
    int count = Count;
    for (int i = 0; i < count; i++) {
        const tBoarderSphere* sphere = &Spheres[i];
        float radius = sphere->Radius;
        float edge;
        if ((edge = sphere->Center.Vector.X - radius) < box.MinPoint.Vector.X) {
            box.MinPoint.Vector.X = edge;
        }
        if ((edge = sphere->Center.Vector.Y - radius) < box.MinPoint.Vector.Y) {
            box.MinPoint.Vector.Y = edge;
        }
        if ((edge = sphere->Center.Vector.Z - radius) < box.MinPoint.Vector.Z) {
            box.MinPoint.Vector.Z = edge;
        }
        if (box.MaxPoint.Vector.X < (edge = sphere->Center.Vector.X + radius)) {
            box.MaxPoint.Vector.X = edge;
        }
        if (box.MaxPoint.Vector.Y < (edge = sphere->Center.Vector.Y + radius)) {
            box.MaxPoint.Vector.Y = edge;
        }
        if (box.MaxPoint.Vector.Z < (edge = sphere->Center.Vector.Z + radius)) {
            box.MaxPoint.Vector.Z = edge;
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
        t4Vector extent(Spheres[i].Radius, Spheres[i].Radius, Spheres[i].Radius, 1.0f);
        t4Vector corner = Spheres[i].Center - extent;
        if (corner.Vector.X < min.x()) {
            min.x() = corner.Vector.X;
        }
        if (corner.Vector.Y < min.y()) {
            min.y() = corner.Vector.Y;
        }
        if (corner.Vector.Z < min.z()) {
            min.z() = corner.Vector.Z;
        }
        corner = Spheres[i].Center + extent;
        if (corner.Vector.X > max.x()) {
            max.x() = corner.Vector.X;
        }
        if (corner.Vector.Y > max.y()) {
            max.y() = corner.Vector.Y;
        }
        if (corner.Vector.Z > max.z()) {
            max.z() = corner.Vector.Z;
        }
    }
}

// Tests the bounding spheres, then each of this tree's spheres against each of the other's. On the first overlap,
// overlap gets the push out of it and position the contact point.
bool cBoarderSphereTree::IsRiderCollision(const cBoarderSphereTree& other, t4Vector& overlap, t4Vector& position)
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
                    overlap = normal * depth;
                    position = Spheres[i].Center - normal * (Spheres[i].Radius - depth);
                    return true;
                }
            }
        }
    }
    return false;
}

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

// Descriptive name: whether the sphere (squared radius radSq) reaches the segment from p along edge: offset is the sphere's
// centre relative to p and distSq its squared length.
static inline bool EdgeHitsSphere(const t4Vector& offset, float distSq, const t4Vector& edge, float radSq)
{
    float length = ~edge;
    float along = (offset * edge) / length;
    if (along < 0.0f) {
        return false;
    }
    float perpSq = distSq - along * along;
    if (radSq < perpSq) {
        return false;
    }
    if (length < along - EA::Math::fSqrt(radSq - perpSq)) {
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
    t4Vector fromA = centre - a;
    float distSqA = fromA * fromA;
    if (distSqA < radSq) {
        return 1;
    }
    if (EdgeHitsSphere(fromA, distSqA, b - a, radSq)) {
        return 1;
    }
    if (EdgeHitsSphere(fromA, distSqA, c - a, radSq)) {
        return 1;
    }
    t4Vector fromB = centre - b;
    if (EdgeHitsSphere(fromB, fromB * fromB, c - b, radSq)) {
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
        flipped = -1.0f * flipped;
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

// Tests the box against the bounding sphere, then once more for each active sphere, keeping the deepest hit. The
// repeated test uses the bounding sphere as well, which looks like a mistake of the game's.
bool cBoarderSphereTree::IsBoxCollision(const t3Vector& bMin, const t3Vector& bMax, t4Vector& overlap, t4Vector& ipos)
{
    t4Vector position;
    t4Vector normal;
    float depth;
    if (!gIsBoxSphereInt(bMin, bMax, boundCen, boundRad, position, normal, depth)) {
        return false;
    }
    if (sphMask == 0) {
        overlap = depth * normal;
        ipos = position;
        return true;
    }
    float best = -1.0f;
    for (int i = 0; i < Count; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        if (gIsBoxSphereInt(bMin, bMax, boundCen, boundRad, position, normal, depth) && depth > best) {
            overlap = depth * normal;
            ipos = position;
            best = depth;
        }
    }
    return best != -1.0f;
}

// overlap gets the push out of the sphere and position the contact point.
bool cBoarderSphereTree::IsSphereCollision(const t4Vector& center, float radius, t4Vector& overlap, t4Vector& position)
{
    t4Vector diff;
    float rad = radius + boundRad;
    diff = center - boundCen;
    float distSq = diff * diff;
    float radSq = rad * rad;
    if (distSq < radSq) {
        for (int i = 0; i < Count; i++) {
            if (!(sphMask & (1 << i))) {
                continue;
            }
            rad = radius + Spheres[i].Radius;
            diff = center - Spheres[i].Center;
            distSq = diff * diff;
            radSq = rad * rad;
            if (distSq < radSq) {
                t4Vector normal = !diff;
                float depth = rad - EA::Math::fSqrt(distSq);
                overlap = normal * depth;
                position = Spheres[i].Center - normal * (Spheres[i].Radius - depth);
                return true;
            }
        }
    }
    return false;
}

} // namespace ssx::online::tricky::ride
