// Copied from SSX 3 (the decomp's src/object/movenode.cpp).
#include "common.h"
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
#include "intersect/bxnash.h"
#include "render/graphicsman.h"
#include "world/worldcache.h"
#include "object/avasplinemodifier.h"
#include "visualfx/avalanche.h"
#include "intersect/worldinttypes.h"
#include "object/instancenode.h"
#include "intersect/intersectinfo.h"
#include "port/between_steps.h" // ONLINE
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
void cMoveNode::addUVScrollModifier(cUVScrollModifier* modifier)
{
    if (ModifierBlock == 0) {
        addModifierBlock();
    } else {
        ModifierBlock->remUVScrollModifier();
    }
    ModifierBlock->UVScroll = modifier;
}

// A node has at most one: an existing one is removed first.
void cMoveNode::addTexFlipModifier(cTexFlipModifier* modifier)
{
    if (ModifierBlock == 0) {
        addModifierBlock();
    } else {
        ModifierBlock->remTexFlipModifier();
    }
    ModifierBlock->TexFlip = modifier;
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
void cMoveNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being)
{
    // ONLINE: a magnet would take the thing away for who else has yet to have it (howTaken). Computer riders never get those.
    if (const cWScriptMan::tTaken taken = cWScriptMan::TheWScriptMan->howTaken(Instance, being); taken != cWScriptMan::kTaken_Whole) {
        if (taken == cWScriptMan::kTaken_OnlyGives && (being->isHuman() || !getTransformModifier())) {
            runCollideScript(collide, intersect, being);
        }
        return;
    }
    if (ModifierBlock && ModifierBlock->getTransformModifier()) {
        ModifierBlock->getTransformModifier()->collide(collide, intersect);
        cTransformModifier* modifier = ModifierBlock->getTransformModifier();
        if (!modifier->runCollide(cObjectInterface::getAIIndex(being))) {
            return;
        }
    }
    if (Debounce <= 0) {
        Debounce = cAppMan::getAppMan()->getTimerHz() / 2;
        runCollideScript(collide, intersect, being);
    }
}

// Debounce is kept in timer ticks.
void cMoveNode::setDebounce(float time)
{
    Debounce = static_cast<int>(cAppMan::TheAppMan->TimerHz * time);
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

// No spline modifier is added while cAvalanche::m_badCookie is set. The argument is unused.
void cMoveNode::addAvaSpline(tInstanceRecord* instance)
{
    if (!cAvalanche::m_badCookie) {
        addTransformModifier(new cAvaSplineModifier(Instance));
    }
}

void cMoveNode::addSpline(const tAddSplineData& data)
{
    addTransformModifier(new cSplineModifier(data));
}

void cMoveNode::addSpline(const tAddMultiSplineData& data)
{
    addTransformModifier(new cMultiSplineModifier(data, Instance));
}

void cMoveNode::addUVScroll(const tAddUVScrollData& data)
{
    addUVScrollModifier(new cUVScrollModifier(data));
}

void cMoveNode::addTexFlip(const tAddTexFlipData& data)
{
    addTexFlipModifier(new cTexFlipModifier(data, Instance));
}

void cMoveNode::addBoost(const tAddBoostData& data)
{
    addPhysicsModifier(new cBoostModifier(data, Instance));
}

// tAddParticleData starts with the fields of tParticleData (PSP layouts), and the modifier takes it as one.
void cMoveNode::addParticle(tAddParticleData* data)
{
    addEffectModifier(new cParticleModifier(reinterpret_cast<tParticleData*>(data), Instance));
}

// The data is freed here when the model has no such mesh; otherwise the modifier takes it over.
void cMoveNode::addDynamicParticle(tParticleData* data, int mesh, const t4Vector& offset)
{
    if (mesh < 0 || mesh >= Instance->m_pModel->m_iNumMeshes) {
        delete data;
        return;
    }
    addEffectModifier(new cDynamicParticleModifier(data, Instance, mesh, offset));
}

void cMoveNode::addRoller(const tAddRollerData& data, const tIntersectInfo* intersect, const tCollideInfo* collide)
{
    if (!intersect || !collide || !intersect->SphTree || !intersect->SphTree->treeInfo) return; // ONLINE: what has no balls can't roll, and nothing says that a course's data is right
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
    // Once nothing focuses on it, the node goes unless its script keeps it.
    if (hasFocusCount() && getFocusCount() <= 0 && !runOnLoseFocusScript()) {
        loseFocus();
        return;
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

// Runs the modifiers, then draws the model unless it is hidden, off screen or occluded (PSP statement order; the
// PSP build's collision-volume display is left out of the PS2 build).
void cMoveNode::render()
{
    if (!cWorld::getTheWorld()->isValid(Instance)) {
        return;
    }
    int flags = 0;
    cGraphicsMan* graphics = GrMan;
    if (ModifierBlock) {
        ModifierBlock->render();
        if (ModifierBlock->getTransformModifier() && ModifierBlock->getTransformModifier()->getTransformType() == 7) {
            flags |= 0x2000;
        }
    }
    if (!(Instance->m_iFlags & 4)) {
        return;
    }
    if (TransferHack) {
        return;
    }
    bool hasBox = hasBoundBox();
    int clip;
    if (hasBox) {
        const tBoundBox* box = getBoundBox();
        clip = graphics->ClipBoundBox(box->MinPoint, box->MaxPoint, graphics->GetNetMatrix());
    } else {
        clip = graphics->ClipBoundBox(t4Vector(Instance->m_fvMin, 1.0f), t4Vector(Instance->m_fvMax, 1.0f),
                                      graphics->GetNetMatrix());
    }
    if (clip == 1) {
        return;
    }
    flags |= 0x400;
    if (clip) {
        flags |= 0x20;
    }
    if (!hasBox && cObjectInterface::isSphereOccluded(Instance->m_fvBSphere)) {
        return;
    }
    const t4Matrix* textureMat = 0;
    const t4Matrix* animMats;
    const t4Matrix* root;
    if (hasAnimMats()) {
        animMats = getAnimMats();
        root = &t4Matrix::Identity;
    } else {
        animMats = 0;
        root = getRootTransform();
    }
    t4Matrix mat;
    if (hasTextureMat()) {
        textureMat = getTextureMat(mat);
        flags |= 2;
    }
    const tMaterialBlockRecord* materials = hasMaterialBlock()
        ? getMaterialBlock()
        : ps2_ptr_cast<const tMaterialBlockRecord*>(Instance->m_MaterialBlock);
    // ONLINE: where it is in this picture.
    if (animMats) animMats = port::between_steps(this, animMats, Instance->m_pModel ? Instance->m_pModel->m_iNumMeshes : 0);
    else root = port::between_steps(this, root, 1);
    graphics->RenderModel(Instance, materials, *root, Fade, animMats, textureMat, flags);
}

// Draws the instance's model with the given animation matrices, using the modifiers' material block and
// texture matrix when there are any (draw flag 2 for the matrix).
void cMoveNode::renderModel(const t4Matrix* animMats, int flags)
{
    if (!cWorld::getTheWorld()->isValid(Instance)) {
        return;
    }
    const t4Matrix* textureMat = 0;
    cGraphicsMan* graphics = GrMan;
    t4Matrix mat;
    if (hasTextureMat()) {
        textureMat = getTextureMat(mat);
        flags |= 2;
    }
    const tMaterialBlockRecord* materials = hasMaterialBlock()
        ? getMaterialBlock()
        : ps2_ptr_cast<const tMaterialBlockRecord*>(Instance->m_MaterialBlock);
    animMats = port::between_steps(this, animMats, Instance->m_pModel ? Instance->m_pModel->m_iNumMeshes : 0); // ONLINE
    graphics->RenderModel(Instance, materials, t4Matrix::Identity, Fade, animMats, textureMat, flags);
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
        tBoundBox oldBox = *ModifierBlock->getBoundBox();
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
        nash::Node* node = reinterpret_cast<nash::Node*>(Instance); // starts with the node's links
        cObjectInterface::getNash()->movenode(nash::instance, node, box, oldBox);
    }
}

// With a transform modifier, fits the modifier block's bound box around the node's position, moves the
// instance to match in the collision octree and lets the modifier update.
void cMoveNode::updateOverlapSystem()
{
    cTransformModifier* transform = getTransformModifier();
    if (transform) {
        tBoundBox box;
        tBoundBox oldBox = *ModifierBlock->getBoundBox();
        float radius = ModifierBlock->getRadius();
        t4Vector extent;
        extent.x = radius;
        extent.y = radius;
        extent.z = radius;
        extent.w = 0.0f;
        box.MinPoint = getRootTransform()->getOffset() - extent;
        box.MaxPoint = getRootTransform()->getOffset() + extent;
        ModifierBlock->setBoundBox(box);
        nash::Node* node = reinterpret_cast<nash::Node*>(Instance); // starts with the node's links
        cObjectInterface::getNash()->movenode(nash::instance, node, box, oldBox);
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

// Whether the node is moved by a multi-spline modifier, which keeps a focus count.
bool cMoveNode::hasFocusCount() const
{
    if (ModifierBlock && ModifierBlock->getTransformModifier()
        && ModifierBlock->getTransformModifier()->getTransformType() == 2) {
        return true;
    }
    return false;
}

// Only a node moved along several splines counts focus.
int cMoveNode::incFocusCount(tInstanceRecord* instance)
{
    if (ModifierBlock) {
        cTransformModifier* transform = ModifierBlock->getTransformModifier();
        if (transform && transform->getTransformType() == 2) { // a multi-spline modifier
            return static_cast<cMultiSplineModifier*>(ModifierBlock->getTransformModifier())->incFocusCount(instance);
        }
    }
    return 0;
}

// The new count of a multi-spline modifier, or 0 for any other node.
int cMoveNode::decFocusCount(tInstanceRecord* instance)
{
    if (ModifierBlock) {
        cTransformModifier* transform = ModifierBlock->getTransformModifier();
        if (transform && transform->getTransformType() == 2) { // a multi-spline modifier
            return static_cast<cMultiSplineModifier*>(ModifierBlock->getTransformModifier())->decFocusCount(instance);
        }
    }
    return 0;
}

// The focus count of a multi-spline modifier, or 0 for any other node.
int cMoveNode::getFocusCount() const
{
    if (ModifierBlock && ModifierBlock->getTransformModifier()
        && ModifierBlock->getTransformModifier()->getTransformType() == 2) {
        return static_cast<cMultiSplineModifier*>(ModifierBlock->getTransformModifier())->getFocusCount();
    }
    return 0;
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

// Only the state is saved: the matrix starts from the identity and is rebuilt.
// The transform's translation follows Offset.
void cPositionModifier::updateRootTransform()
{
    Transform.setOffset(Offset);
    RootTransformDirty = false;
}

} // namespace ssx::online::ssx3::game
