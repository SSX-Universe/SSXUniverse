// Copied from SSX 3 (the decomp's src/intersect/worldline.cpp).
#include "common.h"
#include "intersect/worldinttypes.h"
#include "intersect/intersectinfo.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

// The box is the segment's bounds.
cWorldLine::cWorldLine(const t4Vector& start, const t4Vector& end, float ideal, tIntPrecision precision)
{
    mPrecision = precision;
    p0 = origP0 = start;
    dp = origDp = end - start;
    idealParam = ideal;
    boxMax = t4Vector(end.x < start.x ? start.x : end.x, end.y < start.y ? start.y : end.y,
                      end.z < start.z ? start.z : end.z, 1.0f);
    boxMin = t4Vector(start.x < end.x ? start.x : end.x, start.y < end.y ? start.y : end.y,
                      start.z < end.z ? start.z : end.z, 1.0f);
    boxCenter = (boxMin + boxMax) / 2.0f;
}

bool cWorldLine::IsInBoxTransformed(const t3Vector& min, const t3Vector& max) const
{
    t4Vector end = p0 + dp;
    if ((p0.x < min.x && end.x < min.x) || (p0.x > max.x && end.x > max.x)) {
        return false;
    }
    if ((p0.y < min.y && end.y < min.y) || (p0.y > max.y && end.y > max.y)) {
        return false;
    }
    if ((p0.z < min.z && end.z < min.z) || (p0.z > max.z && end.z > max.z)) {
        return false;
    }
    return true;
}

void cWorldLine::Transform(const t4Matrix& matrix, float scale)
{
    t4Vector scales(scale, scale, scale, 1.0f);
    p0 = (matrix * origP0).scale(scales);
    dp = (matrix * origDp).scale(scales);
    isTransformed = true;
}

void cWorldLine::UnTransform()
{
    p0 = origP0;
    dp = origDp;
    isTransformed = false;
}

bool cWorldLine::IsTriInt(const t4Vector& v0, const t4Vector& v1, const t4Vector& v2, const t4Vector& normal,
                          t4Vector& point, t4Vector& hitNormal, float& t) const
{
    float approach = dp * normal;
    if (fabsf(approach) < 1.0e-10f) {
        return false;
    }
    t = ((v0 - p0) * normal) / approach;
    if (t < 0.0f || t > 1.0f) {
        return false;
    }
    point = p0 + dp * t;
    hitNormal = normal;
    return gIsPointInsideTri(v0, v1, v2, point, 0.0001f);
}

bool cWorldLine::Is2SidedTriInt(const t4Vector& v0, const t4Vector& v1, const t4Vector& v2, const t4Vector& normal,
                                t4Vector& point, t4Vector& hitNormal, float& t) const
{
    if (dp * normal < 0.0f) {
        return IsTriInt(v0, v1, v2, -normal, point, hitNormal, t);
    }
    return IsTriInt(v0, v1, v2, normal, point, hitNormal, t);
}

// Line tests don't hit sphere trees.
int cWorldLine::IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* info, int max) const
{
    return 0;
}

// Slab test of the segment against the box (PSP names): up to two hits, where it enters and where it leaves,
// each with the face's axis normal.
int cWorldLine::IsBoxInt(const t3Vector& bMin, const t3Vector& bMax, tIntersectInfo* ti, int num) const
{
    const float* pMin = &bMin.x;
    const float* pMax = &bMax.x;
    const float* pdp = &dp.x;
    const float* pp0 = &p0.x;
    int nmin = -1;
    int nmax = -1;
    float tmin = -1.0f;
    float tmax = 2.0f;
    for (int i = 0; i < 3; i++, pMin++, pMax++, pdp++, pp0++) {
        if (fabsf(*pdp) > 1.0e-10f) {
            float t0 = (*pMin - *pp0) / *pdp;
            float t1 = (*pMax - *pp0) / *pdp;
            int m = i * 2;
            if (t1 < t0) {
                float t = t0;
                m++;
                t0 = t1;
                t1 = t;
            }
            if (t0 > tmin) {
                tmin = t0;
                nmin = m;
            }
            if (t1 < tmax) {
                tmax = t1;
                nmax = m ^ 1;
            }
            if (tmax < tmin || tmax < 0.0f || tmin > 1.0f) {
                return 0;
            }
        }
    }
    static const t4Vector norms[6] = {
        t4Vector(-1.0f, 0.0f, 0.0f, 0.0f), t4Vector(1.0f, 0.0f, 0.0f, 0.0f), t4Vector(0.0f, -1.0f, 0.0f, 0.0f),
        t4Vector(0.0f, 1.0f, 0.0f, 0.0f),  t4Vector(0.0f, 0.0f, -1.0f, 0.0f), t4Vector(0.0f, 0.0f, 1.0f, 0.0f),
    };
    int idx = 0;
    if (tmin >= 0.0f) {
        ti[idx].Init();
        ti[idx].Inorm = norms[nmin];
        ti[idx].Ipos = p0 + dp * tmin;
        ti[idx].Iparam = tmin;
        idx++;
    }
    if (tmax < 1.0f) {
        ti[idx].Init();
        ti[idx].Inorm = norms[nmax];
        ti[idx].Ipos = p0 + dp * tmax;
        ti[idx].Iparam = tmax;
        idx++;
    }
    return idx;
}

// Component k of the four rows.
static inline t4Vector SubPatchColumn(const t4Matrix& rows, int k)
{
    return t4Vector(rows.Matrix.M[0][k], rows.Matrix.M[1][k], rows.Matrix.M[2][k], rows.Matrix.M[3][k]);
}

// Refines (u, v) by four Newton steps on the patch towards the line. Each step solves [dP/du dP/dv -dp] * delta =
// p0 - P(u, v); if u or v leaves [0, 1] it returns without a hit, else it writes P(u, v) and the surface normal.
// The line parameter isn't kept (DevvyDont's port).
void cWorldLine::IntersectSubPatch(const tPatchRecord* patch, float& u, float& v, t4Vector& point, t4Vector& normal,
                                   float&) const
{
    const t4Matrix& mat0 = patch->m_fBm0;
    const t4Matrix& mat1 = patch->m_fBm1;
    const t4Matrix& mat2 = patch->m_fBm2;
    const t4Matrix& mat3 = patch->m_fBm3;
    t4Vector surface;
    t4Matrix rows;
    float v2 = v * v;
    float v3 = v * v2;
    float u2 = u * u;
    float u3 = u * u2;
    t4Vector vPowers(v3, v2, v, 1.0f);
    t4Vector uPowers(u3, u2, u, 1.0f);
    rows.setXAxis(mat0 * uPowers);
    rows.setYAxis(mat1 * uPowers);
    rows.setZAxis(mat2 * uPowers);
    rows.setOffset(mat3 * uPowers);
    surface = t4Vector(SubPatchColumn(rows, 0) * vPowers, SubPatchColumn(rows, 1) * vPowers,
                       SubPatchColumn(rows, 2) * vPowers, 1.0f);
    t4Vector vSlope(3.0f * v2, 2.0f * v, 1.0f, 0.0f);
    t4Vector uSlope(3.0f * u2, 2.0f * u, 1.0f, 0.0f);
    float dvx = vSlope * SubPatchColumn(rows, 0);
    float dvy = vSlope * SubPatchColumn(rows, 1);
    float dvz = vSlope * SubPatchColumn(rows, 2);
    rows.setXAxis(mat0 * uSlope);
    rows.setYAxis(mat1 * uSlope);
    rows.setZAxis(mat2 * uSlope);
    rows.setOffset(mat3 * uSlope);
    float dux = vPowers * SubPatchColumn(rows, 0);
    float duy = vPowers * SubPatchColumn(rows, 1);
    float duz = vPowers * SubPatchColumn(rows, 2);
    for (int i = 0; i < 4; i++) {
        t3Vector offset(p0 - surface);
        t3Matrix jacobian;
        jacobian.Matrix.M[0][0] = dux;
        jacobian.Matrix.M[1][0] = dvx;
        jacobian.Matrix.M[2][0] = -dp.x;
        jacobian.Matrix.M[0][1] = duy;
        jacobian.Matrix.M[1][1] = dvy;
        jacobian.Matrix.M[2][1] = -dp.y;
        jacobian.Matrix.M[0][2] = duz;
        jacobian.Matrix.M[1][2] = dvz;
        jacobian.Matrix.M[2][2] = -dp.z;
        jacobian.invert();
        t3Vector delta = jacobian * offset;
        u += delta.x;
        v += delta.y;
        if (u < 0.0f || 1.0f < u || v < 0.0f || 1.0f < v) {
            return;
        }
        v2 = v * v;
        v3 = v * v2;
        u2 = u * u;
        u3 = u * u2;
        vPowers = t4Vector(v3, v2, v, 1.0f);
        uPowers = t4Vector(u3, u2, u, 1.0f);
        rows.setXAxis(mat0 * uPowers);
        rows.setYAxis(mat1 * uPowers);
        rows.setZAxis(mat2 * uPowers);
        rows.setOffset(mat3 * uPowers);
        surface = t4Vector(SubPatchColumn(rows, 0) * vPowers, SubPatchColumn(rows, 1) * vPowers,
                           SubPatchColumn(rows, 2) * vPowers, 1.0f);
        vSlope = t4Vector(3.0f * v2, 2.0f * v, 1.0f, 0.0f);
        uSlope = t4Vector(3.0f * u2, 2.0f * u, 1.0f, 0.0f);
        dvx = vSlope * SubPatchColumn(rows, 0);
        dvy = vSlope * SubPatchColumn(rows, 1);
        dvz = vSlope * SubPatchColumn(rows, 2);
        rows.setXAxis(mat0 * uSlope);
        rows.setYAxis(mat1 * uSlope);
        rows.setZAxis(mat2 * uSlope);
        rows.setOffset(mat3 * uSlope);
        dux = vPowers * SubPatchColumn(rows, 0);
        duy = vPowers * SubPatchColumn(rows, 1);
        duz = vPowers * SubPatchColumn(rows, 2);
    }
    t4Vector du(dux, duy, duz, 0.0f);
    t4Vector dv(dvx, dvy, dvz, 0.0f);
    t4Vector hitNormal = !(dv % du);
    point = surface;
    normal = hitNormal;
}

} // namespace ssx::online::ssx3::game
