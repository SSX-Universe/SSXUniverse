// Copied from SSX 3 (the decomp's src/intersect/overlaplist.cpp).
#include "common.h"
#include "intersect/intersectorder.h"
#include "intersect/overlaplist.h"
#include "intersect/intersectinfo.h"
#include "intersect/bxnash.h"
#include "intersect/nashcallbacks.h"
#include "intersect/worldinttypes.h"
#include "outside.h"
#include "eamath.h"
#include "world/worldcache.h"
#include "object/flexrailnode.h"
#include "object/railmodifier.h"
#include "object/spline3d.h"

namespace ssx::online::ssx3::game {

// Adds each instance in the cell whose bounds overlap the box: its own bounds when flag 0x20 is set, else (flag
// 0x40) its active node's, if that node has any. Each instance record starts with its nash::Node. The PSP asserts
// number < maximum before each add.
void OverlapInstancesCallback::operator()(const nash::Cell& cell) const
{
    for (nash::Node* node = cell.nodesinside[nash::instance].head; node; node = node->next) {
        tInstanceRecord* inst = reinterpret_cast<tInstanceRecord*>(node);
        if (inst->m_iFlags & 0x20) {
            if (number < maximum && box.isOverlaping(inst->m_fvMin, inst->m_fvMax)) {
                instances[number++] = inst;
            }
        } else if (inst->m_iFlags & 0x40) {
            if (number < maximum && inst->m_pActiveNode->hasBoundBox() && box.isOverlaping(*inst->m_pActiveNode->getBoundBox())) {
                instances[number++] = inst;
            }
        }
    }
}

// Collects the instances in the box (PSP name).
void cOverlapList::getinstances(const tBoundBox& box)
{
    deletecount = nash->getdeletecount();
    OverlapInstancesCallback callback(box, instances, numinstances, 64);
    nash->intersect(callback, box);
    numpatches = 0xFFFFFFFF; // not collected
    numtyped = 0xFFFFFFFF;
}

// Collects the typed space nodes in the box (PSP name).
void cOverlapList::gettyped(const tBoundBox& box)
{
    deletecount = nash->getdeletecount();
    OverlapTypedCallback callback(box, typed, numtyped, 512);
    nash->intersect(callback, box);
    numpatches = 0xFFFFFFFF; // not collected
    numinstances = 0xFFFFFFFF;
}

// Collects the instances and patches in the box (PSP name).
void cOverlapList::getpatchesandinstances(const tBoundBox& box)
{
    deletecount = nash->getdeletecount();
    OverlapPatchesAndInstancesCallback callback(box, instances, numinstances, 64, patches, numpatches, 64);
    nash->intersect(callback, box);
    numtyped = 0xFFFFFFFF; // not collected
}

// Collects the instances, patches and typed space nodes in the box (PSP name).
void cOverlapList::geteverything(const tBoundBox& box)
{
    deletecount = nash->getdeletecount();
    OverlapEverythingCallback callback(box, instances, numinstances, 64, patches, numpatches, 64, typed, numtyped,
                                       512);
    nash->intersect(callback, box);
}

int cOverlapList::terrainIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, tIntHint* hint)
{
    if (!nash->isWorld()) { // ONLINE: a course that isn't the game's own world
        return nash->terrainIntersect(test, info, max, hint);
    }
    int count = 0;
    for (unsigned int i = 0; i < numpatches; i++) {
        tPatchRecord* patch = patches[i];
        if ((patch->m_sSurfaceFlags & 0x41) != 0x41 || !test.IsInBox(patch->m_fvMin, patch->m_fvMax)) {
            continue;
        }

        t2Vector uv;
        t4Vector point;
        t4Vector normal;
        tAIFwdDiff* diff;
        float dist;
        nash->TheAIFwdDiffCache->GetFwdDiff(*patch, &diff);
        if (!test.IsPatchInt(patch, diff, point, normal, dist, uv, hint)) {
            continue;
        }
        info[count].Init();
        info[count].Ipos = point;
        info[count].Inorm = normal;
        info[count].Stype = patch->m_sSurfaceType;
        info[count].Patch = patch;
        info[count].Iparam = dist;
        info[count].u = uv.x;
        info[count].v = uv.y;
        count++;
    }
    for (unsigned int j = 0; j < numinstances; j++) {
        tInstanceRecord* inst = instances[j];
        if (inst->m_pCollideRecord == 0) {
            continue;
        }
        if (inst->m_iFlags & 0x20) {
            if (test.IsInBox(inst->m_fvMin, inst->m_fvMax)) {
                count += intersect::instanceIntersect(test, inst, &info[count], max - count, 2);
            }
        } else if (inst->m_iFlags & 0x40) {
            if (inst->m_pActiveNode != 0 && inst->m_pActiveNode->hasBoundBox()) {
                const tBoundBox* box = inst->m_pActiveNode->getBoundBox();
                if (test.IsInBox(box->MinPoint, box->MaxPoint)) {
                    count += intersect::instanceIntersect(test, inst, &info[count], max - count, 2);
                }
            }
        }
    }
    return count;
}

float cOverlapList::terrainIntersect(cWorldIntersectType& test, tIntersectInfo& info, tIntHint* hint)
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

int cOverlapList::staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, bool unknown)
{
    if (!nash->isWorld()) { // ONLINE: a course that isn't the game's own world
        return nash->staticObjectIntersect(test, info, max, unknown);
    }
    int count = 0;
    int flags = 1;
    if (unknown) {
        flags = 2;
    }
    for (unsigned int i = 0; i < numinstances; i++) {
        tInstanceRecord* inst = instances[i];
        if (inst->m_iFlags & 0x20) {
            if (test.IsInBox(inst->m_fvMin, inst->m_fvMax)) {
                count += intersect::instanceIntersect(test, inst, &info[count], max - count, flags);
            }
        } else if (inst->m_iFlags & 0x40) {
            if (inst->m_pActiveNode->hasBoundBox()) {
                const tBoundBox* box = inst->m_pActiveNode->getBoundBox();
                if (test.IsInBox(box->MinPoint, box->MaxPoint)) {
                    count += intersect::instanceIntersect(test, inst, &info[count], max - count, flags);
                }
            }
        }
    }
    return count;
}

int cOverlapList::splineIntersect(const t4Vector& point, tIntersectInfo* info, unsigned int flags, float radius)
{
    if (!nash->isWorld()) { // ONLINE: a course that isn't the game's own world
        return nash->splineIntersect(point, info, flags, radius);
    }
    bool hit = false;
    float dist = 0.0f;
    tBoundBox box(point);
    box.expand(radius);
    for (unsigned int i = 0; i < numtyped; i++) {
        cTypedSpaceNode* node = typed[i];
        if (node->type == kSNT_Rail) {
            // Retail passes the box's minimum twice.
            static_cast<cRailSpaceNode*>(node)->Rail->splineIntersect(box.MinPoint, box.MinPoint, point, flags, hit,
                                                                      dist, info);
        } else if (node->type == kSNT_FlexRail) {
            static_cast<cFlexRailSpaceNode*>(node)->FlexNode->splineIntersect(box.MinPoint, box.MinPoint, point,
                                                                              flags, hit, dist, info);
        } else if (node->type == kSNT_SplineSegment) {
            // The world data's segment records are their own octree nodes.
            tSplineSegmentRecord* segment = reinterpret_cast<tSplineSegmentRecord*>(node);
            if (segment->m_Parent->m_iFlags & flags) {
                intersect::staticSplineSegmentIntersect(segment, box, point, hit, dist, info);
            }
        }
    }
    return hit;
}

} // namespace ssx::online::ssx3::game
