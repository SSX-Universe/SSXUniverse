// Copied from SSX 3 (the decomp's src/intersect/worldinttypes.cpp).
#include "common.h"
#include "intersect/worldinttypes.h"
#include "vu0micro.h"
#include "world/chunkresolve.h"
#include "intersect/intersectinfo.h"
#include "intersect/aifwddiff.h"

namespace ssx::online::ssx3::game {

// Whether point lies inside the triangle a, b, c (VU0 micro subroutine 0x6E0). epsilon isn't passed to the micro
// code.
bool gIsPointInsideTri(const t4Vector& a, const t4Vector& b, const t4Vector& c, const t4Vector& point, float epsilon)
{
    return vu0Micro6E0(a, b, c, point) != 0;
}

// Sets a cell's bounding box from its four corners (componentwise max and min over all four components).
static inline void gGenPatchMinMax(tAIFwdInfo* cell, const t4Vector* v00, const t4Vector* v10, const t4Vector* v01,
                                 const t4Vector* v11)
{
    if (cell->mMin.x != 1.0e10f) {
        return;
    }
    const float* p00 = &v00->x;
    const float* p10 = &v10->x;
    const float* p01 = &v01->x;
    const float* p11 = &v11->x;
    float* outMax = &cell->mMax.x;
    float* outMin = &cell->mMin.x;
    for (int k = 0; k < 4; k++) {
        float max0 = p00[k] > p10[k] ? p00[k] : p10[k];
        float min0 = p00[k] < p10[k] ? p00[k] : p10[k];
        float max1 = p01[k] > p11[k] ? p01[k] : p11[k];
        float min1 = p01[k] < p11[k] ? p01[k] : p11[k];
        outMax[k] = max0 > max1 ? max0 : max1;
        outMin[k] = min0 < min1 ? min0 : min1;
    }
}

// Stores the unit normal of the triangle a, b, c in out and returns the reciprocal of its length.
// The normal is (a - b) x (b - c) with w 0, scaled by 1 / its length.
static inline float TriangleNormal(t4Vector* out, const t4Vector* a, const t4Vector* b, const t4Vector* c)
{
    t4Vector cross = (*a - *b) % (*b - *c);
    float inverseLength = t4Divide(1.0f, sqrtf(t4LengthSquared4(cross))); // a cell of no size: zero, not NaN
    *out = cross * inverseLength;
    return inverseLength;
}

// Builds a cell's triangle normal on first use (1.0e10 = not built); 1.0e11 marks a degenerate triangle
// (gGenPatchNormal in the PSP build).
static inline void gGenPatchNormal(t4Vector& n, const t4Vector* a, const t4Vector* b, const t4Vector* c)
{
    if (n.x == 1.0e10f) {
        if (10.0f < TriangleNormal(&n, a, b, c)) {
            n.x = 1.0e11f;
        }
    }
}

// Intersects the test with a patch's cached triangles, trying the hint's cell first; fills in the hit point,
// normal, distance and the patch's (u, v) at the hit.
bool cWorldIntersectType::IsPatchInt(const tPatchRecord* patch, tAIFwdDiff* diff, t4Vector& point, t4Vector& normal,
                                     float& dist, t2Vector& uv, tIntHint* hint)
{
    int rowStep;
    int step;
    int cells;
    int rowSkip;
    float uvScale;
    float uvOffset;
    tAIFwdInfo* cell;
    if (mPrecision == kIntPrecision_Low) {
        step = 3;
        rowStep = 3;
        rowSkip = 21;
        cells = 3;
        uvScale = 0.33333334f;
        uvOffset = 0.16666667f;
        cell = &diff->mLowInfo[0][0];
    } else {
        step = 1;
        rowStep = 1;
        rowSkip = 1;
        cells = 9;
        uvScale = 0.11111111f;
        uvOffset = 0.055555556f;
        cell = &diff->mInfo[0][0];
    }
    if (hint && hint->mPatch == patch && hint->mPrecision == mPrecision) {
        tAIFwdInfo* cachedCell;
        if (hint->mPrecision == kIntPrecision_Low) {
            cachedCell = &diff->mLowInfo[hint->mU][hint->mV];
        } else {
            cachedCell = &diff->mInfo[hint->mU][hint->mV];
        }
        const t4Vector* v00 = &diff->mVertex[hint->mU * rowStep][hint->mV * step];
        const t4Vector* v10 = v00 + step * 10;
        const t4Vector* v01 = v00 + step;
        const t4Vector* v11 = v10 + step;
        gGenPatchMinMax(cachedCell, v00, v10, v01, v11);
        if (hint->mFirstTri) {
            gGenPatchNormal(cachedCell->mNorm0, v11, v10, v01);
            if (cachedCell->mNorm0.x != 1.0e11f) {
                if ((!useRejectNormal || cachedCell->mNorm0 * rejectNormal <= 0.8f) &&
                    IsTriInt(*v11, *v10, *v01, cachedCell->mNorm0, point, normal, dist)) {
                    float u = hint->mU * uvScale + uvOffset;
                    float v = hint->mV * uvScale + uvOffset;
                    if (mPrecision == kIntPrecision_High) {
                        IntersectSubPatch(patch, u, v, point, normal, dist);
                    }
                    uv.x = u;
                    uv.y = v;
                    return true;
                }
            }
        } else {
            gGenPatchNormal(cachedCell->mNorm1, v01, v10, v00);
            if (cachedCell->mNorm1.x != 1.0e11f) {
                if ((!useRejectNormal || cachedCell->mNorm1 * rejectNormal <= 0.8f) &&
                    IsTriInt(*v01, *v10, *v00, cachedCell->mNorm1, point, normal, dist)) {
                    float u = hint->mU * uvScale + uvOffset;
                    float v = hint->mV * uvScale + uvOffset;
                    if (mPrecision == kIntPrecision_High) {
                        IntersectSubPatch(patch, u, v, point, normal, dist);
                    }
                    uv.x = u;
                    uv.y = v;
                    return true;
                }
            }
        }
        hint->Clear();
    }
    const t4Vector* v00 = &diff->mVertex[0][0];
    for (int i = 0; i < cells; i++) {
        const t4Vector* v10 = v00 + step * 10;
        const t4Vector* v01 = v00 + step;
        const t4Vector* v11 = v10 + step;
        for (int j = 0; j < cells; j++) {
            gGenPatchMinMax(cell, v00, v10, v01, v11);
            if (IsInBox(cell->mMin, cell->mMax)) {
                gGenPatchNormal(cell->mNorm0, v11, v10, v01);
                if (cell->mNorm0.x != 1.0e11f) {
                    if ((!useRejectNormal || cell->mNorm0 * rejectNormal <= 0.8f) &&
                        IsTriInt(*v11, *v10, *v01, cell->mNorm0, point, normal, dist)) {
                        float u = i * uvScale + uvOffset;
                        float v = j * uvScale + uvOffset;
                        if (mPrecision == kIntPrecision_High) {
                            IntersectSubPatch(patch, u, v, point, normal, dist);
                        }
                        uv.x = u;
                        uv.y = v;
                        if (hint) {
                            hint->mPatch = patch;
                            hint->mU = i;
                            hint->mV = j;
                            hint->mFirstTri = true;
                            hint->mPrecision = mPrecision;
                        }
                        return true;
                    }
                }
                gGenPatchNormal(cell->mNorm1, v01, v10, v00);
                if (cell->mNorm1.x != 1.0e11f) {
                    if ((!useRejectNormal || cell->mNorm1 * rejectNormal <= 0.8f) &&
                        IsTriInt(*v01, *v10, *v00, cell->mNorm1, point, normal, dist)) {
                        float u = i * uvScale + uvOffset;
                        float v = j * uvScale + uvOffset;
                        if (mPrecision == kIntPrecision_High) {
                            IntersectSubPatch(patch, u, v, point, normal, dist);
                        }
                        uv.x = u;
                        uv.y = v;
                        if (hint) {
                            hint->mPatch = patch;
                            hint->mU = i;
                            hint->mV = j;
                            hint->mFirstTri = false;
                            hint->mPrecision = mPrecision;
                        }
                        return true;
                    }
                }
            }
            v00 += step;
            v10 += step;
            v01 += step;
            v11 += step;
            cell++;
        }
        v00 += rowSkip;
    }
    return false;
}

// Tests a mesh's faces (directly up to ten, else by ten-face bound boxes) and records each hit.
int cWorldIntersectType::IsMeshInt(tPolyModelMesh* mesh, bool flag, tIntersectInfo* info, int max)
{
    int numHits = 0;
    float t;
    if (mesh->NumFaces <= 10) {
        for (int i = 0; i < mesh->NumFaces; i++) {
            const t4Vector& normal = mesh->Normal[i];
            if (!useRejectNormal || !(normal * rejectNormal > 0.8f)) {
                const t4Vector& v0 = mesh->Vertex[mesh->Face[i * 3]];
                const t4Vector& v1 = mesh->Vertex[mesh->Face[i * 3 + 1]];
                const t4Vector& v2 = mesh->Vertex[mesh->Face[i * 3 + 2]];
                t4Vector point;
                t4Vector hitNormal;
                bool hit;
                if (flag) {
                    hit = Is2SidedTriInt(v0, v1, v2, normal, point, hitNormal, t);
                } else {
                    hit = IsTriInt(v0, v1, v2, normal, point, hitNormal, t);
                }
                if (hit) {
                    tIntersectInfo* out = &info[numHits];
                    out->Init();
                    out->Ipos = point;
                    out->Inorm = hitNormal;
                    out->Iparam = t;
                    out->Face = i;
                    out->Patch = 0;
                    numHits++;
                }
            }
        }
    } else {
        int numBoxes = (mesh->NumFaces + 9) / 10;
        for (int b = 0; b < numBoxes; b++) {
            const t3Vector* box = reinterpret_cast<const t3Vector*>(reinterpret_cast<const char*>(mesh->Boxes.get()) + b * 0x18);
            if (!IsInBoxTransformed(box[0], box[1])) {
                continue;
            }
            int last = (b + 1) * 10 < mesh->NumFaces ? (b + 1) * 10 : mesh->NumFaces;
            for (int i = b * 10; i < last; i++) {
                const t4Vector& normal = mesh->Normal[i];
                if (!useRejectNormal || !(normal * rejectNormal > 0.8f)) {
                    const t4Vector& v0 = mesh->Vertex[mesh->Face[i * 3]];
                    const t4Vector& v1 = mesh->Vertex[mesh->Face[i * 3 + 1]];
                    const t4Vector& v2 = mesh->Vertex[mesh->Face[i * 3 + 2]];
                    t4Vector point;
                    t4Vector hitNormal;
                    bool hit;
                    if (flag) {
                        hit = Is2SidedTriInt(v0, v1, v2, normal, point, hitNormal, t);
                    } else {
                        hit = IsTriInt(v0, v1, v2, normal, point, hitNormal, t);
                    }
                    if (hit) {
                        tIntersectInfo* out = &info[numHits];
                        out->Init();
                        out->Ipos = point;
                        out->Inorm = hitNormal;
                        out->Iparam = t;
                        out->Face = i;
                        out->Patch = 0;
                        numHits++;
                    }
                }
            }
        }
    }
    return numHits;
}

} // namespace ssx::online::ssx3::game
