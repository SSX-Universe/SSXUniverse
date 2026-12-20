// Copied from SSX 3 (the decomp's src/object/movenode.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "object/railmodifier.h"
#include "object/physicsmodifier.h"
#include "object/transformmodifier.h"
#include "object/effectmodifier.h"
#include "object/movenode.h"
#include "object/modifierblock.h"
#include "object/splinemodifier.h"
#include "object/magnetmodifier.h"
#include "object/parentmodifier.h"
#include "object/rollermodifier.h"
#include "outside.h"
#include "util/objectinterface.h"
#include "intersect/worldinttypes.h"
#include "object/instancenode.h"
#include "intersect/intersectinfo.h"
#include "ai/being.h"

namespace ssx::online::ssx3::game {

cMoveNode::cMoveNode(const int id, tObjNodeType type, tInstanceRecord* instance)
    : cInstanceNode(id, type, instance)
{
    ModifierBlock = 0;
    Debounce = 0;
    Fade = 1.0f;
    TransferHack = false;
    setRootTransformDirty();
}

cMoveNode::~cMoveNode()
{
    restoreOverlapSystem();
    delete ModifierBlock;
}

bool cMoveNode::shouldRebound()
{
    if (ModifierBlock) {
        cTransformModifier* transform = ModifierBlock->getTransformModifier();
        if (transform) {
            return transform->shouldRebound();
        }
    }
    return true;
}

void cMoveNode::addModifierBlock()
{
    ModifierBlock = new tModifierBlock;
}

// Swaps in a new root transform, with the overlap system taken down while it changes. The instance flag
// 0x20 is cleared and 0x40 set (their names aren't known yet).
void cMoveNode::addTransformModifier(cTransformModifier* modifier)
{
    restoreOverlapSystem();
    if (ModifierBlock == 0) {
        addModifierBlock();
    } else {
        ModifierBlock->remTransformModifier();
    }
    ModifierBlock->RootTransform = modifier;
    setupOverlapSystem();
    Instance->m_iFlags = (Instance->m_iFlags & ~0x20u) | 0x40;
}

// A node has at most one: an existing one is removed first.
void cMoveNode::addPhysicsModifier(cPhysicsModifier* modifier)
{
    if (ModifierBlock == 0) {
        addModifierBlock();
    } else {
        ModifierBlock->remPhysicsModifier();
    }
    ModifierBlock->Physics = modifier;
}

void cMoveNode::addEffectModifier(cEffectModifier* modifier)
{
    if (ModifierBlock == 0) {
        addModifierBlock();
    }
    ModifierBlock->Effect.add(modifier);
}

void cMoveNode::addRailModifier(cRailModifier* modifier)
{
    if (!ModifierBlock) {
        addModifierBlock();
    }
    ModifierBlock->Rail.add(modifier);
}

void cMoveNode::preUpdateModifierBlock()
{
    if (ModifierBlock) {
        ModifierBlock->preUpdate();
        if (ModifierBlock->isRootTransformDirty()) {
            Flags |= 1;
        }
    }
}

void cMoveNode::postUpdateModifierBlock()
{
    if (ModifierBlock != 0) {
        ModifierBlock->postUpdate();
    }
}

// The transform modifier takes the hit first and can reject the rider; the script then runs at most once
// per half second.
void cMoveNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being)
{
    if (ModifierBlock && ModifierBlock->getTransformModifier()) {
        ModifierBlock->getTransformModifier()->collide(collide, intersect);
        cTransformModifier* modifier = ModifierBlock->getTransformModifier();
        if (!modifier->runCollide(cObjectInterface::getAIIndex(being))) {
            return;
        }
    }
    if (Debounce <= 0) {
        Debounce = SSXApp->getTimerHz() / 2;
        runCollideScript(collide, intersect, being);
    }
}

// Debounce is kept in timer ticks.
void cMoveNode::setDebounce(float time)
{
    Debounce = static_cast<int>(SSXApp->TimerHz * time);
}

void cMoveNode::addFade(const tAddFadeData& data)
{
    Fade = data.Fade;
}

void cMoveNode::addDebounce(const tAddDebounceData& data)
{
    setDebounce(data.Time);
}

void cMoveNode::addPosition(const t4Vector& position)
{
    addTransformModifier(new cPositionModifier(position));
}

void cMoveNode::addPosition(const t4Matrix& transform)
{
    addTransformModifier(new cPositionModifier(transform));
}

void cMoveNode::addParent(tInstanceRecord* parent, int mesh, const t4Vector& offset)
{
    addTransformModifier(new cParentModifier(parent, mesh, offset));
}

void cMoveNode::addMagnet(const t4Matrix& transform, float radius, float strength)
{
    addTransformModifier(new cMagnetModifier(Instance, transform, radius, strength));
}

void cMoveNode::addSpline(const tAddSplineData& data)
{
    addTransformModifier(new cSplineModifier(data));
}

void cMoveNode::addBoost(const tAddBoostData& data)
{
    addPhysicsModifier(new cBoostModifier(data, Instance));
}

// tAddParticleData starts with the fields of tParticleData (PSP layouts), and the modifier takes it as one.
void cMoveNode::addParticle(tAddParticleData* data)
{
    tParticleData particle;
    MEM_copy(&particle, data, sizeof(particle));
    addEffectModifier(new cParticleModifier(particle, Instance));
    delete data;
}

// The data is freed here when the model has no such mesh; otherwise the modifier takes it over.
void cMoveNode::addDynamicParticle(tParticleData* data, int mesh, const t4Vector& offset)
{
    if (mesh < 0 || mesh >= Instance->m_pModel->m_iNumMeshes) {
        delete data;
        return;
    }
    addEffectModifier(new cDynamicParticleModifier(*data, Instance, mesh, offset));
    delete data;
}

void cMoveNode::addRoller(const tAddRollerData& data, const tIntersectInfo* intersect, const tCollideInfo* collide)
{
    addTransformModifier(new cRollerModifier(data, intersect, collide));
}

// A rail already attached from the same spline isn't added again.
void cMoveNode::addRail(const tAddRailData& data)
{
    if (ModifierBlock && ModifierBlock->findRail(data.SplineId))
    {
        return;
    }
    addRailModifier(new cRailModifier(data, Instance));
}

void cMoveNode::addHalo(const tAddHaloData& data)
{
    addEffectModifier(new cHaloModifier(data, Instance));
}

// Takes over from the instance's old node. Unless that node never moved the instance, its current transform
// is kept as a fixed position. Deleting the old node must not change the instance's flags.
void cMoveNode::transferFromOld(cInstanceNode* oldNode)
{
    if (oldNode) {
        if (oldNode->isMoveNode()) {
            transferEffectModifier(static_cast<cMoveNode*>(oldNode));
        }
        const t4Matrix* root = oldNode->getRootTransform();
        if (root == &Instance->m_fmTransform) {
            delete oldNode;
            return;
        }
        t4Matrix transform;
        transform = *root;
        int flags = Instance->m_iFlags;
        delete oldNode;
        Instance->m_iFlags = flags;
        addPosition(transform);
        TransferHack = true;
        updateOverlapSystem();
    }
}

// Moves the other node's effect modifiers to this node.
void cMoveNode::transferEffectModifier(cMoveNode* node)
{
    if (node->ModifierBlock) {
        if (!ModifierBlock) {
            addModifierBlock();
        }
        ModifierBlock->transferEffectModifier(node->ModifierBlock->Effect);
    }
}

// The transform modifier's root transform if there is one, else the instance's own.
const t4Matrix* cMoveNode::getRootTransform()
{
    cTransformModifier* modifier = getTransformModifier();
    if (modifier) {
        return modifier->getRootTransform();
    }
    return &Instance->m_fmTransform;
}

// The transform modifier's matrices if it has any for this instance, else the node's own.
const t4Matrix* cMoveNode::getInstAnimMats(tInstanceRecord* instance)
{
    cTransformModifier* modifier = getTransformModifier();
    if (modifier)
    {
        const t4Matrix* mats = modifier->getAnimMats(instance);
        if (mats)
        {
            return mats;
        }
    }
    return getAnimMats();
}

// The transform modifier's transform for this instance, or its own root transform; else the instance's own.
const t4Matrix* cMoveNode::getRootTransform(tInstanceRecord* instance)
{
    cTransformModifier* modifier = getTransformModifier();
    if (modifier) {
        const t4Matrix* transform = modifier->getRootTransform(instance);
        if (transform) {
            return transform;
        }
        return modifier->getRootTransform();
    }
    return &Instance->m_fmTransform;
}

void cMoveNode::update()
{
    if (Debounce > 0) {
        Debounce--;
    }
    preUpdateModifierBlock();
    if (updateNode()) {
        postUpdateModifierBlock();
        if (ModifierBlock && ModifierBlock->isComplete()) {
            ModifierBlock->clearComplete();
            expire(true);
        }
    }
}

// Gives the modifier block the instance's bound box and radius, if it has a transform modifier.
void cMoveNode::setupOverlapSystem()
{
    if (getTransformModifier()) {
        tBoundBox box;
        float radius;
        getBoundBoxInfo(box, radius);
        ModifierBlock->setBoundBox(box);
        ModifierBlock->setRadius(radius);
    }
}

// With a transform modifier, gives the modifier block the instance's own bounding box again and moves the
// instance to match in the collision octree.
void cMoveNode::restoreOverlapSystem()
{
    if (getTransformModifier()) {
        tBoundBox box;
        t4Vector point;
        point.x = Instance->m_fvMin.x;
        point.y = Instance->m_fvMin.y;
        point.z = Instance->m_fvMin.z;
        point.w = 1.0f;
        box.MinPoint = point;
        point.x = Instance->m_fvMax.x;
        point.y = Instance->m_fvMax.y;
        point.z = Instance->m_fvMax.z;
        box.MaxPoint = point;
        ModifierBlock->setBoundBox(box);
        // ONLINE: ../../things.cpp tells the course where it is now.
    }
}

// With a transform modifier, fits the modifier block's bound box around the node's position, moves the
// instance to match in the collision octree and lets the modifier update.
void cMoveNode::updateOverlapSystem()
{
    cTransformModifier* transform = getTransformModifier();
    if (transform) {
        tBoundBox box;
        float radius = ModifierBlock->getRadius();
        t4Vector extent;
        extent.x = radius;
        extent.y = radius;
        extent.z = radius;
        extent.w = 0.0f;
        box.MinPoint = getRootTransform()->getOffset() - extent;
        box.MaxPoint = getRootTransform()->getOffset() + extent;
        ModifierBlock->setBoundBox(box);
        // ONLINE: ../../things.cpp tells the course where it is now.
        transform->updateOverlapSystem();
    }
}

bool cMoveNode::hasBoundBox()
{
    if (ModifierBlock != 0) {
        return ModifierBlock->getBoundBox() != 0;
    }
    return false;
}

const tBoundBox* cMoveNode::getBoundBox() const
{
    if (ModifierBlock != 0) {
        return ModifierBlock->getBoundBox();
    }
    return 0;
}

bool cMoveNode::hasIntersect() const
{
    if (ModifierBlock) {
        cTransformModifier* transform = ModifierBlock->getTransformModifier();
        if (transform) {
            return transform->hasIntersect();
        }
    }
    return false;
}

int cMoveNode::intersect(cWorldIntersectType& type, tIntersectInfo* info, int mesh, int flags)
{
    if (ModifierBlock) {
        cTransformModifier* transform = ModifierBlock->getTransformModifier();
        if (transform) {
            return transform->intersect(type, info, mesh, flags);
        }
    }
    return 0;
}

void cMoveNode::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
    if (ModifierBlock != 0) {
        ModifierBlock->applyForce(info, force);
    }
}

void cMoveNode::updateIntersectInfo(tIntersectInfo& info)
{
    if (ModifierBlock) {
        ModifierBlock->updateIntersectInfo(info);
    }
}

// Passes the signal on to the modifiers (the PSP build also calls cInstanceNode::signal).
void cMoveNode::signal(int signal, float value)
{
    if (ModifierBlock != 0) {
        ModifierBlock->signal(signal, value);
    }
}

cObjectNode::cObjectNode(const int id, tInstanceRecord* instance, int solid, bool forceVisible)
    : cMoveNode(id, ATYPE_OBJECT, instance)
{
    // forceVisible, or both low flags set, makes the instance visible (flag 4 instead of 2).
    if (forceVisible || (Instance->m_iFlags & 3) == 3) {
        Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
    }
    if (solid) {
        Instance->m_iFlags = (Instance->m_iFlags & ~0x40u) | 0x20;
    }
}

cPositionModifier::cPositionModifier(const t4Vector& position)
{
    Offset = position;
    Transform.setIdentity();
    // t4mat::setOffset in the PSP build: the translation row. As a t4Matrix method it stops matching.
    Transform.Rows.Offset = Offset;
    RootTransformDirty = true;
}

cPositionModifier::cPositionModifier(const t4Matrix& transform)
{
    t4Vector offset = static_cast<const t4Vector&>(transform.Rows.Offset);
    Offset = offset;
    Transform = transform;
    RootTransformDirty = true;
}

// The transform's translation follows Offset.
void cPositionModifier::updateRootTransform()
{
    Transform.setOffset(Offset);
    RootTransformDirty = false;
}

// ONLINE
bool cMoveNode::pose(t4Matrix* mats, float& fade)
{
    if (TransferHack) {
        return false;
    }
    cInstanceNode::pose(mats, fade);
    fade = Fade;
    return true;
}

} // namespace ssx::online::ssx3::game
