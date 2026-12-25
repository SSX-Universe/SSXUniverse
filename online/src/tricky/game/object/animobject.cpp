// Copied from SSX Tricky's decomp (object/animobject.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "object/animobject.h"
#include "object/courseplay.h"
#include "object/scriptnode.h"
#include "bx/bxutil.h"
#include "math/eamath.h"
#include "ps2/tick.h"

namespace ssx::online::tricky::game {
inline void cAnimObjectNode::createFrames()
{
    tModelRecord* model = Instance->m_Model;
    tModelMesh* mesh = model->m_Meshes;
    int i;
    FrameCount = 0;
    for (i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->Animation) {
            FrameCount++;
        }
    }
    if (FrameCount) {
        Frames = new cMeshAnimFrame[FrameCount];
    } else {
        Frames = 0;
    }
    mesh = model->m_Meshes;
    int frame = 0;
    for (i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        if (mesh->Animation) {
            Frames[frame++].setAnimRecord(mesh->Animation, CurrTime);
        }
    }
}

cAnimObjectNode::cAnimObjectNode(int bucket, int type, tInstanceRecord* instance, tAnimObjectData* data, int start,
                                 int cacheNow)
    : cControllerNode(bucket, type, instance)
{
    tModelRecord* model = instance->m_Model;
    AnimType = data->Type;
    FromTime = data->FromTime < 0.0f ? 0.0f : data->FromTime;
    ToTime = data->ToTime < 0.0f ? model->AnimTime : data->ToTime;
    ScriptInterval = EA::Math::floatToInt(data->ScriptInterval * 60.0f);
    FromTime /= 30.0f;
    ToTime /= 30.0f;
    float time = FromTime;
    if (data->RandomStart) {
        time = AIfrand(FromTime, ToTime);
    }
    CurrTime = time;
    if (data->SpeedRange != 0.0f) {
        AnimSpeed = AIrangernd(data->Speed / 30.0f, data->SpeedRange / 30.0f) * (1.0f / 60.0f);
    } else {
        AnimSpeed = data->Speed / 30.0f * (1.0f / 60.0f);
    }
    if (data->Dir == kAnimDir_Backwards) {
        AnimSpeed = -AnimSpeed;
    }
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    createFrames();
    if (cacheNow) {
        cAnimObjectNode::cacheFrame();
    }
    Delay = 0;
    AnimActive = 1;
    AnimComplete = 0;
    if (start) {
        ScriptDelay = ScriptInterval;
    } else {
        ScriptDelay = 0;
    }
}

cAnimObjectNode::~cAnimObjectNode()
{
    if (Frames) {
        delete[] Frames;
    }
}

// Runs the instance's script, unless it ran a short time ago.
void cAnimObjectNode::onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    if (ScriptDelay == 0) {
        int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnCollide);
        ScriptDelay = ScriptInterval;
        if (script != -1) {
            cScriptNode::run(kBucket_Objects, script, Instance, rider, start, end);
        }
    }
}

void cAnimObjectNode::countScriptDelay()
{
    if (tickFrame60() && ScriptInterval >= 0 && ScriptDelay > 0) {
        ScriptDelay--;
    }
}

void cAnimObjectNode::update()
{
    countScriptDelay();
    if (!AnimComplete) {
        if (AnimActive) {
            if (Delay <= 0.0f) {
                CurrTime += tickStep(AnimSpeed);
                if (AnimSpeed >= 0.0f) {
                    if (CurrTime >= ToTime) {
                        if (AnimType == kAnimObject_BackAndForth) {
                            AnimSpeed = -AnimSpeed;
                            CurrTime = ToTime - (CurrTime - ToTime);
                        } else if (AnimType == kAnimObject_Again) {
                            CurrTime = FromTime + (CurrTime - ToTime);
                        } else {
                            CurrTime = ToTime;
                        }
                        if (AnimType == kAnimObject_Once) {
                            AnimComplete = 1;
                        }
                    }
                } else if (CurrTime <= FromTime) {
                    if (AnimType == kAnimObject_BackAndForth) {
                        AnimSpeed = -AnimSpeed;
                        CurrTime = FromTime + (FromTime - CurrTime);
                    } else if (AnimType == kAnimObject_Again) {
                        CurrTime = ToTime - (FromTime - CurrTime);
                    } else {
                        CurrTime = FromTime;
                    }
                    if (AnimType == kAnimObject_Once) {
                        AnimComplete = 1;
                    }
                }
            }
            if (tickFrame60() && Delay > 0.0f) {
                Delay--;
            }
        }
        cacheFrame();
        if (AnimComplete) {
            expire(true);
        }
    }
}

void cAnimObjectNode::loseFocus()
{
    int startFlags = Instance->m_iFlags & INST_START_FLAGS;
    Instance->m_iFlags = startFlags | (startFlags >> INST_START_SHIFT) | INST_DRAWN_BY_COURSE;
    delete this;
}

void cAnimObjectNode::cacheFrame()
{
    if (Frames) {
        for (int i = 0; i < FrameCount; i++) {
            Frames[i].update(CurrTime);
        }
    }
}

// ONLINE: from drawInstance: the node's frames as the meshes' matrices.
int cAnimObjectNode::pose(t4Matrix* meshes)
{
    if (!(Instance->m_iFlags & INST_DRAWN_BY_NODE)) {
        return -1;
    }
    drawInstance(&Instance->m_fmTransform, meshes);
    return 1;
}

void cAnimObjectNode::drawInstance(const t4Matrix* transform, t4Matrix* meshes)
{
    const tModelMesh* mesh = Instance->m_Model->m_Meshes;
    int frame = 0;
    for (int i = 0; i < Instance->m_Model->m_iNumMeshes; i++, mesh++) {
        const t4Matrix& on = mesh->Parent != -1 ? meshes[mesh->Parent] : *transform;
        if (mesh->Animation) {
            meshes[i] = *getFrameMatrix(frame++) * on;
        } else {
            meshes[i] = (mesh->Matrix ? *mesh->Matrix : t4Matrix::Identity) * on;
        }
    }
}

void cAnimObjectNode::signal(int signal, float arg)
{
    if (signal == kAnimSignal_Delay) {
        Delay = EA::Math::floatToInt(arg * 60.0f);
    } else if (signal == kAnimSignal_SetTime) {
        float time = arg / 30.0f;
        if (time >= FromTime && time <= ToTime) {
            CurrTime = time;
        }
    } else {
        cControllerNode::signal(signal, arg);
    }
}

t4Matrix* cAnimObjectNode::getFrameMatrix(int index)
{
    if (!Frames) {
        return 0;
    }
    return &Frames[index].FrameMatrix;
}

cAnimDeltaNode::cAnimDeltaNode(int bucket, tInstanceRecord* instance, tAnimObjectData* data, int start)
    : cAnimObjectNode(bucket, ATYPE_ANIMDELTA, instance, data, start, 1)
{
    Delta = 0.0f;
    AnimActive = 0;
}

// Takes a tick off what is left to play, and lets the animation run while there is some.
void cAnimDeltaNode::update()
{
    if (AnimComplete) {
        countScriptDelay();
        return;
    }
    if (Delta >= 0.0f) {
        if (Delta > 0.0f) {
            Delta -= tickStep(fabsf(AnimSpeed));
            if (Delta < 0.0f) {
                Delta = 0.0f;
            }
        }
        cAnimObjectNode::update();
        if (Delta > 0.0f) {
            AnimActive = 1;
        } else {
            AnimActive = 0;
        }
    } else {
        countScriptDelay();
        if (tickFrame60() && Delay > 0) {
            Delay--;
        }
        if (AnimComplete) {
            expire(true);
        }
    }
}

void cAnimDeltaNode::signal(int signal, float arg)
{
    if (signal == kAnimSignal_Advance) {
        Delta += arg / 30.0f;
    } else {
        cAnimObjectNode::signal(signal, arg);
    }
}

cAnimComboNode::cAnimComboNode(int bucket, tInstanceRecord* instance, tAnimObjectData* data, int start)
    : cAnimObjectNode(bucket, ATYPE_ANIMCOMBO, instance, data, start, 0)
{
    tModelRecord* model = instance->m_Model;
    tAnimComboData* combo = static_cast<tAnimComboData*>(data);
    FromTime2 = combo->StartTime < 0.0f ? data->ToTime : combo->StartTime;
    ToTime2 = combo->EndTime < 0.0f ? model->AnimTime : combo->EndTime;
    FromTime2 /= 30.0f;
    ToTime2 /= 30.0f;
    AnimSpeed2 = combo->ComboSpeed / 30.0f * (1.0f / 60.0f);
    Stop = combo->StopAtEnd != 0;
    StopInPlace = combo->StopAtEnd < 0;
    ComboXform = new t4Matrix[FrameCount];
    AnimActive2 = 0;
    AnimComplete2 = 0;
    CurrTime2 = 0.0f;
    cAnimComboNode::cacheFrame();
}

cAnimComboNode::~cAnimComboNode()
{
    if (ComboXform) {
        delete[] ComboXform;
    }
}

void cAnimComboNode::update()
{
    if (AnimComplete2) {
        countScriptDelay();
        return;
    }
    if (AnimActive2) {
        countScriptDelay();
        CurrTime2 += tickStep(AnimSpeed2);
        if (CurrTime2 >= ToTime2) {
            CurrTime2 = ToTime2;
            if (Stop) {
                AnimComplete2 = 1;
            }
            AnimActive2 = 0;
        }
        cacheFrame();
    } else {
        cAnimObjectNode::update();
    }
}

void cAnimComboNode::signal(int signal, float arg)
{
    if (signal == kAnimSignal_Combo) {
        if (!AnimActive2 && !AnimComplete2) {
            if (FrameCount > 0) {
                int frame = 0;
                tModelRecord* model = Instance->m_Model;
                tModelMesh* mesh = model->m_Meshes;
                for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
                    if (mesh->Animation) {
                        ComboXform[frame] = Frames[frame].getFrameMatrix();
                        frame++;
                    }
                }
            }
            AnimActive2 = 1;
            CurrTime2 = FromTime2;
        }
    } else {
        cAnimObjectNode::signal(signal, arg);
    }
}

void cAnimComboNode::loseFocus()
{
    if (AnimComplete2) {
        goIdle();
    } else {
        int startFlags = Instance->m_iFlags & INST_START_FLAGS;
        Instance->m_iFlags = startFlags | (startFlags >> INST_START_SHIFT) | INST_DRAWN_BY_COURSE;
        delete this;
    }
}

void cAnimComboNode::cacheFrame()
{
    if (!Frames) {
        return;
    }
    if (AnimActive2 || (StopInPlace && AnimComplete2)) {
        int i;
        for (i = 0; i < FrameCount; i++) {
            Frames[i].update(CurrTime2);
        }
        tModelRecord* model = Instance->m_Model;
        tModelMesh* mesh = model->m_Meshes;
        i = 0;
        for (int j = 0; j < model->m_iNumMeshes; j++, mesh++) {
            if (mesh->Animation) {
                Frames[i].transform(ComboXform[i]);
                i++;
            }
        }
    } else {
        cAnimObjectNode::cacheFrame();
    }
}

cAnimTexFlipNode::cAnimTexFlipNode(int bucket, tInstanceRecord* instance, tAnimObjectData* data, int start)
    : cAnimObjectNode(bucket, ATYPE_ANIMTEXFLIP, instance, data, start, 1)
{
    tAnimTexFlipData* flipData = static_cast<tAnimTexFlipData*>(data);
    FlipStep = flipData->FlipSpeed * (1.0f / 60.0f);
    FlipTime = 0.0f;
    if (flipData->StartTexture < 0.0f) {
        Texture = EA::Math::floatToInt(EA::Math::fCeil(frand(0.0f, 8.0f)));
    } else {
        Texture = flipData->StartTexture;
    }
    if (flipData->StartTexture == -2.0f) {
        RandomTexture = 1;
    } else {
        RandomTexture = 0;
    }
    Flip.init(Instance, Texture);
}

void cAnimTexFlipNode::update()
{
    if (FlipStep > 0.0f) {
        FlipTime += tickStep(FlipStep);
        if (FlipTime >= 1.0f) {
            FlipTime -= 1.0f;
            if (RandomTexture && Flip.getNumTextures() >= 2) {
                Texture = EA::Math::floatToInt(
                    EA::Math::fCeil(frand(0.0f, static_cast<float>(Flip.getNumTextures() - 1))));
            } else {
                Texture++;
                if (Texture >= Flip.getNumTextures()) {
                    Texture = 0;
                }
            }
            Flip.setTexIndex(Texture);
        }
    }
    cAnimObjectNode::update();
}

} // namespace ssx::online::tricky::game
