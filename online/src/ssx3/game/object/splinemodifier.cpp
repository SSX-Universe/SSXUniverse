// Copied from SSX 3 (the decomp's src/object/splinemodifier.cpp).
#include "common.h"
#include "object/splinemodifier.h"
#include "object/movenode.h"
#include "outside.h"
#include "util/objectinterface.h"
#include "object/instancenode.h"
#include "intersect/bxnash.h"
#include "eamath.h"
#include "render/graphicsman.h"
#include "intersect/intersectinfo.h"
#include "bx/bxutil.h"

namespace ssx::online::ssx3::game {

cSplineModifier::cSplineModifier(const tAddSplineData& data)
{
    Spline.SplineId.m_ID = 0xFFFFFFFF;
    Spline.Seg = 0;
    Spline.SegNum = 0;
    Spline.Length = 0.0f;
    State.Radius = 0.0f;
    State.SequenceType = data.Sequence;
    State.OrientType = data.Orient;
    State.HeadTweak = deg2rad(data.Heading);
    State.Force = data.Force * 100.0f;
    State.ForceTime = data.ForceTime;
    Spline.init(data.SplineId);
    setSpeed(data.Speed);
    if (data.Speed >= 0.0f) {
        State.OffsetDistance = 0.0f;
    } else {
        State.OffsetDistance = Spline.getLength();
    }
    State.Start = data.Start != 0;
    State.Complete = false;
    if (data.StartDistance != 0.0f) {
        State.OffsetDistance = data.StartDistance;
    }
    State.OffsetDistance += worldFrand(-1.0f, 1.0f) * data.RandomDistance;
    if (State.OffsetDistance < 0.0f || State.OffsetDistance > Spline.getLength()) {
        State.OffsetDistance = 0.0f;
    }
    Dir = t4Vector::Zero;
    DDir = t4Vector::Zero;
    State.RootTransformDirty = true;
    X2 = 0.0f;
    Y2 = 0.0f;
}

// The speed is given in km/h and kept in cm/s.
void cSplineModifier::setSpeed(float speed)
{
    State.Velocity = speed * (1000.0f / 36.0f);
}

// Moves along the spline. What happens at either end depends on the sequence type: 0 stops there, 2 bounces,
// 4 stops, and any other type wraps round (at the start, 4 stops at 0 like 0).
void cSplineModifier::update()
{
    if (State.ForceTime > 0.0f) {
        State.ForceTime -= cObjectInterface::getUpdateTime();
        State.Velocity += State.Force * cObjectInterface::getUpdateTime();
    }
    if (State.Start && !State.Complete) {
        State.OffsetDistance += State.Velocity * cObjectInterface::getUpdateTime();
        if (State.OffsetDistance < 0.0f) {
            if (State.SequenceType == 0) {
                State.OffsetDistance = 0.0f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else if (State.SequenceType == 2) {
                State.Velocity = -State.Velocity;
                State.OffsetDistance = -State.OffsetDistance;
            } else if (State.SequenceType == 4) {
                State.OffsetDistance = 0.0f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else {
                State.OffsetDistance += Spline.Length;
            }
        } else if (State.OffsetDistance >= Spline.Length) {
            if (State.SequenceType == 0) {
                State.OffsetDistance = Spline.Length - 0.1f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else if (State.SequenceType == 2) {
                State.Velocity = -State.Velocity;
                State.OffsetDistance = State.OffsetDistance - (State.OffsetDistance - (Spline.Length - 0.1f));
            } else if (State.SequenceType == 4) {
                State.OffsetDistance = Spline.Length - 0.1f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else {
                State.OffsetDistance -= Spline.Length;
            }
        }
        State.RootTransformDirty = true;
    }
}

// Places the instance at its distance along the spline. Orient type 2 or 3 turns it to face along the spline
// (yaw) and 1 or 3 tilts it to the spline's slope (pitch); HeadTweak then turns it about the up axis.
void cSplineModifier::updateRootTransform()
{
    float roll = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    Spline.getPos(State.OffsetDistance, Pos, Dir, DDir);
    X2 = Dir.x * Dir.x;
    Y2 = Dir.y * Dir.y;
    t4Vector dir = !Dir;
    if (State.OrientType == 2 || State.OrientType == 3) {
        yaw = pitch - EA::Math::fATan2(dir.y, dir.x);
    }
    if (State.OrientType == 1 || State.OrientType == 3) {
        pitch += EA::Math::fATan2(Dir.z, EA::Math::fSqrt(X2 + Y2));
    }
    t3Vector rot(roll, pitch, yaw);
    t3Vector pos;
    pos = Pos;
    Transform.makeAnimMat(pos, rot);
    cSplineModifierState& state = State;
    if (state.HeadTweak != 0.0f) {
        t4Matrix tweak;
        tweak.setRotation(t4Vector::ZAxis, state.HeadTweak);
        Transform = tweak * Transform;
    }
    State.RootTransformDirty = false;
}

// 99.08%: one vector copy pair in the other order (see docs/problematic_functions.md).
// Adds the motion of the spline at the hit point to the hit's velocity and spin.
void cSplineModifier::updateIntersectInfo(tIntersectInfo& info)
{
    cSplineModifierState& state = State;
    if (state.Start && !state.Complete) {
        float pitch, yaw;
        yaw = pitch = 0.0f;
        if (EA::Math::fAbs(Dir.x) > 0.00001f) {
            yaw = -X2 / (X2 + Y2);
            yaw *= DDir.y / Dir.x - Dir.y * DDir.x / X2;
            pitch = 1.0f / EA::Math::fSqrt(X2 + Y2) * (DDir.z - Dir.z * (DDir.x + DDir.y) / (X2 + Y2));
        }
        t4Vector velocity = !Dir * state.Velocity;
        t4Vector angVel;
        angVel.x = 0.0f;
        angVel.z = yaw * State.Velocity;
        angVel.y = pitch * State.Velocity;
        angVel.w = 0.0f;
        angVel = Transform * angVel;
        t4Vector offset = info.Ipos - Pos;
        info.Ivel += velocity + offset % angVel;
        info.Iangvel += angVel;
    }
}

// Signal 400 sets the speed, 401 restarts the spline, 402 reverses the direction; each one restarts it.
void cSplineModifier::signal(int signal, float value)
{
    if (signal == 400) {
        setSpeed(value);
        State.Complete = false;
        State.Start = true;
    } else if (signal == 401) {
        State.Complete = false;
        State.Start = true;
    } else if (signal == 402) {
        State.Velocity = -State.Velocity;
        State.Complete = false;
        State.Start = true;
    }
}

cMultiSplineModifier::cMultiSplineModifier(const tAddMultiSplineData& data, tInstanceRecord* instance)
{
    Instance = instance;
    Spline.SplineId.m_ID = 0xFFFFFFFF;
    Spline.Seg = 0;
    Spline.SegNum = 0;
    Spline.Length = 0.0f;
    Radius = 0.0f;
    NumModels = data.NumModels;
    OrientType = data.Orient;
    HeadTweak = deg2rad(data.Heading);
    Spline.init(data.SplineId);
    setSpeed(data.Speed);
    // Backwards movement starts at the far end.
    if (data.Speed >= 0.0f) {
        OffsetDistance = 0.0f;
    } else {
        OffsetDistance = Spline.Length;
    }
    DrawPath = data.DrawSpline != 0;
    Colour = tARGB(data.ColourA, data.ColourR, data.ColourG, data.ColourB);
    if (data.StartDistance != 0.0f) {
        OffsetDistance = data.StartDistance;
    }
    if (OffsetDistance < 0.0f || OffsetDistance > Spline.Length) {
        OffsetDistance = 0.0f;
    }
    allocNodes();
    allocInstances();
    setupNodes();
    updateNodes();
    setupOverlapSystem();
    if (Instance->m_iFlags & 0x100) {
        FocusCount = 1;
    } else {
        FocusCount = 0;
    }
}

// Rebuilds the modifier from a replay, allocating the copies under their saved IDs.
// Takes the copies out of the collision octree, then frees their instances and the per-copy arrays.
cMultiSplineModifier::~cMultiSplineModifier()
{
    restoreOverlapSystem();
    if (AnimMats) {
        delete[] AnimMats;
    }
    if (Nodes) {
        delete[] Nodes;
    }
    for (int i = 0; i < NumModels; i++) {
        cObjectInterface::getInstanceMan()->freeInstance(NodeInst[i]);
    }
    if (NodeInst) {
        delete[] NodeInst;
    }
}

void cMultiSplineModifier::allocNodes()
{
    t4Matrix*& animMats = AnimMats; // retail takes the member's address before the allocation
    animMats = new t4Matrix[Instance->m_pModel->m_iNumMeshes];
    tMultiNode*& nodes = Nodes;
    nodes = new (kOnlineClear) tMultiNode[NumModels];
    NodeInst = new tInstanceRecord*[NumModels];
}

void cMultiSplineModifier::allocInstances()
{
    for (int i = 0; i < NumModels; i++) {
        NodeInst[i] = cObjectInterface::getInstanceMan()->allocInstance();
    }
}

// Makes every model a copy of the source instance. The first record keeps its own resource ID.
void cMultiSplineModifier::setupNodes()
{
    tResourceID id = NodeInst[0]->m_RID;
    MEM_copy(NodeInst[0], Instance, sizeof(tInstanceRecord));
    NodeInst[0]->m_RID = id;
    for (int i = 1; i < NumModels; i++) {
        cObjectInterface::getInstanceMan()->copyInstance(NodeInst[i], Instance);
        NodeInst[i]->m_iFlags = (NodeInst[i]->m_iFlags & ~0x40u) | 0x20;
        NodeInst[i]->m_iFlags &= ~0x100u;
    }
}

// speed is in km/h; Velocity is in cm/s.
void cMultiSplineModifier::setSpeed(float speed)
{
    Velocity = speed * (100.0f / 3.6f);
}

// Moves the models along the spline, wrapping at either end.
void cMultiSplineModifier::update()
{
    OffsetDistance += Velocity * cObjectInterface::getUpdateTime();
    if (OffsetDistance < 0.0f) {
        OffsetDistance += Spline.getLength();
    } else if (OffsetDistance >= Spline.getLength()) {
        OffsetDistance -= Spline.getLength();
    }
    RootTransformDirty = true;
}

void cMultiSplineModifier::updateRootTransform()
{
    updateNodes();
}

// 97.96%, see docs/problematic_functions.md: retail increments the loop counter one instruction earlier.
// Adds every copy but the first to the collision tree, with a box of the model's radius around it.
void cMultiSplineModifier::setupOverlapSystem()
{
    tBoundBox box;
    Instance->m_pActiveNode->getBoundBoxInfo(box, Radius);
    const cMultiSplineModifierState* state = this;
    for (int i = 1; i < NumModels; i++) {
        t4Vector extent(state->Radius, state->Radius, state->Radius, 0.0f);
        Nodes[i].BoundBox.MinPoint = NodeInst[i]->m_fmTransform.getOffset() - extent;
        Nodes[i].BoundBox.MaxPoint = NodeInst[i]->m_fmTransform.getOffset() + extent;
        nash::Node* node = reinterpret_cast<nash::Node*>(NodeInst[i]);
        cObjectInterface::getNash()->addnode(nash::instance, node, Nodes[i].BoundBox);
    }
}

// Takes every copy but the first out of the collision tree.
void cMultiSplineModifier::restoreOverlapSystem()
{
    for (int i = 1; i < NumModels; i++) {
        nash::Node* node = reinterpret_cast<nash::Node*>(NodeInst[i]);
        cObjectInterface::getNash()->remnode(nash::instance, node, Nodes[i].BoundBox);
    }
}

// Fits every copy but the first with a box of the model's radius around it, and moves it to match in the
// collision tree.
// 94.55%: three instructions are scheduled differently (docs/problematic_functions.md).
void cMultiSplineModifier::updateOverlapSystem()
{
    if (RootTransformDirty) {
        updateRootTransform();
    }
    for (int i = 1; i < NumModels; i++) {
        tBoundBox oldBox = Nodes[i].BoundBox;
        float radius = Radius;
        t4Vector extent;
        extent.x = radius;
        extent.y = radius;
        extent.z = radius;
        extent.w = 0.0f;
        Nodes[i].BoundBox.MinPoint = NodeInst[i]->m_fmTransform.getOffset() - extent;
        Nodes[i].BoundBox.MaxPoint = NodeInst[i]->m_fmTransform.getOffset() + extent;
        nash::Node* node = reinterpret_cast<nash::Node*>(NodeInst[i]); // starts with the node's links
        cObjectInterface::getNash()->movenode(nash::instance, node, Nodes[i].BoundBox, oldBox);
        NodeInst[i]->m_fvMin = Nodes[i].BoundBox.MinPoint;
        NodeInst[i]->m_fvMax = Nodes[i].BoundBox.MaxPoint;
    }
}

int cMultiSplineModifier::incFocusCount(tInstanceRecord* instance)
{
    return ++FocusCount;
}

int cMultiSplineModifier::decFocusCount(tInstanceRecord* instance)
{
    return --FocusCount;
}

// The modifier's own instance takes its node's root transform; the other instances keep their placed one.
const t4Matrix* cMultiSplineModifier::getRootTransform(tInstanceRecord* instance)
{
    if (RootTransformDirty) {
        updateRootTransform();
    }
    if (instance == Instance) {
        return instance->m_pActiveNode->getRootTransform();
    }
    return &instance->m_fmTransform;
}

// The modifier's own instance uses its node's animation matrices, if it has any; for the other instances the
// node makes them from the instance's transform.
const t4Matrix* cMultiSplineModifier::getAnimMats(tInstanceRecord* instance)
{
    if (instance == Instance) {
        if (Instance->m_pActiveNode->hasAnimMats()) {
            return Instance->m_pActiveNode->getAnimMats();
        }
        return 0;
    }
    Instance->m_pActiveNode->makeAnimMats(&instance->m_fmTransform, AnimMats);
    return AnimMats;
}

// The instance's active node is always this modifier's cMoveNode.
void cMultiSplineModifier::postUpdate()
{
    static_cast<cMoveNode*>(Instance->m_pActiveNode.get())->updateRootTransform();
}

// Spaces the models evenly along the spline from OffsetDistance and places each one's instance there, oriented
// like cSplineModifier::updateRootTransform.
void cMultiSplineModifier::updateNodes()
{
    float distance[256];
    float spacing = Spline.getLength() / NumModels;
    distance[0] = OffsetDistance;
    for (int i = 1; i < NumModels; i++) {
        distance[i] = distance[i - 1] + spacing;
    }
    for (int i = 0; i < NumModels; i++) {
        if (distance[i] < 0.0f) {
            distance[i] += Spline.getLength();
        } else if (distance[i] >= Spline.getLength()) {
            distance[i] -= Spline.getLength();
        }
    }
    cMultiSplineModifierState& state = *this;
    t4Matrix tweak;
    if (HeadTweak != 0.0f) {
        tweak.setRotation(t4Vector::ZAxis, state.HeadTweak);
    }
    tMultiNode* node = Nodes;
    for (int i = 0; i < NumModels; i++, node++) {
        float roll = 0.0f;
        float pitch = 0.0f;
        float yaw = 0.0f;
        Spline.getPos(distance[i], node->Pos, node->Dir, node->DDir);
        node->X2 = node->Dir.x * node->Dir.x;
        node->Y2 = node->Dir.y * node->Dir.y;
        if (OrientType == 2 || OrientType == 3) {
            yaw = pitch - EA::Math::fATan2(node->Dir.y, node->Dir.x);
        }
        if (OrientType == 1 || OrientType == 3) {
            pitch += EA::Math::fATan2(node->Dir.z, EA::Math::fSqrt(node->X2 + node->Y2));
        }
        t3Vector rot(roll, pitch, yaw);
        t4Matrix& mat = NodeInst[i]->m_fmTransform;
        mat.makeAnimMat(reinterpret_cast<const t3Vector&>(node->Pos), rot);
        if (HeadTweak != 0.0f) {
            mat = tweak * mat;
        }
    }
    RootTransformDirty = false;
}

// 99.98%: one vector copy pair in the other order (see docs/problematic_functions.md).
// Adds the motion of the copy that was hit (found by its instance) to the hit's velocity and spin, the same way
// as cSplineModifier::updateIntersectInfo.
void cMultiSplineModifier::updateIntersectInfo(tIntersectInfo& info)
{
    int i;
    for (i = 0; i < NumModels; i++) {
        if (NodeInst[i] == info.Inst) {
            break;
        }
    }
    if (i < NumModels) {
        tMultiNode* node = &Nodes[i];
        float pitch, yaw;
        yaw = pitch = 0.0f;
        if (EA::Math::fAbs(node->Dir.x) > 0.00001f) {
            yaw = -node->X2 / (node->X2 + node->Y2);
            yaw *= node->DDir.y / node->Dir.x - node->Dir.y * node->DDir.x / node->X2;
            pitch = 1.0f / EA::Math::fSqrt(node->X2 + node->Y2)
                    * (node->DDir.z - node->Dir.z * (node->DDir.x + node->DDir.y) / (node->X2 + node->Y2));
        }
        t4Vector velocity = !node->Dir * Velocity;
        t4Vector angVel;
        angVel.x = 0.0f;
        angVel.z = yaw * Velocity;
        angVel.y = pitch * Velocity;
        angVel.w = 0.0f;
        angVel = NodeInst[i]->m_fmTransform * angVel;
        t4Vector offset = info.Ipos - node->Pos;
        info.Ivel += velocity + offset % angVel;
        info.Iangvel += angVel;
    }
}

// Draws every copy but the first (the instance itself) that the view can see.
void cMultiSplineModifier::render()
{
    if (RootTransformDirty) {
        updateRootTransform();
    }
    cInstanceNode* node = Instance->m_pActiveNode;
    cGraphicsMan* graphics = GrMan;
    for (int i = 1; i < NumModels; i++) {
        int clip = graphics->ClipBoundBox(Nodes[i].BoundBox.MinPoint, Nodes[i].BoundBox.MaxPoint,
                                          graphics->GetNetMatrix());
        if (clip != 1) {
            node->makeAnimMats(&NodeInst[i]->m_fmTransform, AnimMats);
            if (clip) {
                node->renderModel(AnimMats, 0x420);
            } else {
                node->renderModel(AnimMats, 0x400);
            }
        }
    }
    if (DrawPath) {
        Spline.draw(Colour);
    }
}

// Saves NumModels to FocusCount, the spline, the instance and each copy's instance ID.

} // namespace ssx::online::ssx3::game
