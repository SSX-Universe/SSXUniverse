// Copied from SSX 3 (the decomp's src/intersect/riderspheretree.cpp).
#include "common.h"
#include "intersect/riderspheretree.h"
#include "outside.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

bool gIsPointInsideTri(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& point, float epsilon);
bool gIsBoxSphereInt(const t3Vector& bMin, const t3Vector& bMax, const t4Vector& cen, float rad, t4Vector& ipos,
                     t4Vector& inorm, float& depth);

cRiderSphereTree::cRiderSphereTree()
{
    boundBone = -1;
    sphMask = 0xFFFFFFFF;
}

cRiderSphereTree::cRiderSphereTree(const cRiderSphereTree& other)
{
    *this = other;
}

cRiderSphereTree::~cRiderSphereTree()
{
}

// A single sphere of the given radius, not attached to a bone (the cursor).
void cRiderSphereTree::Init(float cursorRadius)
{
    sphMask = 0xFFFFFFFF;
    listLen = 1;
    boundRad = cursorRadius;
    sphList[0].rad = cursorRadius;
    boundBone = -1;
    sphList[0].bone = -1;
    bonePoses = 0;
}

void cRiderSphereTree::Init(const tPose* poses, int numSpheres, const int* bones, const float* radii, int bone,
                            float radius)
{
    ClearSphereMask();
    listLen = numSpheres;
    for (int i = 0; i < listLen; i++) {
        sphList[i].bone = bones[i];
        sphList[i].rad = radii[i];
    }
    bonePoses = poses;
    boundRad = radius;
    boundBone = bone;
}

// Copies the bounding sphere and the sphere list (only the spheres in use).
const cRiderSphereTree& cRiderSphereTree::operator=(const cRiderSphereTree& other)
{
    bonePoses = other.bonePoses;
    boundRad = other.boundRad;
    boundCen = other.boundCen;
    boundBone = other.boundBone;
    listLen = other.listLen;
    sphMask = other.sphMask;
    MEM_copy(sphList, other.sphList, listLen * sizeof(tSphereList));
    return *this;
}

void cRiderSphereTree::Update(int numSpheres, const t4Vector* centres, const float* radii, const t4Vector& center,
                              float radius)
{
    listLen = numSpheres;
    for (int i = 0; i < listLen; i++) {
        sphList[i].cen = centres[i];
        sphList[i].rad = radii[i];
    }
    boundCen = center;
    boundRad = radius;
}

void cRiderSphereTree::Update()
{
    for (int i = 0; i < listLen; i++)
        sphList[i].cen = bonePoses[sphList[i].bone].P;
    boundCen = bonePoses[boundBone].P;
}

void cRiderSphereTree::ApplyOffset(const t4Vector& offset)
{
    boundCen += offset;
    for (int i = 0; i < listLen; i++) {
        sphList[i].cen += offset;
    }
}

// Moves the bounding sphere and every collision sphere by a matrix, then scales the centres' x, y and z and the
// radii (PSP name; retail has it in this file).
void cRiderSphereTree::ApplyTransform(const t4Matrix& m, float scale)
{
    t4Vector s(scale, scale, scale, 1.0f);
    boundCen = (m * boundCen).scale(s);
    boundRad *= scale;
    for (int i = 0; i < listLen; i++) {
        sphList[i].cen = (m * sphList[i].cen).scale(s);
        sphList[i].rad *= scale;
    }
}

void cRiderSphereTree::GetBoundBox(tBoundBox& box) const
{
    box.MinPoint = box.MaxPoint = boundCen;
    for (int i = 0; i < listLen; i++) {
        const tSphereList* s = &sphList[i];
        float r = s->rad;
        float v;
        if ((v = s->cen.x - r) < box.MinPoint.x) {
            box.MinPoint.x = v;
        }
        if ((v = s->cen.y - r) < box.MinPoint.y) {
            box.MinPoint.y = v;
        }
        if ((v = s->cen.z - r) < box.MinPoint.z) {
            box.MinPoint.z = v;
        }
        if (box.MaxPoint.x < (v = s->cen.x + r)) {
            box.MaxPoint.x = v;
        }
        if (box.MaxPoint.y < (v = s->cen.y + r)) {
            box.MaxPoint.y = v;
        }
        if (box.MaxPoint.z < (v = s->cen.z + r)) {
            box.MaxPoint.z = v;
        }
    }
}

// 95.97%: stack slots and the order of the first vector's stores differ (see docs/problematic_functions.md).
// The box around the masked spheres (or the bounding sphere when no mask is set).
void cRiderSphereTree::GetMaskBoundBox(t4Vector& min, t4Vector& max) const
{
    min = t4Vector(1e10f, 1e10f, 1e10f, 1.0f);
    max = t4Vector(-1e10f, -1e10f, -1e10f, 1.0f);
    if (sphMask == 0) {
        min = boundCen - t4Vector(boundRad, boundRad, boundRad, 0.0f);
        max = boundCen + t4Vector(boundRad, boundRad, boundRad, 0.0f);
        return;
    }
    for (int i = 0; i < listLen; i++) {
        if (sphMask & (1 << i)) {
            t4Vector v(sphList[i].rad, sphList[i].rad, sphList[i].rad, 1.0f);
            t4Vector lo = sphList[i].cen - v;
            if (lo.x < min.x) {
                min.x = lo.x;
            }
            if (lo.y < min.y) {
                min.y = lo.y;
            }
            if (lo.z < min.z) {
                min.z = lo.z;
            }
            lo = sphList[i].cen + v;
            if (lo.x > max.x) {
                max.x = lo.x;
            }
            if (lo.y > max.y) {
                max.y = lo.y;
            }
            if (lo.z > max.z) {
                max.z = lo.z;
            }
        }
    }
}

// Tests the bounding spheres, then each of this tree's spheres against the other's bounding sphere and spheres.
// On the first overlap, direction gets the push out of it and position the contact point.
bool cRiderSphereTree::IsRiderCollision(const cRiderSphereTree& other, t4Vector& direction, t4Vector& position)
{
    t4Vector diff;
    float rad = other.boundRad + boundRad;
    diff = other.boundCen - boundCen;
    float distSq = diff * diff;
    float radSq = rad * rad;
    if (radSq < distSq) {
        return false;
    }
    for (int i = 0; i < listLen; i++) {
        rad = other.boundRad + sphList[i].rad;
        diff = other.boundCen - sphList[i].cen;
        distSq = diff * diff;
        radSq = rad * rad;
        if (radSq < distSq) {
            continue;
        }
        for (int j = 0; j < other.listLen; j++) {
            rad = other.sphList[j].rad + sphList[i].rad;
            diff = other.sphList[j].cen - sphList[i].cen;
            distSq = diff * diff;
            radSq = rad * rad;
            if (!(radSq < distSq)) {
                t4Vector normal = !diff;
                float depth = rad - EA::Math::fSqrt(distSq);
                direction = normal * depth;
                position = sphList[i].cen - normal * (sphList[i].rad - depth);
                return true;
            }
        }
    }
    return false;
}

} // namespace ssx::online::ssx3::game
