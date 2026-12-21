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

// Whether the sphere (squared radius radSq) reaches the segment from p along edge: v is the sphere's centre
// relative to p and vv its squared length.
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

// Whether the sphere at centre with radius touches the triangle a, b, c: point (the centre dropped onto the plane)
// is inside it, the corner a is within the radius, or one of the three edges is.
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
bool cRiderSphereTree::IsTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n,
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
    for (int i = 0; i < listLen; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        dist = n * (sphList[i].cen - a);
        radius = sphList[i].rad;
        if (EA::Math::fAbs(dist) < radius && dist < best) {
            point = sphList[i].cen - n * dist;
            if (SphereTouchesTri(sphList[i].cen, radius, a, b, c, point)) {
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
bool cRiderSphereTree::Is2SidedTriCollision(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& n,
                                            t4Vector& overlap, t4Vector& ipos)
{
    t4Vector flipped = n;
    float dist = flipped * (boundCen - a);
    float radius = boundRad;
    if (radius < EA::Math::fAbs(dist)) {
        return false;
    }
    if (dist < 0.0f) {
        dist = -dist;
        flipped = flipped * -1.0f;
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
    for (int i = 0; i < listLen; i++) {
        if (!(sphMask & (1 << i))) {
            continue;
        }
        dist = flipped * (sphList[i].cen - a);
        radius = sphList[i].rad;
        if (dist < radius && dist < best) {
            point = sphList[i].cen - flipped * dist;
            if (SphereTouchesTri(sphList[i].cen, radius, a, b, c, point)) {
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
bool cRiderSphereTree::IsBoxCollision(const t3Vector& bMin, const t3Vector& bMax, t4Vector& overlap, t4Vector& ipos)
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
    for (int i = 0; i < listLen; i++) {
        if (sphMask & (1 << i)) {
            if (gIsBoxSphereInt(bMin, bMax, boundCen, boundRad, position, normal, depth) && depth > best) {
                overlap = normal * depth;
                ipos = position;
                best = depth;
            }
        }
    }
    return best != -1.0f;
}

// Draws the spheres in debug builds; empty in retail.
void cRiderSphereTree::Draw() const {}

// Run-length encodes len bytes of in into out (no source name; DevvyDont: sphTreeRLE, the encoder for the sphere
// tree data, which nothing calls). Literal blocks are a count byte -n and n bytes, runs of at least max(2, minRun)
// bytes are n - 1 and the byte, both at most 0x7F long; a 0 ends the data. Returns the bytes written.
int sphTreeRLE(unsigned char* start, unsigned char* in, int len, int minRun)
{
    unsigned char* out = start;
    unsigned char* end = in + len;
    int one = 1;
    int min = 2;
    if (one < minRun) {
        min = minRun;
    }
    while (in < end) {
        unsigned char* cursor = in;
        int run = 0;
        int lit = 0;
        unsigned char* runEnd;
        while (run == 0 && lit < 0x7F && cursor < end) {
            unsigned char runByte = *cursor;
            run = 1;
            runEnd = cursor + 1;
            if (runByte == cursor[1] && runEnd < end) {
                do {
                    runEnd++;
                    run++;
                } while (runByte == *runEnd && runEnd < end && run < 0x7F);
            }
            if (runEnd == end && run > 1) {
                run--;
                runEnd = end - 1;
            }
            if (run < min) {
                lit += run;
                run = 0;
                cursor = runEnd;
            }
        }
        if (lit > 0x7F) {
            lit = 0x7F;
        }
        if (lit != 0) {
            MEM_fill(out++, -lit, 1);
            while (lit-- != 0) {
                *out++ = *in++;
            }
        }
        if (run != 0) {
            run--;
            MEM_fill(out++, run, 1);
            *out++ = *in++;
            in += run;
        }
    }
    MEM_fill(out++, 0, 1);
    return out - start;
}

} // namespace ssx::online::ssx3::game
