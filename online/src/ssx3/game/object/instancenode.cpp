// Copied from SSX 3 (the decomp's src/object/instancenode.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "eamath.h"
#include "outside.h"
#include "object/instancenode.h"
#include "wscript/wscriptargs.h"
#include "util/objectinterface.h"

namespace ssx::online::ssx3::game {

cInstanceNode::cInstanceNode(const int id, tObjNodeType type, tInstanceRecord* instance)
    : cSortObjNode(id, type)
{
    Instance = instance;
    setActiveNode(instance);
    // Instances with flag 0x100, and dead or hidden ones, don't go into a focus box.
    if (!(instance->m_iFlags & 0x100)) {
        if (type != ATYPE_DEAD && type != ATYPE_HIDE && type != ATYPE_DEADFADE) {
            cObjectInterface::addToFocusBox(instance);
        }
    }
}

// Detaches the instance, then puts back the flags its upper half saved.
cInstanceNode::~cInstanceNode()
{
    clearActiveNode(Instance);
    Instance->m_iFlags &= 0xFFFF0300;
    Instance->m_iFlags |= Instance->m_iFlags >> 16;
    Instance->m_iFlags |= 2;
}

void cInstanceNode::setActiveNode(tInstanceRecord* instance)
{
    instance->m_pActiveNode = this;
}

// Detaches the instance from this node if this is the node driving it.
void cInstanceNode::clearActiveNode(tInstanceRecord* instance)
{
    if (instance != 0 && instance->m_pActiveNode == this) {
        instance->m_pActiveNode = 0;
    }
}

void cInstanceNode::runInitScript()
{
    cObjectInterface::runInitScript(Instance);
}

bool cInstanceNode::runExpireScript()
{
    return cObjectInterface::runExpireScript(Instance);
}

bool cInstanceNode::runOnLoseFocusScript()
{
    return cObjectInterface::runOnLoseFocusScript(Instance);
}

// Unless the expire script takes over, restores the instance flags from their upper half, marks the
// instance expired and deletes the node.
void cInstanceNode::expire(const bool runScript)
{
    if (runScript && runExpireScript()) {
        return;
    }
    Instance->m_iFlags &= 0xFFFF0300;
    Instance->m_iFlags |= Instance->m_iFlags >> 16;
    Instance->m_iFlags |= 2;
    delete this;
}

// Clears the low half of the instance flags, ORs the high half into it, sets bit 1 and deletes this node.
void cInstanceNode::loseFocus()
{
    Instance->m_iFlags &= 0xFFFF0000;
    Instance->m_iFlags |= Instance->m_iFlags >> 16;
    Instance->m_iFlags |= 2;
    delete this;
}

void cInstanceNode::runCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being)
{
    cObjectInterface::runCollideScript(collide, intersect, being);
}

void cInstanceNode::makeThisDead()
{
    tInstanceRecord* instance = Instance;
    delete this;
    new cDeadNode(instance);
}

// PSP overload of animscalemult: scales parent's translation and multiplies child * scaled.
static inline t4Matrix animscalemult(const t4Matrix& child, const t4Vector& scale, const t4Matrix& parent)
{
    t4Matrix scaled;
    scaled.setXAxis(parent.getXAxis());
    scaled.setYAxis(parent.getYAxis());
    scaled.setZAxis(parent.getZAxis());
    t4Vector scaledOffset;
    t4Vector offset = parent.getOffset();
    scaledOffset.x = offset.x * scale.x;
    scaledOffset.y = offset.y * scale.y;
    scaledOffset.z = offset.z * scale.z;
    scaledOffset.w = offset.w * scale.w;
    scaled.setOffset(scaledOffset);
    return child * scaled;
}

// The world matrix of one mesh of an instance (or of the instance itself for mesh -1): an active node's own
// animation matrix when it has one, otherwise the mesh's matrix and its parents' under the root transform, with
// the translations scaled by the instance's scale.
void cInstanceNode::buildMeshMat(const tInstanceRecord* instance, int mesh, t4Matrix& transform)
{
    const t4Matrix* root = &instance->m_fmTransform;
    tModelRecord* model = instance->m_pModel;
    if (instance->m_pActiveNode) {
        if (mesh != -1 && instance->m_pActiveNode->hasAnimMats()) {
            transform = *instance->m_pActiveNode->getAnimMat(mesh);
            return;
        }
        root = instance->m_pActiveNode->getRootTransform();
    }
    tMeshHeirarchyRecord* meshes = (model->m_MeshHeirarchy);
    if (mesh >= 0) {
        float s = instance->m_fScale;
        t4Vector scale;
        scale.x = s;
        scale.y = s;
        scale.z = s;
        scale.w = 1.0f;
        transform = *meshes[mesh].m_MeshMatrix.m_pMatrix;
        {
            t4Vector scaledOffset;
            t4Vector offset = transform.getOffset();
            scaledOffset.x = offset.x * scale.x;
            scaledOffset.y = offset.y * scale.y;
            scaledOffset.z = offset.z * scale.z;
            scaledOffset.w = offset.w * scale.w;
            transform.setOffset(scaledOffset);
        }
        for (mesh = meshes[mesh].m_iParentID; mesh != -1; mesh = meshes[mesh].m_iParentID) {
            transform = animscalemult(transform, scale, *meshes[mesh].m_MeshMatrix.m_pMatrix);
        }
        transform = transform * *root;
    } else {
        transform = *root;
    }
}

// Builds every mesh's matrix: its parent mesh's (or root, for the top meshes) times its own, with the
// translation scaled by the instance's scale. Parents come before their children.
void cInstanceNode::makeAnimMats(const t4Matrix* root, t4Matrix* mats)
{
    tModelRecord* model = Instance->m_pModel;
    float s = Instance->m_fScale;
    tMeshHeirarchyRecord* mesh = (model->m_MeshHeirarchy);
    t4Vector scale;
    scale.x = s;
    scale.y = s;
    scale.z = s;
    scale.w = 1.0f;
    for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_iParentID != -1) {
            mats[i] = animscalemult(mats[mesh->m_iParentID], *mesh->m_MeshMatrix.m_pMatrix, scale);
        } else {
            mats[i] = animscalemult(*root, *mesh->m_MeshMatrix.m_pMatrix, scale);
        }
    }
}

// Gives the instance's bounding box, and the distance from its position to the furthest corner of that box.
void cInstanceNode::getBoundBoxInfo(tBoundBox& box, float& radius) const
{
    {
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
    }
    float maxDistSq = 0.0f;
    const t4Vector& min = box.MinPoint;
    const t4Vector& max = box.MaxPoint;
    const t4Vector& position = Instance->m_fmTransform.getOffset();
    for (int i = 0; i < 8; i++) {
        float x = (i & 1) ? min.x : max.x;
        float y = (i & 2) ? min.y : max.y;
        float z = (i & 4) ? min.z : max.z;
        t4Vector corner;
        corner.x = x;
        corner.y = y;
        corner.z = z;
        corner.w = 1.0f;
        t4Vector offset = corner - position;
        float distSq = offset * offset;
        if (maxDistSq < distSq) {
            maxDistSq = distSq;
        }
    }
    radius = EA::Math::fSqrt(maxDistSq);
}

// Whether any mesh of the instance's model is animated.
bool cInstanceNode::hasAnimationChannels(const tInstanceRecord* instance)
{
    tModelRecord* model = instance->m_pModel;
    tMeshHeirarchyRecord* mesh = (model->m_MeshHeirarchy);
    for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_MeshAnim.m_pAnim) {
            return true;
        }
    }
    return false;
}

cDeadNode::cDeadNode(tInstanceRecord* instance) : cInstanceNode(8, ATYPE_DEAD, instance)
{
    Instance->m_iFlags &= ~0x60u;
    Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
}

// Takes over a dying instance: keeps the old node's mesh matrices (or builds them from the instance's model) so
// the instance can fade and sink from where it was, then deletes the old node.
cDeadFadeNode::cDeadFadeNode(const int id, tInstanceRecord* instance, tMakeDeadFadeData* data, cInstanceNode* oldNode)
    : cInstanceNode(id, ATYPE_DEADFADE, instance)
{
    Data = *reinterpret_cast<tMakeDeadData*>(data); // the first 0xC bytes of the fade data
    FadeRate = cObjectInterface::getUpdateTime() / data->FadeTime;
    DistRate = data->ZVel * cObjectInterface::getUpdateTime();
    Fade = 1.0f;
    Dist = 0.0f;
    tModelRecord* model = Instance->m_pModel;
    AnimMats = new t4Matrix[model->m_iNumMeshes];
    if (oldNode && oldNode->hasAnimMats()) {
        MEM_copy(AnimMats, oldNode->getAnimMats(), model->m_iNumMeshes * sizeof(t4Matrix));
    } else {
        const t4Matrix* root = &Instance->m_fmTransform;
        if (oldNode) {
            root = oldNode->getRootTransform();
        }
        float s = Instance->m_fScale;
        tMeshHeirarchyRecord* mesh = (model->m_MeshHeirarchy);
        t4Vector scale;
        scale.x = s;
        scale.y = s;
        scale.z = s;
        scale.w = 1.0f;
        for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
            if (mesh->m_iParentID != -1) {
                AnimMats[i] = animscalemult(AnimMats[mesh->m_iParentID], *mesh->m_MeshMatrix.m_pMatrix, scale);
            } else {
                AnimMats[i] = animscalemult(*root, *mesh->m_MeshMatrix.m_pMatrix, scale);
            }
        }
    }
    if (oldNode) {
        delete oldNode;
    }
    Instance->m_iFlags &= ~0x60u;
    Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
}

cDeadFadeNode::~cDeadFadeNode()
{
    if (AnimMats) {
        delete[] AnimMats;
    }
}

// Drifts while fading; once faded out, the instance is made dead.
void cDeadFadeNode::update()
{
    Dist += DistRate;
    if (0.0f < Fade) {
        Fade -= FadeRate;
    } else {
        cObjectInterface::makeDead(Instance, &Data);
    }
}

void cDeadFadeNode::loseFocus()
{
    cObjectInterface::makeDead(Instance, &Data);
}

cHideNode::cHideNode(tInstanceRecord* instance) : cInstanceNode(1, ATYPE_HIDE, instance)
{
    Instance->m_iFlags &= ~0x60u;
    Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
}

cRestoreNode::cRestoreNode(tInstanceRecord* instance) : cInstanceNode(1, ATYPE_RESTORE, instance)
{
    Instance->m_iFlags &= ~0x60u;
    Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
}

// ONLINE
bool cInstanceNode::pose(t4Matrix* mats, float& fade)
{
    fade = 1.0f;
    if (hasAnimMats()) {
        MEM_copy(mats, getAnimMats(), Instance->m_pModel->m_iNumMeshes * sizeof(t4Matrix));
    } else {
        makeAnimMats(getRootTransform(), mats);
    }
    return true;
}

bool cDeadFadeNode::pose(t4Matrix* mats, float& fade)
{
    fade = Fade;
    MEM_copy(mats, AnimMats, Instance->m_pModel->m_iNumMeshes * sizeof(t4Matrix));
    for (int i = 0; i < Instance->m_pModel->m_iNumMeshes; i++) {
        mats[i].setOffset(mats[i].getOffset() - t4Vector(0.0f, 0.0f, Dist, 0.0f));
    }
    return Fade > 0.0f;
}

} // namespace ssx::online::ssx3::game
