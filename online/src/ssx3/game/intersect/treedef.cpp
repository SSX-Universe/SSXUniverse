// Copied from SSX 3 (the decomp's src/intersect/treedef.cpp).
#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// Whether a sphere touches a box from the inside of one of its slabs: for each axis on which the centre lies within
// the box's other two extents, takes the nearer face the sphere reaches. Returns the point on that face, its
// outward normal and the depth (PSP name and parameters).
bool gIsBoxSphereInt(const t3Vector& bMin, const t3Vector& bMax, const t4Vector& cen, float rad, t4Vector& ipos,
                     t4Vector& inorm, float& param)
{
    const float kBoxSphereInfinity = 1e30f;
    param = kBoxSphereInfinity;
    if (cen.y >= bMin.y && cen.y <= bMax.y && cen.z >= bMin.z && cen.z <= bMax.z) {
        float minP = cen.x - bMin.x + rad;
        float maxP = bMax.x - cen.x + rad;
        if (minP >= 0.0f && maxP >= 0.0f) {
            if (minP < param) {
                ipos = cen;
                ipos.x = bMin.x;
                param = minP;
                inorm = -t4Vector::XAxis;
            }
            if (maxP < param) {
                ipos = cen;
                ipos.x = bMax.x;
                param = maxP;
                inorm = t4Vector::XAxis;
            }
        }
    }
    if (cen.x >= bMin.x && cen.x <= bMax.x && cen.z >= bMin.z && cen.z <= bMax.z) {
        float minP = cen.y - bMin.y + rad;
        float maxP = bMax.y - cen.y + rad;
        if (minP >= 0.0f && maxP >= 0.0f) {
            if (minP < param) {
                ipos = cen;
                ipos.y = bMin.y;
                param = minP;
                inorm = -t4Vector::YAxis;
            }
            if (maxP < param) {
                ipos = cen;
                ipos.y = bMax.y;
                param = maxP;
                inorm = t4Vector::YAxis;
            }
        }
    }
    if (cen.y >= bMin.y && cen.y <= bMax.y && cen.x >= bMin.x && cen.x <= bMax.x) {
        float minP = cen.z - bMin.z + rad;
        float maxP = bMax.z - cen.z + rad;
        if (minP >= 0.0f && maxP >= 0.0f) {
            if (minP < param) {
                ipos = cen;
                ipos.z = bMin.z;
                param = minP;
                inorm = -t4Vector::ZAxis;
            }
            if (maxP < param) {
                ipos = cen;
                ipos.z = bMax.z;
                param = maxP;
                inorm = t4Vector::ZAxis;
            }
        }
    }
    return param != kBoxSphereInfinity;
}

} // namespace ssx::online::ssx3::game
