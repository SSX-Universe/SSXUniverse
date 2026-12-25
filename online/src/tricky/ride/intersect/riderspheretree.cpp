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
