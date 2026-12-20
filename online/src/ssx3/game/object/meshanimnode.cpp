// Copied from SSX 3 (the decomp's src/object/meshanimnode.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "object/meshanimnode.h"
#include "object/instancenode.h"
#include "eamath.h"
#include "animation/animmodel.h"
#include "outside.h"
#include "bx/bxutil.h"
#include "wscript/wscriptargs.h"
#include "util/objectinterface.h"
#include "intersect/intersectinfo.h"

namespace ssx::online::ssx3::game {

// Sets up the flying pieces of an instance: each mesh starts at its place in the world (under the parent node,
// or under the root instance data names) and gets its pose, then init picks the spins and velocities.
cMeshAnimNode::cMeshAnimNode(const int id, tInstanceRecord* instance, tMakeMeshAnimData* data,
                             const tCollideInfo* collide, cInstanceNode* parent)
    : cInstanceNode(id, ATYPE_MESHANIM, instance)
{
    Type = data->Type;
    Life = data->Life;
    FadeTime = data->FadeTime;
    Drag = data->Drag;
    AngVel = deg2rad(data->AngVel) * cObjectInterface::getUpdateTime();

    tModelRecord* model = Instance->m_pModel;
    std::vector<t4Matrix> local(model->m_iNumMeshes);
    Qrot.resize(model->m_iNumMeshes);
    Pos.resize(model->m_iNumMeshes);
    Vel.resize(model->m_iNumMeshes);
    Axis.resize(model->m_iNumMeshes);
    Angle.resize(model->m_iNumMeshes);
    const t4Matrix* rootMat = &Instance->m_fmTransform;
    const t4Matrix* mats = local.data();
    cInstanceNode* root = parent;
    if (data->RootInstId != tResourceID::Invalid()) {
        tInstanceRecord* rootInst = cObjectInterface::getWorld()->getInstanceResource(data->RootInstId);
        if (rootInst && rootInst->m_pActiveNode) {
            root = rootInst->m_pActiveNode;
        }
    }
    if (root) {
        rootMat = root->getRootTransform();
        // ONLINE: scripts name any mesh, and the other thing can have fewer of them.
        int rootMeshes = root->Instance->m_pModel->m_iNumMeshes;
        if (root->hasAnimMats() && (data->RootMesh == -1 ? rootMeshes >= model->m_iNumMeshes : data->RootMesh >= 0 && data->RootMesh < rootMeshes)) {
            mats = root->getAnimMats();
            if (data->RootMesh != -1) {
                rootMat = &mats[data->RootMesh];
                mats = local.data();
            }
        }
    }
    if (mats == local.data()) {
        tMeshHeirarchyRecord* mesh = (model->m_MeshHeirarchy);
        t4Vector scale(Instance->m_fScale, Instance->m_fScale, Instance->m_fScale, 1.0f);
        for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
            if (mesh->m_iParentID != -1) {
                local[i] = animscalemult(local[mesh->m_iParentID], *mesh->m_MeshMatrix.m_pMatrix, scale);
            } else {
                local[i] = animscalemult(*rootMat, *mesh->m_MeshMatrix.m_pMatrix, scale);
            }
        }
    }
    for (int i = 0; i < model->m_iNumMeshes; i++) {
        tPose pose(mats[i]);
        Qrot[i] = *reinterpret_cast<tQuaternion*>(&pose.Q);
        Pos[i] = pose.P;
    }
    if (parent) {
        delete parent;
    }
    Disperse = t4Vector(data->DisperseX, data->DisperseY, data->DisperseZ, 0.0f);
    InitVel = t4Vector(data->VelX, data->VelY, data->VelZ, 0.0f);
    if (collide) {
        InitVel += collide->Direct * fabsf(collide->Vel) * data->VelScale;
    }
    Instance->m_iFlags = (Instance->m_iFlags & ~2U) | 4;
    Instance->m_iFlags &= ~0x60U;
    init();
}

cMeshAnimNode::~cMeshAnimNode()
{
}

// Gives each mesh a random spin (rate and unit axis) and a velocity: the initial velocity per tick plus a random
// spread of up to Disperse per second (x and y in either direction).
void cMeshAnimNode::init()
{
    tModelRecord* model = Instance->m_pModel;
    for (int i = 0; i < model->m_iNumMeshes; i++) {
        Angle[i] = AngVel * worldFrand(0.5f, 1.0f);
        Axis[i] = t4Vector(worldFrand(-1.0f, 1.0f), worldFrand(-1.0f, 1.0f), worldFrand(-1.0f, 1.0f), 0.0f);
        Axis[i] = !Axis[i];
    }
    for (int j = 0; j < model->m_iNumMeshes; j++) {
        float vx = worldFrandScaled(Disperse.x) * (1.0f / (float)SSXApp->TimerHz);
        if (worldRand() & 1) {
            vx = -vx;
        }
        float vy = worldFrandScaled(Disperse.y) * (1.0f / (float)SSXApp->TimerHz);
        if (worldRand() & 1) {
            vy = -vy;
        }
        float vz = worldFrandScaled(Disperse.z) * (1.0f / (float)SSXApp->TimerHz);
        Vel[j] = InitVel * TICK_DT;
        Vel[j] += t4Vector(vx, vy, vz, 0.0f);
    }
}

// Counts the life down (expiring at zero), then spins each mesh about its axis and lets it fall.
void cMeshAnimNode::update()
{
    if (Life > 0.0f) {
        Life -= TICK_DT;
        if (Life <= 0.0f) {
            expire(true);
            return;
        }
    }
    if (Life > 0.0f) {
        tModelRecord* model = Instance->m_pModel;
        for (int i = 0; i < model->m_iNumMeshes; i++) {
            float sinHalf;
            float cosHalf;
            EA::Math::fSinCos(Angle[i] * 0.5f, sinHalf, cosHalf);
            tquat& rotation = Qrot[i];
            rotation = rotation * tQuaternion(cosHalf, sinHalf * Axis[i].x, sinHalf * Axis[i].y, sinHalf * Axis[i].z);
            rotation.normalize();
        }
        for (int i = 0; i < model->m_iNumMeshes; i++) {
            Pos[i] += Vel[i];
            // PORT: Vel is a distance per update, so a faster rate scales the gravity added to it twice.
            Vel[i] += t4Vector(0.0f, 0.0f, tickStep(Drag * -980.0f * TICK_DT), 0.0f);
        }
    }
}

void cMeshAnimNode::expire(const bool runScript)
{
    if (runScript && runExpireScript()) {
        return;
    }
    if (Type == 0) {
        makeThisDead();
    }
    if (Type == 2) {
        delete this;
    }
}

// A node of type 0 just dies; the others give the instance its saved flags back and delete the node.
void cMeshAnimNode::loseFocus()
{
    if (Type) {
        Instance->m_iFlags &= 0xFFFF0300;
        Instance->m_iFlags |= Instance->m_iFlags >> 16;
        Instance->m_iFlags |= 2;
        delete this;
    } else {
        makeThisDead();
    }
}

// ONLINE
bool cMeshAnimNode::pose(t4Matrix* mats, float& fade)
{
    if (Life <= 0.0f) {
        return false;
    }
    for (int i = 0; i < Instance->m_pModel->m_iNumMeshes; i++) {
        Qrot[i].matrix(mats[i]);
        mats[i].setOffset(Pos[i]);
    }
    fade = 0.0f <= FadeTime && Life <= FadeTime ? Life : 1.0f;
    return true;
}

} // namespace ssx::online::ssx3::game
