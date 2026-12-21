// Copied from SSX 3 (the decomp's src/object/animcombo.cpp).
#include "common.h"
#include "world/chunkresolve.h"
#include "object/keyframeanim.h"
#include "object/animcombo.h"
#include "outside.h"
#include "object/instancenode.h"
#include "intersect/intersectinfo.h"

namespace ssx::online::ssx3::game {

cAnimComboNode::cAnimComboNode(int id, tInstanceRecord* instance, const tMakeAnimComboData* data)
    : cAnimObjectNode(id, ATYPE_ANIMCOMBO, instance,
                      reinterpret_cast<const tMakeAnimObjectData*>(data))
{
    tModelRecord* model = instance->m_pModel;
    FromTime2 = (data->FromTime2 < 0.0f ? data->ToTime : data->FromTime2) * (1.0f / 30.0f);
    ToTime2 = data->ToTime2 < 0.0f ? model->m_fAnimTime : data->ToTime2 * (1.0f / 30.0f);

    AnimSpeed2 = data->Speed2 * (1.0f / 30.0f) / static_cast<float>(cAppMan::getAppMan()->getTimerHz());
    Stop = data->Stop != 0;
    StopInPlace = data->Stop < 0;
    ComboXform = new t4Matrix[NumAnimMeshes];
    AnimActive2 = false;
    AnimComplete2 = false;
    CurrTime2 = 0.0f;
}

cAnimComboNode::~cAnimComboNode()
{
    delete[] ComboXform;
}

// Once signalled, plays the second animation to its end; until then updates as an ordinary animated object.
bool cAnimComboNode::updateNode()
{
    clearFrameEvent();
    if (!AnimComplete2) {
        if (AnimActive2) {
            if (Delay >= 0) {
                if (Delay > 0) {
                    Delay--;
                } else {
                    FrameStart = CurrTime;
                    FrameEnd = CurrTime;
                    CurrTime2 += AnimSpeed2;
                    if (CurrTime2 >= ToTime2) {
                        CurrTime2 = ToTime2;
                        if (Stop) {
                            AnimComplete2 = true;
                        }
                        AnimActive2 = false;
                    }
                    if (!frameUpdate()) {
                        return false;
                    }
                }
            }
        } else {
            cAnimObjectNode::updateNode();
            return true;
        }
        setRootTransformDirty();
    }
    return true;
}

// A blended animation reports no velocity.
void cAnimComboNode::updateIntersectInfo(tIntersectInfo& info)
{
    cMoveNode::updateIntersectInfo(info);
    info.Ivel = t4Vector::Zero;
    info.Iangvel = t4Vector::Zero;
}

// Signal 0x82 blends into the second animation from the current pose; the rest go to the base node.
void cAnimComboNode::signal(int signal, float value)
{
    if (signal == 0x82) {
        if (!AnimActive2 && !AnimComplete2) {
            ComboTime = CacheTime;
            setComboXform();
            AnimActive2 = true;
            CurrTime2 = FromTime2;
        }
    } else {
        cAnimObjectNode::signal(signal, value);
    }
}

void cAnimComboNode::setComboXform()
{
    if (NumAnimMeshes > 0) {
        tModelRecord* model = Instance->m_pModel;
        tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
        int frame = 0;
        for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
            if (mesh->m_MeshAnim.m_pAnim) {
                ComboXform[frame] = AnimFrames[frame].FrameMatrix;
                frame++;
            }
        }
    }
}

// The node is only released once the second animation has finished with it.
void cAnimComboNode::loseFocus()
{
    if (!AnimComplete2) {
        cInstanceNode::loseFocus();
    }
}

// While blending (or stopped in place at the end) the frames are applied on top of the pose kept by
// setComboXform.
void cAnimComboNode::cacheFrame()
{
    cAnimNode::cacheFrame();
    if (AnimFrames && (AnimActive2 || (StopInPlace && AnimComplete2))) {
        tModelRecord* model = Instance->m_pModel;
        tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
        int frame = 0;
        for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
            if (mesh->m_MeshAnim.m_pAnim->m_NumChannels) {
                AnimFrames[frame].transform(ComboXform[frame]);
                frame++;
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
