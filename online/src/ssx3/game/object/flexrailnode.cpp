// Copied from SSX 3 (the decomp's src/object/flexrailnode.cpp).
#include "common.h"
#include "outside.h"
#include "object/flexrailnode.h"
#include "eamath.h"
#include "object/floatrailnode.h"
#include "object/springrailnode.h"
#include "util/objectinterface.h"
#include "intersect/bxnash.h"
#include "intersect/intersectinfo.h"
#include "render/tube.h"
#include "render/graphicsman.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "world/chunkresolve.h"

namespace ssx::online::ssx3::game {

// The rail's instance ids while a constructor gathers them: an array of these starts out invalid.
struct tRailInstId {
    tRailInstId() { Id.m_ID = 0xFFFFFFFF; }

    tResourceID Id;
};

// Grows the box to take in a point. Both rail updateBoundBox functions need it as an inline: written out in
// the loop, GCC indexes the node instead of walking a pointer to the position.
static inline void growBoundBox(tBoundBox& box, const t4Vector& point)
{
    if (point.x < box.MinPoint.x) {
        box.MinPoint.x = point.x;
    }
    if (point.y < box.MinPoint.y) {
        box.MinPoint.y = point.y;
    }
    if (point.z < box.MinPoint.z) {
        box.MinPoint.z = point.z;
    }
    if (point.x > box.MaxPoint.x) {
        box.MaxPoint.x = point.x;
    }
    if (point.y > box.MaxPoint.y) {
        box.MaxPoint.y = point.y;
    }
    if (point.z > box.MaxPoint.z) {
        box.MaxPoint.z = point.z;
    }
}

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A4008[] = "Tube";

cFlexRailNode::cFlexRailNode(tObjNodeType type, tInstanceRecord* instance, const tMakeFlexRailData* data)
    : cInstanceNode(1, type, instance)
{
    RailFlags = data->Flags;
    NumNodes = 0;
    for (int i = 0; i < 8; i++) {
        if (data->InstIds[i].m_ID != 0xFFFFFFFF) {
            NumNodes++;
        }
    }
    Mats = new t4Matrix[NumNodes - 1];
    Tube = new cSimpleTube(NumNodes * 8 - 9);
}

cFlexRailNode::~cFlexRailNode()
{
    delete[] Mats;
    delete Tube;
}

void cFlexRailNode::update()
{
    updateNodes();
    updateMats();
    updateSpaceHash();
}

// Recomputes the bounds and moves the rail's node in the collision octree to match.
void cFlexRailNode::updateSpaceHash()
{
    tBoundBox oldBox = BoundBox;
    const tBoundBox& box = BoundBox;
    updateBoundBox();
    cObjectInterface::getNash()->movenode(nash::kNodeType2, Node, box, oldBox);
}

// Cubic basis rows (t^3, t^2, t, 1) that render fills once; nothing reads them.
static bool sFlexRailBasisReady;
static float sFlexRailBasis[8][4];

// Starts drawing the rail but draws nothing: the cubic basis table is filled once (rows 4-7 repeat t = 3/7),
// then the per-segment loops are empty.
void cFlexRailNode::render()
{
    cGraphicsMan* graphics = GrMan;
    if (graphics->ClipBoundBox(BoundBox.MinPoint, BoundBox.MaxPoint, graphics->GetNetMatrix()) == 1) {
        return;
    }
    const float kStep = 1.0f / 7.0f;
    if (!sFlexRailBasisReady) {
        sFlexRailBasis[0][0] = 0.0f;
        sFlexRailBasis[0][1] = 0.0f;
        sFlexRailBasis[0][2] = 0.0f;
        sFlexRailBasis[0][3] = 1.0f;
        sFlexRailBasis[1][0] = kStep * kStep * kStep;
        sFlexRailBasis[1][1] = kStep * kStep;
        sFlexRailBasis[1][2] = kStep;
        sFlexRailBasis[1][3] = 1.0f;
        sFlexRailBasis[2][0] = (kStep + kStep) * (kStep + kStep) * (kStep + kStep);
        sFlexRailBasis[2][1] = (kStep + kStep) * (kStep + kStep);
        sFlexRailBasis[2][2] = (kStep + kStep);
        sFlexRailBasis[2][3] = 1.0f;
        sFlexRailBasis[3][0] = (kStep + kStep + kStep) * (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[3][1] = (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[3][2] = (kStep + kStep + kStep);
        sFlexRailBasis[3][3] = 1.0f;
        sFlexRailBasis[4][0] = (kStep + kStep + kStep) * (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[4][1] = (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[4][2] = (kStep + kStep + kStep);
        sFlexRailBasis[4][3] = 1.0f;
        sFlexRailBasis[5][0] = (kStep + kStep + kStep) * (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[5][1] = (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[5][2] = (kStep + kStep + kStep);
        sFlexRailBasis[5][3] = 1.0f;
        sFlexRailBasis[6][0] = (kStep + kStep + kStep) * (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[6][1] = (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[6][2] = (kStep + kStep + kStep);
        sFlexRailBasis[6][3] = 1.0f;
        sFlexRailBasis[7][0] = (kStep + kStep + kStep) * (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[7][1] = (kStep + kStep + kStep) * (kStep + kStep + kStep);
        sFlexRailBasis[7][2] = (kStep + kStep + kStep);
        sFlexRailBasis[7][3] = 1.0f;
        sFlexRailBasisReady = true;
    }
    graphics->SetTexture(-1, 0);
    graphics->SetBlendMode(1);
    for (int i = 0; i < NumNodes - 1; i++) {
        int j = 7;
        do {
            j--;
            // Retail had five nops per pass here: a hardware delay (likely a GS/VU wait) with no computational
            // effect, so the port leaves the pass empty.
        } while (j >= 0);
    }
}

// Finds the point of the rail's spline closest to bpos and records it in intInfo when it is nearer than dist. Each
// segment is sampled at quarters to choose the nearest chord, then the bracket for that quarter is narrowed by a
// golden-section search. minBpos and maxBpos are not used.
void cFlexRailNode::splineIntersect(const t4Vector& minBpos, const t4Vector& maxBpos, const t4Vector& bpos,
                                    unsigned int splineFilterMask, bool& hit, float& dist, tIntersectInfo* intInfo)
{
    if (RailFlags & splineFilterMask) {
        for (int seg = 0; seg < NumNodes - 1; seg++) {
            int i;
            t4Vector lastp;
            const float kTopSplit = 0.618034f;
            const float kBottomSplit = 1.0f - kTopSplit;
            float distLo;
            float distMidLo;
            float distMidHi;
            float distHi;
            float x0 = 0.0f;
            float x3 = 1.0f;
            t4Vector nextp;
            t4Vector tmp;
            const t4Matrix& mat = Mats[seg];
            lastp = splineEval(mat, x0);
            float cd = ~(bpos - lastp);
            int ci = 0;
            for (i = 1; i < 5; i++) {
                nextp = splineEval(mat, i * 0.25f);
                tmp = nextp - lastp;
                float chordParam = (bpos - lastp) * tmp / (tmp * tmp);
                chordParam = bracket(0.0f, chordParam, 1.0f);
                tmp = lastp + tmp * chordParam;
                float chordDist = ~(bpos - tmp);
                if (chordDist < cd) {
                    ci = i;
                    cd = chordDist;
                }
                lastp = nextp;
            }

            const float minx[5] = {0.0f, 0.0f, 0.0f, 0.25f, 0.25f};
            const float maxx[5] = {0.75f, 0.75f, 1.0f, 1.0f, 1.0f};
            x0 = minx[ci];
            x3 = maxx[ci];
            float x1 = x0 + (x3 - x0) * kBottomSplit;
            float x2 = x0 + (x3 - x0) * kTopSplit;
            lastp = splineEval(mat, x0);
            distLo = ~(lastp - bpos);
            lastp = splineEval(mat, x1);
            distMidLo = ~(lastp - bpos);
            lastp = splineEval(mat, x2);
            distMidHi = ~(lastp - bpos);
            lastp = splineEval(mat, x3);
            distHi = ~(lastp - bpos);
            float lastd = distMidHi;
            float lastt = x2;
            for (i = 0; i < 24 && !(EA::Math::fAbs(x3 - x0) <= 0.0005f); i++) {
                if (distMidHi < distMidLo) {
                    x0 = x1;
                    x1 = x2;
                    x2 = x1 * kTopSplit + x3 * kBottomSplit;
                    lastp = splineEval(mat, x2);
                    float d = ~(lastp - bpos);
                    distLo = distMidLo;
                    distMidLo = distMidHi;
                    distMidHi = d;
                    lastt = x2;
                    lastd = d;
                } else {
                    x3 = x2;
                    x2 = x1;
                    x1 = x2 * kTopSplit + x0 * kBottomSplit;
                    lastp = splineEval(mat, x1);
                    float d = ~(lastp - bpos);
                    distHi = distMidHi;
                    distMidHi = distMidLo;
                    distMidLo = d;
                    lastt = x1;
                    lastd = d;
                }
            }

            if (!hit || lastd < dist) {
                hit = true;
                dist = lastd;
                intInfo->Init();
                intInfo->Ipos = lastp;
                intInfo->Inorm = !splineSlope(mat, lastt);
                intInfo->Inst = Instance;
                intInfo->Mesh = getMesh(seg);
                intInfo->Seg = seg;
                intInfo->Spline = 0;
                intInfo->T = lastt;
                int mesh = intInfo->Mesh;
                if (mesh <= 0) {
                    mesh = 0;
                }
                const tMeshCollideRecord& collide = Instance->m_pCollideRecord->meshCollide(mesh);
                if (collide.SurfaceType == -1) {
                    intInfo->Stype = 0;
                } else {
                    intInfo->Stype = collide.SurfaceType;
                }
            }
        }
    }
}

void cFlexRailNode::addSpaceHash()
{
    Node = new cFlexRailSpaceNode;
    Node->FlexNode = this;
    cObjectInterface::getNash()->addnode(nash::kNodeType2, Node, BoundBox);
}

void cFlexRailNode::remSpaceHash()
{
    cObjectInterface::getNash()->remnode(nash::kNodeType2, Node, BoundBox);
    delete Node;
    Node = 0;
}

cFloatRailNode::cFloatRailNode(tInstanceRecord* instance, const tMakeFloatRailData* data)
    : cFlexRailNode(ATYPE_FLOATRAIL, instance, data)
{
    LSpring = data->LSpring;
    LDamp = data->LDamp;
    ForceScale = data->ForceScale;
    tRailInstId ids[8];
    int meshes[8];
    int count = 0;
    const _tResourceID* id = data->InstIds;
    const int* mesh = data->Meshes;
    for (int n = 0; n < 8; n++, id++, mesh++) {
        if (id->m_ID != 0xFFFFFFFF) {
            ids[count].Id = *id;
            meshes[count] = *mesh;
            count++;
        }
    }
    Nodes = new tFloatRailNode[NumNodes];
    for (int i = 0; i < NumNodes; i++) {
        Nodes[i].InstId = ids[i].Id;
        Nodes[i].Mesh = meshes[i];
        Nodes[i].Vel = t4Vector::Zero;
        Nodes[i].Force = t4Vector::Zero;
        getPosition(Nodes[i]);
        Nodes[i].OPos = Nodes[i].Pos;
    }
    updateMats();
    updateBoundBox();
    addSpaceHash();
}

cFloatRailNode::~cFloatRailNode()
{
    remSpaceHash();
    delete[] Nodes;
}

void cFloatRailNode::updateBoundBox()
{
    BoundBox.MinPoint = BoundBox.MaxPoint = Nodes[0].Pos;
    for (int i = 1; i < NumNodes; i++) {
        growBoundBox(BoundBox, Nodes[i].Pos);
    }
    BoundBox.expand(200.0f);
}

void cFloatRailNode::getPosition(tFloatRailNode& node) const
{
    t4Matrix transform;
    tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(node.InstId);
    buildMeshMat(instance, node.Mesh, transform);
    node.Pos = node.OPos = transform.getOffset();
}

// Rebuilds the segment cubics from the node positions; the end segments repeat the end node.
void cFloatRailNode::updateMats()
{
    int i = 1;
    updateMat(Mats[0], Nodes[0].Pos, Nodes[0].Pos, Nodes[1].Pos, Nodes[2].Pos);
    for (; i < NumNodes - 2; i++) {
        updateMat(Mats[i], Nodes[i - 1].Pos, Nodes[i].Pos, Nodes[i + 1].Pos, Nodes[i + 2].Pos);
    }
    updateMat(Mats[i], Nodes[i - 1].Pos, Nodes[i].Pos, Nodes[i + 1].Pos, Nodes[i + 1].Pos);
}

void cFloatRailNode::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
    if (info.Seg >= 0) {
        Nodes[info.Seg].Force += force * (1.0f - info.T);
        Nodes[info.Seg + 1].Force += force * info.T;
    }
}

void cFloatRailNode::updateIntersectInfo(tIntersectInfo& info)
{
    if (info.Seg >= 0) {
        info.Ivel += Nodes[info.Seg].Vel * info.T;
        info.Ivel += Nodes[info.Seg + 1].Vel * (1.0f - info.T);
    }
}

// Integrates each node: a spring to its old position, the applied force and damping give the acceleration.
void cFloatRailNode::updateNodes()
{
    float dt = cObjectInterface::getUpdateTime();
    tFloatRailNode* node = Nodes;
    for (int i = 0; i < NumNodes; i++) {
        if (cObjectInterface::getWorld()->getInstanceResource(node->InstId)->m_pActiveNode) {
            getPosition(*node);
        }
        float spring = -LSpring;
        t4Vector accel = (node->Pos - node->OPos) * spring + node->Force * ForceScale;
        accel += node->Vel * -LDamp;
        node->Pos += node->Vel * dt;
        node->Vel += accel * dt;
        node->Force = t4Vector::Zero;
        node++;
    }
}

cSpringRailNode::cSpringRailNode(tInstanceRecord* instance, const tMakeSpringRailData* data)
    : cFlexRailNode(ATYPE_SPRINGRAIL, instance, data)
{
    ASpring = data->ASpring;
    ADamp = data->ADamp;
    TorqueScale = data->TorqueScale;
    tRailInstId ids[8];
    int meshes[8];
    int count = 0;
    const _tResourceID* id = data->InstIds;
    const int* mesh = data->Meshes;
    for (int n = 0; n < 8; n++, id++, mesh++) {
        if (id->m_ID != 0xFFFFFFFF) {
            ids[count].Id = *id;
            meshes[count] = *mesh;
            count++;
        }
    }
    Nodes = new tSpringRailNode[NumNodes];
    for (int i = 0; i < NumNodes; i++) {
        Nodes[i].InstId = ids[i].Id;
        Nodes[i].Mesh = meshes[i];
        Nodes[i].W = t4Vector::Zero;
        Nodes[i].T = t4Vector::Zero;
        Nodes[i].O = t4Vector::Zero;
        Nodes[i].V = t4Vector::Zero;
        getPosition(Nodes[i]);
    }
    for (int j = 0; j < NumNodes - 1; j++) {
        Nodes[j].V = Nodes[j + 1].P - Nodes[j].P;
    }
    updateMats();
    updateBoundBox();
    addSpaceHash();
}

cSpringRailNode::~cSpringRailNode()
{
    remSpaceHash();
    delete[] Nodes;
}

void cSpringRailNode::updateBoundBox()
{
    BoundBox.MinPoint = BoundBox.MaxPoint = Nodes[0].P;
    for (int i = 1; i < NumNodes; i++) {
        growBoundBox(BoundBox, Nodes[i].P);
    }
    BoundBox.expand(200.0f);
}

void cSpringRailNode::getPosition(tSpringRailNode& node) const
{
    t4Matrix transform;
    tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(node.InstId);
    buildMeshMat(instance, node.Mesh, transform);
    node.P = transform.getOffset();
}

// Rebuilds the segment cubics from the node positions; the end segments repeat the end node.
void cSpringRailNode::updateMats()
{
    int i = 1;
    updateMat(Mats[0], Nodes[0].P, Nodes[0].P, Nodes[1].P, Nodes[2].P);
    for (; i < NumNodes - 2; i++) {
        updateMat(Mats[i], Nodes[i - 1].P, Nodes[i].P, Nodes[i + 1].P, Nodes[i + 2].P);
    }
    updateMat(Mats[i], Nodes[i - 1].P, Nodes[i].P, Nodes[i + 1].P, Nodes[i + 1].P);
}

// Read by cFlexRailNode::splineIntersect and cRailModifier::splineIntersect.
extern const float D_0048E7D8[6] = {0.0f, 0.0f, 0.0f, 0.25f, 0.25f, 0.0f};

// Read by cFlexRailNode::splineIntersect and cRailModifier::splineIntersect.
extern const float D_0048E7F0[6] = {0.75f, 0.75f, 1.0f, 1.0f, 1.0f, 0.0f};

// Turns the force, capped at 200, into a torque about each node up to the hit segment, scaled by the node's
// segment length against the lever arm from the first node.
void cSpringRailNode::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
    t4Vector capped;
    float length = ~force;
    if (length > 200.0f) {
        capped = (200.0f / length) * force;
    } else {
        capped = force;
    }
    if (info.Seg >= 0) {
        t4Vector arm = info.Ipos - Nodes[0].P;
        t4Vector torque = capped % arm;
        float armLength = ~arm;
        for (int i = 0; i < info.Seg; i++) {
            t4Vector lever = arm;
            lever.makeLength(~Nodes[i].V); // the result is unused
            Nodes[i].T += torque * (~Nodes[i].V / armLength) * TorqueScale;
        }
        Nodes[info.Seg].T += torque * (~(info.Ipos - Nodes[info.Seg].P) / armLength) * TorqueScale;
    }
}

// Adds the angular velocity of each node up to the hit segment, at the hit point, to the hit velocity.
void cSpringRailNode::updateIntersectInfo(tIntersectInfo& info)
{
    if (info.Seg >= 0) {
        for (int i = 0; i <= info.Seg; i++) {
            info.Ivel += (info.Ipos - Nodes[i].P) % Nodes[i].W;
        }
    }
}

// Integrates each segment's angular spring (offset O, angular velocity W, torque T), then rebuilds the node
// positions by turning each segment by the rotation summed along the rail.
void cSpringRailNode::updateNodes()
{
    float dt = cObjectInterface::getUpdateTime();
    t4Vector accel[8];
    for (int i = 0; i < NumNodes - 1; i++) {
        accel[i] = -ASpring * Nodes[i].O;
        accel[i] += -ADamp * Nodes[i].W;
    }
    for (int i = 0; i < NumNodes - 1; i++) {
        accel[i] += Nodes[i].T;
    }
    for (int i = 0; i < NumNodes - 1; i++) {
        t4Vector step;
        step = dt * accel[i];
        Nodes[i].O += dt * Nodes[i].W;
        Nodes[i].W += step;
    }
    t4Vector rotation = t4Vector::Zero;
    for (int i = 0; i < NumNodes - 1; i++) {
        rotation += Nodes[i].O;
        float length = ~Nodes[i].V;
        t4Vector segment = length * !(Nodes[i].V + Nodes[i].V % rotation);
        Nodes[i + 1].P = Nodes[i].P + segment;
    }
    for (int i = 0; i < NumNodes; i++) {
        Nodes[i].T = t4Vector::Zero;
    }
}

} // namespace ssx::online::ssx3::game
