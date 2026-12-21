// Copied from SSX 3 (the decomp's src/object/floatingnode.cpp).
#include "common.h"
#include "outside.h"
#include "object/floatingnode.h"
#include "intersect/intersectinfo.h"
#include "eamath.h"
#include "world/chunkresolve.h"
#include "intersect/bxnash.h"
#include "util/objectinterface.h"
#include "wscript/wscriptargs.h"

namespace ssx::online::ssx3::game {

cFloatingNode::cFloatingNode(const int id, tInstanceRecord* instance, tMakeFloatingData* data)
    : cMoveNode(id, ATYPE_FLOATING, instance)
{
    ZSpring = data->LSpring;
    ZDamp = data->LDamp;
    ForceScale = data->ForceScale;
    ASpring = data->ASpring;
    ADamp = data->ADamp;
    TorqueScale = data->TorqueScale * 0.000001f;
    t4Vector offset = Instance->m_fmTransform.getOffset();
    OX = 0.0f;
    WX = 0.0f;
    TX = 0.0f;
    OY = 0.0f;
    WY = 0.0f;
    TY = 0.0f;
    Vel = 0.0f;
    Force = 0.0f;
    Info = 0;
    Zo = offset.z;
    Z = offset.z;
    initInfo();
    AnimMats = new t4Matrix[Instance->m_pModel->m_iNumMeshes];
    setRootTransformDirty();
    Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
}

cFloatingNode::~cFloatingNode()
{
    restoreOverlapSystem();
    delete AnimMats;
}

void cFloatingNode::initInfo()
{
    Info = new tFloatBoundBoxInfo;
    getBoundBoxInfo(Info->BoundBox, Info->Radius);
}

void cFloatingNode::purgeInfo()
{
    if (Info != 0) {
        delete Info;
        Info = 0;
    }
}

void cFloatingNode::updateOverlapSystem()
{
    if (Info != 0) {
        tBoundBox box;
        tBoundBox oldBox = Info->BoundBox;
        float radius = Info->Radius;
        t4Vector extent;
        extent.x = radius;
        extent.y = radius;
        extent.z = radius;
        extent.w = 0.0f;
        box.MinPoint = getRootTransform()->getOffset() - extent;
        box.MaxPoint = getRootTransform()->getOffset() + extent;
        Info->BoundBox = box;
        nash::Node* node = reinterpret_cast<nash::Node*>(Instance); // starts with the node's links
        cObjectInterface::getNash()->movenode(nash::instance, node, box, oldBox);
    } else {
        cMoveNode::updateOverlapSystem();
    }
}

void cFloatingNode::restoreOverlapSystem()
{
    if (Info != 0) {
        tBoundBox box;
        tBoundBox oldBox = Info->BoundBox;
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
        Info->BoundBox = box;
        nash::Node* node = reinterpret_cast<nash::Node*>(Instance); // starts with the node's links
        cObjectInterface::getNash()->movenode(nash::instance, node, box, oldBox);
        purgeInfo();
    } else {
        cMoveNode::restoreOverlapSystem();
    }
}

// As cInstanceNode::makeAnimMats, with the floating motion applied to the root.
void cFloatingNode::makeAnimMats(const t4Matrix* root, t4Matrix* mats)
{
    t4Matrix anim;
    t4Vector offset = root->getOffset();
    t3Vector pos(0.0f, 0.0f, Z - offset.z);
    t3Vector rot(OX, OY, 0.0f);
    anim.makeAnimMat(pos, rot);
    tModelRecord* model = Instance->m_pModel;
    tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    float s = Instance->m_fScale;
    t4Vector scale;
    scale.x = s;
    scale.y = s;
    scale.z = s;
    scale.w = 1.0f;
    for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_iParentID != -1) {
            mats[i] = animscalemult(mats[mesh->m_iParentID], *mesh->m_MeshMatrix.m_pMatrix, scale);
        } else {
            mats[i] = animscalemult(anim * *root, *mesh->m_MeshMatrix.m_pMatrix, scale);
        }
    }
    resetRootTransformDirty();
}

void cFloatingNode::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
    const t4Matrix* root = getRootTransform();
    t4Vector arm = info.Ipos - root->getOffset();
    t4Vector xAxis = *root * t4Vector::XAxis;
    t4Vector yAxis = *root * t4Vector::YAxis;
    Force += force * info.Inorm;
    t4Vector torque = force % arm;
    TX += torque * xAxis;
    TY += torque * yAxis;
}

void cFloatingNode::updateIntersectInfo(tIntersectInfo& info)
{
    cMoveNode::updateIntersectInfo(info);
    const t4Matrix* root = getRootTransform();
    t4Vector arm = info.Ipos - root->getOffset();
    t4Vector xAxis = *root * t4Vector::XAxis;
    t4Vector yAxis = *root * t4Vector::YAxis;
    t4Vector angVel = xAxis * WX + yAxis * WY;
    t4Vector velocity = t4Vector(0.0f, 0.0f, Vel, 0.0f) + arm % angVel;
    info.Ivel += velocity;
    info.Iangvel += angVel;
}

// One timer step of the float: the height bobs on a spring towards its rest height and the two tilts spring back
// to level, each pushed by the force and torque gathered since the last step; the tilts stay within 80 degrees.
bool cFloatingNode::updateNode()
{
    float dt = 1.0f / (float)cAppMan::TheAppMan->getTimerHz();
    float zAccel = -ZSpring * (Z - Zo) + ForceScale * Force + -ZDamp * Vel;
    Z += Vel * dt;
    Vel += zAccel * dt;
    float xAccel = -ASpring * OX + TorqueScale * TX + -ADamp * WX;
    OX += WX * dt;
    WX += xAccel * dt;
    float yAccel = -ASpring * OY + TorqueScale * TY + -ADamp * WY;
    OY += WY * dt;
    WY += yAccel * dt;
    OX = bracket(-1.3962635f, OX, 1.3962635f); // 80 degrees
    OY = bracket(-1.3962635f, OY, 1.3962635f);
    Force = 0.0f;
    TX = 0.0f;
    TY = 0.0f;
    setRootTransformDirty();
    return true;
}

// Whether the node has its bound-box info, then its state.

} // namespace ssx::online::ssx3::game
