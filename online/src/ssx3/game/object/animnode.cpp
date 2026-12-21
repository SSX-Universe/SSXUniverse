// Copied from SSX 3 (the decomp's src/object/animnode.cpp).
#include "common.h"
#include "util/objectinterface.h"
#include "outside.h"
#include "object/animnode.h"
#include "intersect/intersectinfo.h"
#include "object/instancenode.h"
#include "object/keyframeanim.h"
#include "world/chunkresolve.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// Starts the animation at the first mesh's start time.
cAnimNode::cAnimNode(const int id, tObjNodeType type, tInstanceRecord* instance, bool forceVisible)
    : cMoveNode(id, type, instance)
{
    cInstanceNode* node = this; // retail keeps the base pointer for the Instance reads
    t4Matrix*& animMats = AnimMats;
    animMats = new t4Matrix[node->Instance->m_pModel->m_iNumMeshes];
    setAnimMeshCache();
    float startTime = 0.0f;
    if (AnimFrames) {
        startTime = AnimFrames->getStartTime();
    }
    CurrTime = startTime;
    CacheTime = startTime;
    MeshVelocityDirty = true;
    clearFrameEvent();
    if (forceVisible || (Instance->m_iFlags & 1)) {
        Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
    }
    cacheFrame();
}

cAnimNode::~cAnimNode()
{
    delete[] AnimMats;
    delete[] AnimFrames;
    delete[] MeshVelocity;
}

void cAnimNode::updateRootTransform()
{
    cacheFrame();
    makeAnimMats(getRootTransform(), AnimMats);
    resetRootTransformDirty();
}

// Builds every mesh's matrix: its parent mesh's (or root, for the top meshes) times its own, with the translation
// scaled by the instance's scale. An animated mesh uses its next animation frame's matrix instead of the model's.
void cAnimNode::makeAnimMats(const t4Matrix* root, t4Matrix* mats)
{
    const t4Matrix* top = root; // the top meshes' parent (a copy, which gives retail's stack slots)
    tModelRecord* model = Instance->m_pModel;
    float s = Instance->m_fScale;
    tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    t4Vector scale;
    scale.x = s;
    scale.y = s;
    scale.z = s;
    scale.w = 1.0f;
    int frame = 0;
    for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_MeshAnim.m_pAnim) {
            if (mesh->m_iParentID != -1) {
                mats[i] = animscalemult(mats[mesh->m_iParentID], *getFrameMat(frame++), scale);
            } else {
                mats[i] = animscalemult(*top, *getFrameMat(frame++), scale);
            }
        } else {
            if (mesh->m_iParentID != -1) {
                mats[i] = animscalemult(mats[mesh->m_iParentID], *mesh->m_MeshMatrix.m_pMatrix, scale);
            } else {
                mats[i] = animscalemult(*top, *mesh->m_MeshMatrix.m_pMatrix, scale);
            }
        }
    }
}

// The matrix of an animation frame, or the identity when the node has no frames (PSP name).
const t4Matrix* cAnimNode::getFrameMat(int index) const
{
    if (!AnimFrames) {
        return &t4Matrix::Identity;
    }
    return &AnimFrames[index].FrameMatrix;
}

// Evaluates every mesh's animation at the cached time.
void cAnimNode::cacheFrame()
{
    if (AnimFrames) {
        for (int i = 0; i < NumAnimMeshes; i++) {
            AnimFrames[i].update(CacheTime);
        }
    }
    MeshVelocityDirty = true;
}

// Makes an animation frame for every mesh of the model that is animated.
void cAnimNode::setAnimMeshCache()
{
    tModelRecord* model = Instance->m_pModel;
    tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    NumAnimMeshes = 0;
    int i;
    for (i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_MeshAnim.m_pAnim) {
            NumAnimMeshes++;
        }
    }
    if (NumAnimMeshes) {
        cMeshAnimFrame*& animFrames = AnimFrames; // retail takes the members' addresses before allocating
        animFrames = new cMeshAnimFrame[NumAnimMeshes];
    } else {
        AnimFrames = 0;
    }
    tMeshVelocity*& meshVelocity = MeshVelocity;
    meshVelocity = new tMeshVelocity[model->m_iNumMeshes];
    int frame = 0;
    mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    for (i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_MeshAnim.m_pAnim) {
            AnimFrames[frame++].setAnimRecord(mesh->m_MeshAnim.m_pAnim);
        }
    }
}

// A mesh's world position: from the node's own matrices, or built for another instance.
void cAnimNode::calcPosition(tInstanceRecord* instance, int mesh, t4Vector& position)
{
    t4Vector offset;
    if (instance == Instance) {
        position = offset = static_cast<const t4Vector&>(getAnimMat(mesh)->Rows.Offset);
    } else {
        t4Matrix mats[24];
        makeAnimMats(&instance->m_fmTransform, mats);
        position = offset = static_cast<const t4Vector&>(mats[mesh].Rows.Offset);
    }
}

// Adds the hit mesh's velocity at the contact point to the hit information.
void cAnimNode::updateIntersectInfo(tIntersectInfo& info)
{
    cMoveNode::updateIntersectInfo(info);
    int mesh = info.Mesh;
    if (mesh >= 0) {
        if (MeshVelocityDirty) {
            updateMeshVelocity();
        }
        t4Vector position;
        calcPosition(info.Inst, mesh, position);
        t4Vector arm = info.Ipos - position;
        t4Vector angVel = MeshVelocity[mesh].AngVel;
        t4Vector velocity = MeshVelocity[mesh].Vel + arm % MeshVelocity[mesh].AngVel;
        info.Ivel += velocity;
        info.Iangvel += angVel;
    }
}

// Each mesh's linear and angular velocity in world space, from its animation's derivative and its parent's motion.
void cAnimNode::updateMeshVelocity()
{
    if (isRootTransformDirty()) {
        updateRootTransform();
    }
    tModelRecord* model = Instance->m_pModel;
    tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    int frame = 0;
    for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        MeshVelocity[i].Vel = t4Vector::Zero;
        MeshVelocity[i].AngVel = t4Vector::Zero;
        if (mesh->m_MeshAnim.m_pAnim) {
            cMeshAnimFrame* animFrame = &AnimFrames[frame++];
            float speed = getAnimSpeed();
            t4Vector pos;
            t4Vector rot;
            t4Vector angles;
            animFrame->getDeriv(CacheTime, pos, rot);
            animFrame->getAngles(angles);
            pos *= speed * cAppMan::getAppMan()->getTimerHz();
            rot *= speed * cAppMan::getAppMan()->getTimerHz() * deg2rad(1.0f);
            t4Matrix deriv;
            deriv.makeAnimDerivMat(t3Vector(angles));
            rot = deriv * rot;
            pos = AnimMats[i] * pos;
            rot = AnimMats[i] * rot;
            if (mesh->m_iParentID >= 0) {
                t4Vector offset = AnimMats[i].getOffset() - AnimMats[mesh->m_iParentID].getOffset();
                rot += MeshVelocity[mesh->m_iParentID].AngVel;
                pos += MeshVelocity[mesh->m_iParentID].Vel + offset % MeshVelocity[mesh->m_iParentID].AngVel;
            }
            MeshVelocity[i].Vel = pos;
            MeshVelocity[i].AngVel += rot;
        }
    }
    MeshVelocityDirty = false;
}

// Runs the instance's frame update script; false once the script has replaced this node.
bool cAnimNode::frameUpdate()
{
    cObjectInterface::runFrameUpdateScript(Instance);
    return Instance->m_pActiveNode == this;
}

// Whether the frame is inside the node's frame range, which wraps when the start is past the end. A start of
// 1e10 means there is no range.
int cAnimNode::frameUpdateEvent(float frame)
{
    if (FrameStart != 1e10f) {
        if (FrameStart < FrameEnd) {
            if (FrameStart <= frame && frame < FrameEnd) {
                return 1;
            }
        } else {
            if (FrameEnd <= frame && frame < FrameStart) {
                return 1;
            }
        }
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
