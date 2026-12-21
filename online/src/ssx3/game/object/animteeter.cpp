// Copied from SSX 3 (the decomp's src/object/animteeter.cpp).
#include "common.h"
#include "object/animteeter.h"
#include "object/instancenode.h"
#include "wscript/wscriptargs.h"
#include "outside.h"
#include "object/keyframeanim.h"
#include "eamath.h"
#include "intersect/intersectinfo.h"
#include "world/chunkresolve.h"
#include "util/objectinterface.h"

namespace ssx::online::ssx3::game {

// Times in the data are in 30ths of a second; a negative from or to time means the animation's start or end.
cAnimTeeterNode::cAnimTeeterNode(const int id, tInstanceRecord* instance, const tMakeAnimTeeterData* data)
    : cAnimNode(id, ATYPE_ANIMTEETER, instance, false)
{
    tModelRecord* model = instance->m_pModel;
    float start = 0.0f;
    if (AnimFrames) {
        start = AnimFrames->getStartTime();
    }
    FromTime = data->FromTime >= 0.0f ? data->FromTime * (1.0f / 30.0f) : start;
    ToTime = data->ToTime < 0.0f ? model->m_fAnimTime : data->ToTime * (1.0f / 30.0f);
    BounceFactor = data->BounceFactor;
    TorqueScale = data->TorqueScale * 1.0e-6f;
    MaxAnimSpeed = data->MaxSpeed * (1.0f / 30.0f) / (float)cAppMan::TheAppMan->getTimerHz();
    AnimSign = data->AnimSign;
    PivotTime = data->PivotTime * (1.0f / 30.0f);
    Damp = data->Damp;
    Spring = data->Spring;
    setRootTransformDirty();
    TorqueSum = 0.0f;
    AnimSpeed = 0.0f;
    W = 0.0f;
}

// Integrates the spring and damper, bouncing off the ends of the animation range.
bool cAnimTeeterNode::updateNode()
{
    FrameStart = CurrTime;
    float dt = cObjectInterface::getUpdateTime();
    float torque = TorqueScale * TorqueSum;
    if (TorqueScale < 0.0f) {
        torque = -torque;
    }
    float accel = -Spring * (CurrTime - PivotTime) + torque;
    accel += -Damp * W;
    AnimSpeed = W * dt;
    if (MaxAnimSpeed < EA::Math::fAbs(AnimSpeed)) {
        if (AnimSpeed < 0.0f) {
            AnimSpeed = -MaxAnimSpeed;
        } else {
            AnimSpeed = MaxAnimSpeed;
        }
    }
    CurrTime += AnimSpeed;
    FrameEnd = CurrTime;
    W += accel * dt;
    if (CurrTime < FromTime) {
        CurrTime = FromTime;
        if (0.1f < EA::Math::fAbs(W)) {
            W *= BounceFactor;
        } else {
            AnimSpeed = 0.0f;
            W = 0.0f;
        }
    } else if (ToTime < CurrTime) {
        CurrTime = ToTime;
        if (0.1f < EA::Math::fAbs(W)) {
            W *= BounceFactor;
        } else {
            AnimSpeed = 0.0f;
            W = 0.0f;
        }
    }
    TorqueSum = 0.0f;
    CacheTime = CurrTime;
    if (!frameUpdate()) {
        return false;
    }
    setRootTransformDirty();
    return true;
}

// 0 when the animation is stopped at the end it is running towards.
float cAnimTeeterNode::getAnimSpeed()
{
    if (CurrTime <= FromTime && AnimSpeed < 0.0f) {
        return 0.0f;
    }
    if (CurrTime >= ToTime && AnimSpeed > 0.0f) {
        return 0.0f;
    }
    return AnimSpeed;
}

// Adds the torque of a push of more than 100 on one of the animated meshes: the part of r x force about the mesh's
// y axis, with r turned round for a negative TorqueScale and for the meshes flagged in AnimSign.
void cAnimTeeterNode::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
    if (info.Mesh >= 0 &&
        ps2_ptr_cast<tMeshHeirarchyRecord*>(Instance->m_pModel->m_MeshHeirarchy)[info.Mesh].m_MeshAnim.m_iAnim != 0) {
        const t4Matrix* transform = getAnimMat(info.Mesh);
        const t4Matrix* mat = transform; // retail keeps a second copy of the pointer for the axis
        if (~force > 100.0f) {
            t4Vector r = info.Ipos - transform->getOffset();
            if (TorqueScale < 0.0f) {
                r = -r;
            }
            if ((AnimSign >> info.Mesh) & 1) {
                r = -r;
            }
            t4Vector axis = *mat * t4Vector::YAxis;
            TorqueSum += axis * (r % force);
        }
    }
}

// Writes the cAnimNode part, then its own teeter state.

} // namespace ssx::online::ssx3::game
