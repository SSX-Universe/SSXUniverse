// Copied from SSX 3 (the decomp's src/object/railmodifier.cpp).
#include "common.h"
#include "object/railmodifier.h"
#include "object/instancenode.h"
#include "util/objectinterface.h"
#include "intersect/bxnash.h"
#include "outside.h"
#include "object/flexrailnode.h"
#include "world/chunkresolve.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "object/spline3d.h"
#include "eamath.h"
#include "intersect/intersectinfo.h"

namespace ssx::online::ssx3::game {

// Inserts the link directly after this one.
void cRailLink::add(cRailLink* link)
{
    if (Next) {
        Next->Prev = link;
    }
    link->Prev = this;
    link->Next = Next;
    Next = link;
}

// Links link in at the end of this list.
void cRailLink::append(cRailLink* link)
{
    cRailLink* last = this;
    while (last->Next) {
        last = last->Next;
    }
    link->Next = 0;
    link->Prev = last;
    last->Next = link;
}

void cRailLink::unlink()
{
    if (Next) {
        Next->Prev = Prev;
    }
    if (Prev) {
        Prev->Next = Next;
    }
    Next = 0;
    Prev = 0;
}

// Attaches the rail to the instance and takes its spline's segments out of the collision tree.
cRailModifier::cRailModifier(const tAddRailData& data, tInstanceRecord* instance)
{
    Next = 0;
    Prev = 0;
    Instance = instance;
    SplineId = data.SplineId;
    Mesh = data.Mesh;
    if (!Instance->m_pActiveNode->hasBoundBox()) {
        tBoundBox box(Instance->m_fvMin, Instance->m_fvMax);
        BoundBox = tBoundBox(box);
        t4Vector margin(100.0f, 100.0f, 100.0f, 0.0f);
        BoundBox.MinPoint -= margin;
        BoundBox.MaxPoint += margin;
    }
    buildXform();
    updateBoundBox();
    cObjectInterface::getNash()->addnode(nash::kNodeType2, Node, BoundBox);
    tSplineRecord* spline = cObjectInterface::getWorld()->getSplineResource(SplineId);
    tSplineSegmentRecord* segment = reinterpret_cast<tSplineSegmentRecord*>(spline->mpStartSegment.get());
    for (int i = 0; i < spline->mNumSegments; i++) {
        tBoundBox box(segment->m_fvMin, segment->m_fvMax);
        cObjectInterface::getNash()->remnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(segment), box);
        segment = segment->m_NextSeg;
    }
    SSXApp->MovedRails.push_back(this); // ONLINE
}

// Loads the saved state and takes the spline's segments out of the collision tree.
// Puts the spline's segments back into the collision tree and takes the rail's node out.
cRailModifier::~cRailModifier()
{
    std::erase(SSXApp->MovedRails, this); // ONLINE
    cObjectInterface::getNash()->remnode(nash::kNodeType2, Node, BoundBox);
    delete Node;
    tSplineRecord* spline = cObjectInterface::getWorld()->getSplineResource(SplineId);
    tSplineSegmentRecord* segment = reinterpret_cast<tSplineSegmentRecord*>(spline->mpStartSegment.get());
    for (int i = 0; i < spline->mNumSegments; i++) {
        tBoundBox box(segment->m_fvMin, segment->m_fvMax);
        cObjectInterface::getNash()->addnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(segment), box);
        segment = segment->m_NextSeg;
    }
}

// Takes the instance node's bounds, grown by 100 on every side.
void cRailModifier::updateBoundBox()
{
    if (Instance->m_pActiveNode->hasBoundBox()) {
        BoundBox = *Instance->m_pActiveNode->getBoundBox();
        BoundBox.expand(100.0f);
    }
}

static inline t4Matrix animscalemult(const t4Matrix& local, const t4Vector& scale, const t4Matrix& parent)
{
    t4Matrix scaled;
    scaled.Rows.XAxis = parent.getXAxis();
    scaled.Rows.YAxis = parent.getYAxis();
    scaled.Rows.ZAxis = parent.getZAxis();
    t4Vector scaledOffset;
    t4Vector offset = parent.getOffset();
    scaledOffset.x = offset.x * scale.x;
    scaledOffset.y = offset.y * scale.y;
    scaledOffset.z = offset.z * scale.z;
    scaledOffset.w = offset.w * scale.w;
    scaled.setOffset(scaledOffset);
    return local * scaled;
}

// Builds the inverse of the transform of the instance (or of one of its meshes) and makes the octree node.
void cRailModifier::buildXform()
{
    tModelRecord* model = Instance->m_pModel;
    tMeshHeirarchyRecord* meshes = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    if (Mesh < 0) {
        XForm = Instance->m_fmTransform;
    } else {
        float scale = Instance->m_fScale;
        t4Vector scaleVec(scale, scale, scale, 1.0f);
        int mesh = Mesh;
        XForm = *meshes[mesh].m_MeshMatrix.m_pMatrix;
        {
            t4Vector scaledOffset;
            t4Vector offset = XForm.getOffset();
            scaledOffset.x = offset.x * scaleVec.x;
            scaledOffset.y = offset.y * scaleVec.y;
            scaledOffset.z = offset.z * scaleVec.z;
            scaledOffset.w = offset.w * scaleVec.w;
            XForm.setOffset(scaledOffset);
        }
        int parent = meshes[mesh].m_iParentID;
        while (parent != -1) {
            XForm = animscalemult(XForm, scaleVec, *meshes[parent].m_MeshMatrix.m_pMatrix);
            parent = meshes[parent].m_iParentID;
        }
        XForm = XForm * Instance->m_fmTransform;
    }
    XForm.transposeInverse();
    Node = new cRailSpaceNode;
    Node->Rail = this;
}

// Recomputes the bounds and moves the rail's octree node to match.
void cRailModifier::update()
{
    tBoundBox oldBox = BoundBox;
    const tBoundBox& box = BoundBox;
    updateBoundBox();
    cObjectInterface::getNash()->movenode(nash::kNodeType2, Node, box, oldBox);
}

// The mesh's transform, taken through the rail's inverse transform.
void cRailModifier::getInvMat(t4Matrix& mat)
{
    cInstanceNode::buildMeshMat(Instance, Mesh, mat);
    mat = XForm * mat;
}

// Finds the point of the rail's spline nearest to point. Each segment's cubic is taken through the rail's transform,
// sampled at five points (the nearest point on each chord between them), then narrowed by a golden-section search
// around the best sample. A hit closer than dist (or the first one) is recorded in info. minPos and maxPos are not
// used.
void cRailModifier::splineIntersect(const t4Vector& minPos, const t4Vector& maxPos, const t4Vector& point,
                                    unsigned int flags, bool& hit, float& dist, tIntersectInfo* info)
{
    tSplineRecord* spline = cObjectInterface::getWorld()->getSplineResource(SplineId);
    if (!(spline->m_iFlags & flags)) {
        return;
    }
    t4Matrix invMat;
    getInvMat(invMat);
    tSplineSegmentRecord* seg = reinterpret_cast<tSplineSegmentRecord*>(spline->mpStartSegment.get());
    for (int i = 0; i < spline->mNumSegments; i++) {
        float tLo = 0.0f;
        float tHi = 1.0f;
        t4Vector pos;
        t4Vector next;
        t4Vector chord;
        t4Matrix segMat(seg->m_fmBasisMat * invMat);

        // The chord samples.
        pos = splineEval(segMat, tLo);
        float best = ~(point - pos);
        int bestIdx = 0;
        int k;
        for (k = 1; k < 5; k++) {
            next = splineEval(segMat, k * 0.25f);
            chord = next - pos;
            float s = bracket(0.0f, ((point - pos) * chord) / (chord * chord), 1.0f);
            chord = pos + s * chord;
            float d = ~(point - chord);
            if (d < best) {
                best = d;
                bestIdx = k;
            }
            pos = next;
        }

        // The golden-section search over the samples either side of the best one.
        const float minx[5] = {0.0f, 0.0f, 0.0f, 0.25f, 0.25f};
        const float maxx[5] = {0.75f, 0.75f, 1.0f, 1.0f, 1.0f};
        tLo = minx[bestIdx];
        tHi = maxx[bestIdx];
        float tc = tLo + (tHi - tLo) * 0.381966f;
        float td = tLo + (tHi - tLo) * 0.618034f;
        pos = splineEval(segMat, tLo);
        float fa = ~(pos - point);
        pos = splineEval(segMat, tc);
        float fc = ~(pos - point);
        pos = splineEval(segMat, td);
        float fd = ~(pos - point);
        float t = td;
        float d = fd;
        pos = splineEval(segMat, tHi);
        float fb = ~(pos - point);
        for (k = 0; k < 24; k++) {
            if (EA::Math::fAbs(tHi - tLo) <= 0.0005f) {
                break;
            }
            if (fd < fc) {
                tLo = tc;
                tc = td;
                td = tc * 0.618034f + tHi * 0.381966f;
                pos = splineEval(segMat, td);
                float probe = ~(pos - point);
                fc = fd;
                fd = probe;
                t = td;
                d = fd;
            } else {
                tHi = td;
                td = tc;
                tc = td * 0.618034f + tLo * 0.381966f;
                pos = splineEval(segMat, tc);
                float probe = ~(pos - point);
                fd = fc;
                fc = probe;
                t = tc;
                d = fc;
            }
        }

        if (!hit || d < dist) {
            hit = true;
            dist = d;
            info->Init();
            info->Ipos = pos;
            info->Inorm = !splineSlope(segMat, t);
            info->Stype = spline->m_eSurfaceType;
            info->Inst = Instance;
            info->Mesh = Mesh;
            info->T = t;
            info->Spline = spline;
            info->Patch = 0;
        }
        seg = seg->m_NextSeg;
    }
}

void cRailModifier::render() {}

} // namespace ssx::online::ssx3::game
