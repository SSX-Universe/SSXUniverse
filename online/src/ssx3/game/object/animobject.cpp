// Copied from SSX 3 (the decomp's src/object/animobject.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "object/animobject.h"
#include "outside.h"
#include "object/keyframeanim.h"
#include "bx/bxutil.h"

namespace ssx::online::ssx3::game {

cAnimObjectNode::cAnimObjectNode(const int id, tObjNodeType type, tInstanceRecord* instance,
                                 const tMakeAnimObjectData* data)
    : cAnimNode(id, type, instance, data->ForceVisible != 0)
{
    tModelRecord* model = instance->m_pModel;
    float time = 0.0f;
    if (AnimFrames) {
        time = AnimFrames->getStartTime();
    }

    AnimType = data->Type;
    float& fromTime = FromTime;
    fromTime = data->FromTime >= 0.0f ? data->FromTime * (1.0f / 30.0f) : time;
    float& toTime = ToTime;
    toTime = data->ToTime < 0.0f ? model->m_fAnimTime : data->ToTime * (1.0f / 30.0f);

    time = data->StartTime < 0.0f ? FromTime : data->StartTime * (1.0f / 30.0f);
    if (time < FromTime) {
        time = FromTime;
    }
    if (ToTime < time) {
        time = ToTime;
    }
    if (data->RandomStart) {
        time = worldFrand(FromTime, ToTime);
    }
    CurrTime = time;

    if (data->SpeedRange != 0.0f) {
        AnimSpeed = ticks2secs(worldRangernd(data->Speed * (1.0f / 30.0f), data->SpeedRange * (1.0f / 30.0f)));
    } else {
        AnimSpeed = ticks2secs(data->Speed * (1.0f / 30.0f));
    }
    if (data->Dir == 1) {
        AnimSpeed = -AnimSpeed;
    }

    CacheTime = CurrTime;
    Delay = 0;
    AnimActive = true;
    AnimComplete = false;
    Flags |= 1;
}

cAnimObjectNode::~cAnimObjectNode() {}

bool cAnimObjectNode::updateNode()
{
    clearFrameEvent();
    if (!AnimComplete) {
        if (AnimActive && Delay >= 0) {
            if (Delay > 0) {
                Delay--;
            } else {
                FrameStart = CurrTime;
                switch (AnimType) {
                case 2:
                    updateOscillate();
                    break;
                case 1:
                    updateCycle();
                    break;
                default:
                    updateOnce();
                    break;
                }
                if (!frameUpdate()) {
                    return false;
                }
            }
        }
        setRootTransformDirty();
        CacheTime = CurrTime;
        if (AnimComplete) {
            expire(true);
            return false;
        }
    }
    return true;
}

// Plays from one end of the range to the other, then starts again.
void cAnimObjectNode::updateCycle()
{
    if (AnimSpeed >= 0.0f) {
        CurrTime += AnimSpeed;
        FrameEnd = CurrTime;
        if (CurrTime > ToTime) {
            CurrTime = FromTime + (CurrTime - ToTime);
        }
    } else {
        CurrTime += AnimSpeed;
        FrameEnd = CurrTime;
        if (CurrTime < FromTime) {
            CurrTime = ToTime - (FromTime - CurrTime);
        }
    }
}

// Plays back and forth, turning round at each end of the range.
void cAnimObjectNode::updateOscillate()
{
    if (AnimSpeed >= 0.0f) {
        CurrTime += AnimSpeed;
        FrameEnd = CurrTime;
        if (CurrTime > ToTime) {
            CurrTime = ToTime - (CurrTime - ToTime);
            AnimSpeed = -AnimSpeed;
        }
    } else {
        CurrTime += AnimSpeed;
        FrameEnd = CurrTime;
        if (CurrTime < FromTime) {
            CurrTime = FromTime + (FromTime - CurrTime);
            AnimSpeed = -AnimSpeed;
        }
    }
}

// Plays to the end of the range and stays there; complete on the update after it arrives.
void cAnimObjectNode::updateOnce()
{
    if (AnimSpeed >= 0.0f) {
        if (CurrTime == ToTime) {
            AnimComplete = true;
        }
        CurrTime += AnimSpeed;
        FrameEnd = CurrTime;
        if (CurrTime > ToTime) {
            CurrTime = ToTime;
        }
    } else {
        if (CurrTime == FromTime) {
            AnimComplete = true;
        }
        CurrTime += AnimSpeed;
        FrameEnd = CurrTime;
        if (CurrTime < FromTime) {
            CurrTime = FromTime;
        }
    }
}

void cAnimObjectNode::expire(const bool runScript)
{
    if (runScript) {
        runExpireScript();
    }
}

// Signals 100-105 control the animation (times are in frames at 30 a second); the rest go to cMoveNode.
void cAnimObjectNode::signal(int signal, float value)
{
    if (signal == 100) {
        Delay = static_cast<int>(value * SSXApp->TimerHz);
    } else if (signal == 101) {
        value *= 1.0f / 30.0f;
        if (value >= FromTime && value <= ToTime) {
            CurrTime = value;
        }
    } else if (signal == 102) {
        value *= 1.0f / 30.0f;
        AnimSpeed = ticks2secs(value);
    } else if (signal == 103) {
        value *= 1.0f / 30.0f;
        if (value > Instance->m_pModel->m_fAnimTime) {
            value = Instance->m_pModel->m_fAnimTime;
        }
        if (value < 0.0f) {
            value = 0.0f;
        }
        ToTime = value;
        if (value < CurrTime) {
            CurrTime = value;
        }
    } else if (signal == 104) {
        value *= 1.0f / 30.0f;
        if (value > Instance->m_pModel->m_fAnimTime) {
            value = Instance->m_pModel->m_fAnimTime;
        }
        if (value < 0.0f) {
            value = 0.0f;
        }
        FromTime = value;
        if (CurrTime < value) {
            CurrTime = value;
        }
    } else if (signal == 105) {
        AnimType = 0;
    } else {
        cMoveNode::signal(signal, value);
    }
}

} // namespace ssx::online::ssx3::game
