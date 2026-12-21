// Copied from SSX 3 (the decomp's src/intersect/intersect.cpp).
#include "common.h"
#include "intersect/intersectorder.h"
#include "intersect/nashquery.h"
#include "world/chunkresolve.h"
#include "outside.h"
#include "intersect/bxnash.h"
#include "intersect/nashcallbacks.h"
#include "eamath.h"
#include "intersect/intersectinfo.h"
#include "intersect/worldinttypes.h"
#include "object/instancenode.h"
#include "object/spline3d.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

void cBXNash::initTheAIFwdDiffCache()
{
    TheAIFwdDiffCache = new cAIFwdDiffCache;
    TheAIFwdDiffCache->Init(40);
}

void cBXNash::purgeTheAIFwdDiffCache()
{
    delete TheAIFwdDiffCache;
    TheAIFwdDiffCache = 0;
}

// An instance whose node does its own intersection hands the test to the node. Otherwise each mesh is tested in its
// own space: by its box (method 2), its sphere tree (3) or its polygon mesh (1). flags 2 tests only the meshes with
// a surface type, 1 only those without one.
int intersect::instanceIntersect(cWorldIntersectType& test, tInstanceRecord* inst, tIntersectInfo* info, int max,
                                 int flags)
{
    if (inst->m_pActiveNode != 0 && inst->m_pActiveNode->hasIntersect()) {
        return inst->m_pActiveNode->intersect(test, info, max, flags);
    }
    int method = inst->m_pCollideRecord->Method;
    if (method != 3 && method != 1 && method != 2) {
        return 0;
    }
    cInstanceNode* node = inst->m_pActiveNode;
    t4Matrix mats[24];
    const t4Matrix* root = &inst->m_fmTransform;
    int buildMats = true;
    const t4Matrix* meshMats = mats;
    if (node != 0) {
        if (node->hasAnimMats()) {
            buildMats = false;
            meshMats = node->getInstAnimMats(inst);
        } else {
            root = node->getRootTransform(inst);
        }
    }
    tModelRecord* model = inst->m_pModel;
    tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    float s = inst->m_fScale;
    t4Vector scale;
    scale.x = s;
    scale.y = s;
    scale.z = s;
    scale.w = 1.0f;
    int num = 0;
    const t4Matrix* meshMat = meshMats;
    int i = 0;
    int collideMesh = 0;
    for (; i < model->m_iNumMeshes; i++, mesh++, meshMat++) {
        if (buildMats) {
            if (mesh->m_iParentID != -1) {
                mats[i] = animscalemult(mats[mesh->m_iParentID], *mesh->m_MeshMatrix.m_pMatrix, scale);
            } else {
                mats[i] = animscalemult(*root, *mesh->m_MeshMatrix.m_pMatrix, scale);
            }
        }
        if (mesh->m_Mesh.m_pMesh == 0) {
            continue;
        }
        if (flags == 2) {
            if (inst->m_pCollideRecord->meshCollide(i).SurfaceType == -1) {
                if (method != 2) {
                    collideMesh++;
                }
                continue;
            }
        } else if (flags == 1) {
            if (inst->m_pCollideRecord->meshCollide(i).SurfaceType != -1) {
                if (method != 2) {
                    collideMesh++;
                }
                continue;
            }
        }
        tIntersectInfo hits[64];
        t4Matrix inverse = *meshMat;
        inverse.transposeInverse();
        int numHits = 0;
        bxSphereTree* tree = 0;
        test.Transform(inverse, 1.0f / inst->m_fScale);
        if (method == 2) {
            numHits = test.IsBoxInt(mesh->m_Mesh.m_pMesh->m_fvMin, mesh->m_Mesh.m_pMesh->m_fvMax, hits, 64);
        } else {
            if (test.IsInBoxTransformed(mesh->m_Mesh.m_pMesh->m_fvMin, mesh->m_Mesh.m_pMesh->m_fvMax)) {
                if (method == 3) {
                    tree = cWorld::getTheWorld()->getSphereTreeInfo(inst)->getMeshTree(collideMesh);
                    numHits = test.IsSphTreeInt(tree, hits, 64);
                } else {
                    numHits = test.IsMeshInt(cWorld::getTheWorld()->getPolyModelInfo(inst)->getMeshPolyModel(collideMesh),
                                             mesh->m_Mesh.m_pMesh->m_iFlags & 1, hits, 64);
                }
            }
            collideMesh++;
        }
        test.UnTransform();
        for (int j = 0; j < numHits; j++) {
            hits[j].Inorm = *meshMat * hits[j].Inorm;
            info[num] = hits[j];
            info[num].Ipos = *meshMat * info[num].Ipos.scale(scale);
            info[num].HitType = kHITTYPE_MODEL;
            info[num].Inst = inst;
            info[num].Mesh = i;
            info[num].Stype = -1;
            info[num].SphTree = tree;
            info[num].Ivel = t4Vector::Zero;
            info[num].Iangvel = t4Vector::Zero;
            info[num].Patch = 0;
            if (inst->m_pCollideRecord->meshCollide(i).SurfaceType != -1) {
                info[num].Stype = inst->m_pCollideRecord->meshCollide(i).SurfaceType;
            }
            num++;
        }
    }
    return num;
}

// Samples the segment at w = 0, 0.25 .. 1 and finds the chord nearest pos, then narrows the parameter range around it
// with a golden-section search (at most 24 steps).
void intersect::staticSplineSegmentIntersect(tSplineSegmentRecord* segment, const tBoundBox& box, const t4Vector& pos,
                                             bool& hit, float& dist, tIntersectInfo* info)
{
    if (box.MaxPoint.x < segment->m_fvMin.x || box.MinPoint.x > segment->m_fvMax.x ||
        box.MaxPoint.y < segment->m_fvMin.y || box.MinPoint.y > segment->m_fvMax.y ||
        box.MaxPoint.z < segment->m_fvMin.z || box.MinPoint.z > segment->m_fvMax.z) {
        return;
    }
    int i;
    t4Vector lastp;
    const float kTopSplit = 0.618034f;
    const float kBottomSplit = 1.0f - kTopSplit;
    float dist0, dist1, dist2, dist3;
    float x0 = 0.0f;
    float x3 = 1.0f;
    t4Vector nextp;
    t4Vector chord;
    lastp = splineEval(segment->m_fmBasisMat, x0);
    float closestDist = ~(pos - lastp);
    int closest = 0;
    for (i = 1; i < 5; i++) {
        nextp = splineEval(segment->m_fmBasisMat, i * 0.25f);
        chord = nextp - lastp;
        float t = ((pos - lastp) * chord) / (chord * chord);
        t = bracket(0.0f, t, 1.0f);
        chord = lastp + chord * t;
        float chordDist = ~(pos - chord);
        if (chordDist < closestDist) {
            closest = i;
            closestDist = chordDist;
        }
        lastp = nextp;
    }
    const float minx[5] = {0.0f, 0.0f, 0.0f, 0.25f, 0.25f};
    const float maxx[5] = {0.75f, 0.75f, 1.0f, 1.0f, 1.0f};
    x0 = minx[closest];
    x3 = maxx[closest];
    float x1 = x0 + (x3 - x0) * kBottomSplit;
    float x2 = x0 + (x3 - x0) * kTopSplit;
    lastp = splineEval(segment->m_fmBasisMat, x0);
    dist0 = ~(lastp - pos);
    lastp = splineEval(segment->m_fmBasisMat, x1);
    dist1 = ~(lastp - pos);
    lastp = splineEval(segment->m_fmBasisMat, x2);
    dist2 = ~(lastp - pos);
    lastp = splineEval(segment->m_fmBasisMat, x3);
    dist3 = ~(lastp - pos);
    float lastd = dist2;
    float lastt = x2;
    for (i = 0; i < 24 && !(EA::Math::fAbs(x3 - x0) <= 0.0005f); i++) {
        if (dist2 < dist1) {
            x0 = x1;
            x1 = x2;
            x2 = x1 * kTopSplit + x3 * kBottomSplit;
            lastp = splineEval(segment->m_fmBasisMat, x2);
            float probe = ~(lastp - pos);
            dist0 = dist1;
            dist1 = dist2;
            dist2 = probe;
            lastt = x2;
            lastd = dist2;
        } else {
            x3 = x2;
            x2 = x1;
            x1 = x2 * kTopSplit + x0 * kBottomSplit;
            lastp = splineEval(segment->m_fmBasisMat, x1);
            float probe = ~(lastp - pos);
            dist3 = dist2;
            dist2 = dist1;
            dist1 = probe;
            lastt = x1;
            lastd = dist1;
        }
    }
    if (!hit || lastd < dist) {
        hit = true;
        dist = lastd;
        info->Init();
        info->Ipos = lastp;
        info->Inorm = !splineSlope(segment->m_fmBasisMat, lastt);
        info->Stype = segment->m_Parent->m_eSurfaceType;
        info->Inst = 0;
        info->Mesh = -1;
        info->Spline = segment->m_Parent;
        info->T = lastt;
        info->Seg = -1;
        info->Patch = 0;
    }
}

void TerrainCallback::intersectpatch(tPatchRecord* patch) const
{
    if ((patch->m_sSurfaceFlags & 0x41) != 0x41) {
        return;
    }
    if (!intersecttype.IsInBox(patch->m_fvMin, patch->m_fvMax)) {
        return;
    }

    t4Vector point;
    t4Vector normal;
    t2Vector uv;
    tAIFwdDiff* diff;
    float dist;
    fwddiffcache->GetFwdDiff(*patch, &diff);
    if (!intersecttype.IsPatchInt(patch, diff, point, normal, dist, uv, hint)) {
        return;
    }
    intersectinfo[numintersectinfo].Init();
    intersectinfo[numintersectinfo].Ipos = point;
    intersectinfo[numintersectinfo].Inorm = normal;
    intersectinfo[numintersectinfo].Stype = patch->m_sSurfaceType;
    intersectinfo[numintersectinfo].Patch = patch;
    intersectinfo[numintersectinfo].Iparam = dist;
    intersectinfo[numintersectinfo].u = uv.x;
    intersectinfo[numintersectinfo].v = uv.y;
    numintersectinfo++;
}

void TerrainCallback::intersectinstance(tInstanceRecord* inst) const
{
    if (inst->m_pCollideRecord == 0) {
        return;
    }
    if (inst->m_iFlags & 0x20) {
        if (!intersecttype.IsInBox(inst->m_fvMin, inst->m_fvMax)) {
            return;
        }
    } else {
        if (!(inst->m_iFlags & 0x40)) {
            return;
        }
        if (inst->m_pActiveNode == 0 || !inst->m_pActiveNode->hasBoundBox()) {
            return;
        }
        const tBoundBox* box = inst->m_pActiveNode->getBoundBox();
        if (!intersecttype.IsInBox(box->MinPoint, box->MaxPoint)) {
            return;
        }
    }
    numintersectinfo += intersect::instanceIntersect(intersecttype, inst, &intersectinfo[numintersectinfo],
                                                     maxintersectinfo - numintersectinfo, 2);
}

int cBXNash::terrainIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, tIntHint* hint)
{
    int count;
    TerrainCallback callback(test, info, max, count, hint, TheAIFwdDiffCache);
    count = 0;
    tBoundBox box;
    box.MinPoint = test.boxMin;
    box.MaxPoint = test.boxMax;
    intersect(callback, box);
    return count;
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

bool cBXNash::getGroundHeight(const t4Vector& pos, t4Vector& groundPos, t4Vector& groundNormal)
{
    float bottom = pos.z - 100000.0f;
    float top = pos.z + 100000.0f;
    float ideal = bracket(0.0f, (pos.z + 20.0f - bottom) / (top - bottom), 1.0f);
    cWorldLine line(t4Vector(pos.x, pos.y, bottom, 1.0f), t4Vector(pos.x, pos.y, top, 1.0f), ideal,
                    kIntPrecision_High);
    tIntersectInfo hits[64];
    int count;
    TerrainCallback callback(line, hits, 64, count, 0, TheAIFwdDiffCache);
    count = 0;
    VerticalLineProximityTest test(pos);
    intersect(callback, test);
    if (count == 0) {
        return false;
    }

    float height = pos.z;
    int best = 0;
    float bestDist = EA::Math::fAbs(hits[0].Ipos.z - height);
    for (int i = 1; i < count; i++) {
        float dist = EA::Math::fAbs((hits + i)->Ipos.z - height);
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        } else if (dist == bestDist) {
            if (orderIntersectInfo(*(hits + i), *(hits + best))) {
                best = i;
            }
        }
    }
    groundPos = (hits + best)->Ipos;
    groundNormal = (hits + best)->Inorm;
    return true;
}

void StaticObjectCallback::intersectinstance(tInstanceRecord* inst) const
{
    int flags = 1;
    if (includeridable) {
        flags = 3;
    }
    if (inst->m_iFlags & 0x20) {
        if (!intersecttype.IsInBox(inst->m_fvMin, inst->m_fvMax)) {
            return;
        }
    } else {
        if (!(inst->m_iFlags & 0x40)) {
            return;
        }
        if (!inst->m_pActiveNode->hasBoundBox()) {
            return;
        }
        const tBoundBox* box = inst->m_pActiveNode->getBoundBox();
        if (!intersecttype.IsInBox(box->MinPoint, box->MaxPoint)) {
            return;
        }
    }
    numintersectinfo += intersect::instanceIntersect(intersecttype, inst, &intersectinfo[numintersectinfo],
                                                     maxintersectinfo - numintersectinfo, flags);
}

int cBXNash::staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, bool includeridable)
{
    int count;
    StaticObjectCallback callback(test, info, max, count, includeridable);
    count = 0;
    tBoundBox box;
    box.MinPoint = test.boxMin;
    box.MaxPoint = test.boxMax;
    intersect(callback, box);
    return count;
}

// The static-object hit nearest the test's ideal parameter (ties go to orderIntersectInfo); -1 when nothing is hit.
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

// The nearest rail, flex rail or spline segment hit within radius of point over the whole octree (the
// cOverlapList::splineIntersect test run as a nash query; DevvyDont cBXNash_splineIntersect). Nothing in retail
// calls it.
int cBXNash::splineIntersect(const t4Vector& point, tIntersectInfo* info, unsigned int flags, float radius)
{
    bool hit;
    float dist;
    tBoundBox box(point);
    box.expand(radius);
    SplineCallback callback(point, info, flags, hit, dist, box);
    dist = 0.0f;
    hit = false;
    intersect(callback, box);
    return hit;
}

} // namespace ssx::online::ssx3::game
