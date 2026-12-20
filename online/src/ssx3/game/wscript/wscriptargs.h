// Copied from SSX 3 (the decomp's src/wscript/wscriptargs.h).
#ifndef WSCRIPT_WSCRIPTARGS_H
#define WSCRIPT_WSCRIPTARGS_H

#include "common.h"
#include "outside.h"
#include "wscript/wscriptnulltype.h"
#include "object/animobject.h"
#include "object/debouncenode.h"
#include "object/instancenode.h"
#include "object/railmodifier.h"
#include "object/effectmodifier.h"
#include "object/movenode.h"
#include "object/particledata.h"
#include "object/worldrecords.h"
#include "luno/lunotable.h"

namespace ssx::online::ssx3::game {

// The argument structs of the script functions (wscript/wscriptfunc): each function keeps a static copy of its
// defaults, copies it into a local and then overwrites the members the script passed.

// Copies the defaults over data and then stores each passed argument in the member its index picks; types gives
// the type of each member. A macro: an inline function loads types before the copy, and retail loads it after.
#define GET_SCRIPT_ARGS(data, defaults, types, numArgs, scriptArgs) \
    char* buffer = reinterpret_cast<char*>(data);                   \
    MEM_copy(buffer, defaults, sizeof(*(data)));                    \
    const luno::cLunoCArg* arg = (scriptArgs);                      \
    for (int i = 0; i < (numArgs); i++, arg++) {                    \
        int index = arg->Index;                                     \
        if (index < 0 || index >= static_cast<int>(sizeof(types) / sizeof((types)[0])) || \
            (index + 1) * 4 > static_cast<int>(sizeof(*(data)))) {  \
            continue; /* ONLINE: scripts can be damaged */          \
        }                                                           \
        arg->getData(buffer + index * 4, (types)[index]);           \
    }

// AddRollerFunc's arguments (PSP layout). Size 0x14.
struct tAddRollerData {
    tAddRollerData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddRollerData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Mass = 1.0f;
        Elast = 0.7f;
        Friction = 0.5f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ float Mass;
    /* 0x08 */ float Elast;
    /* 0x0C */ float Friction;
    /* 0x10 */ WScriptNullType Null;
};

// CameraShakeFunc's arguments (PSP layout). Size 0x14.
struct tCameraShakeData {
    tCameraShakeData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tCameraShakeData(int type, int proximity, tResourceID instId, float scale, const WScriptNullType& null)
    {
        Type = type;
        Proximity = proximity;
        InstId = instId;
        Scale = scale;
        Null = null;
    }

    /* 0x0 */ int Type;
    /* 0x4 */ int Proximity; // shake by distance from InstId
    /* 0x8 */ tResourceID InstId;
    /* 0xC */ float Scale;
    /* 0x10 */ WScriptNullType Null;
};

// RailFunc's arguments (PSP layout). Size 0xC.
struct tRailData {
    tRailData()
    {
        SplineId.m_ID = 0xFFFFFFFF;
    }
    tRailData(const WScriptNullType& null)
    {
        SplineId.m_ID = 0xFFFFFFFF;
        Cmd = 1;
        Null = null;
    }

    /* 0x0 */ tResourceID SplineId;
    /* 0x4 */ int Cmd;
    /* 0x8 */ WScriptNullType Null;
};

// RemoveModifierFunc's arguments (PSP layout). Size 0xC.
struct tRemoveModifierData {
    tRemoveModifierData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tRemoveModifierData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = -1;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ int Type;
    /* 0x8 */ WScriptNullType Null;
};

// AnimFrameFunc's arguments (PSP layout). Size 0x8.
struct tAnimFrameData {
    tAnimFrameData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAnimFrameData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// AnimDirFunc's arguments (PSP layout). Size 0x8.
struct tAnimDirData {
    tAnimDirData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAnimDirData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// FrameUpdateEventFunc's arguments (PSP layout). Size 0xC.
struct tFrameUpdateEventData {
    tFrameUpdateEventData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tFrameUpdateEventData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Frame = -1.0f;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ float Frame;
    /* 0x8 */ WScriptNullType Null;
};

// SetCurrentInstanceFunc's arguments (PSP layout). Size 0x8.
struct tSetCurrentInstanceData {
    tSetCurrentInstanceData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tSetCurrentInstanceData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// AIRandomFunc's arguments (PSP layout). Size 0xC.
struct tAIRandomData {
    tAIRandomData() {}
    tAIRandomData(const WScriptNullType& null)
    {
        Lo = 0.0f;
        Hi = 1.0f;
        Null = null;
    }

    /* 0x0 */ float Lo;
    /* 0x4 */ float Hi;
    /* 0x8 */ WScriptNullType Null;
};

// MakeDeadFadeFunc's arguments (PSP layout). Size 0x14.
struct tMakeDeadFadeData {
    tMakeDeadFadeData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeDeadFadeData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        FadeTime = 2.0f;
        ZVel = 25.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ float FadeTime;
    /* 0x0C */ float ZVel;
    /* 0x10 */ WScriptNullType Null;
};

// MakeMeshAnimFunc's arguments (PSP layout). Size 0x40.
struct tMakeMeshAnimData {
    tMakeMeshAnimData()
    {
        InstId.m_ID = 0xFFFFFFFF;
        RootInstId.m_ID = 0xFFFFFFFF;
    }
    tMakeMeshAnimData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        Drag = 0.1f;
        VelScale = 1.0f;
        Life = 2.0f;
        DisperseX = 600.0f;
        DisperseY = 600.0f;
        DisperseZ = 300.0f;
        VelX = unknownDefaultFloat(0.0f);
        VelY = unknownDefaultFloat(0.0f);
        VelZ = unknownDefaultFloat(0.0f);
        AngVel = 360.0f;
        FadeTime = -1.0f;
        RootInstId.m_ID = 0xFFFFFFFF;
        RootMesh = -1;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ float Drag;
    /* 0x0C */ float VelScale;
    /* 0x10 */ float Life;
    /* 0x14 */ float DisperseX;
    /* 0x18 */ float DisperseY;
    /* 0x1C */ float DisperseZ;
    /* 0x20 */ float VelX;
    /* 0x24 */ float VelY;
    /* 0x28 */ float VelZ;
    /* 0x2C */ float AngVel;
    /* 0x30 */ float FadeTime;
    /* 0x34 */ tResourceID RootInstId;
    /* 0x38 */ int RootMesh;
    /* 0x3C */ WScriptNullType Null;
};

// MakeAnimTeeterFunc's arguments (PSP layout). Size 0x2C.
struct tMakeAnimTeeterData {
    tMakeAnimTeeterData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeAnimTeeterData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        TorqueScale = 0.6f;
        BounceFactor = 0.0f;
        MaxSpeed = 60.0f;
        Spring = 0.02f;
        PivotTime = -10.0f;
        Damp = 0.6f;
        AnimSign = 0;
        FromTime = -1.0f;
        ToTime = -1.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ float TorqueScale;
    /* 0x08 */ float BounceFactor;
    /* 0x0C */ float MaxSpeed;
    /* 0x10 */ float Spring;
    /* 0x14 */ float PivotTime;
    /* 0x18 */ float Damp;
    /* 0x1C */ int AnimSign;
    /* 0x20 */ float FromTime;
    /* 0x24 */ float ToTime;
    /* 0x28 */ WScriptNullType Null;
};

// MakeBoostFunc's arguments (PSP layout). Size 0x24.
struct tMakeBoostData {
    tMakeBoostData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeBoostData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        BoostTime = 1.0f;
        Drag = unknownDefaultFloat(0.0f);
        MaxSpeed = 1.0f;
        BoostX = unknownDefaultFloat(0.0f);
        BoostY = 1.0f;
        BoostZ = unknownDefaultFloat(0.0f);
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ float BoostTime;
    /* 0x0C */ float Drag;
    /* 0x10 */ float MaxSpeed;
    /* 0x14 */ float BoostX;
    /* 0x18 */ float BoostY;
    /* 0x1C */ float BoostZ;
    /* 0x20 */ WScriptNullType Null;
};

// MakeObjectFunc's arguments (PSP layout). Size 0x10.
struct tMakeObjectData {
    tMakeObjectData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeObjectData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Solid = 0;
        ForceVisible = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Solid;
    /* 0x08 */ int ForceVisible;
    /* 0x0C */ WScriptNullType Null;
};

// AIEventFunc's arguments (PSP layout). Size 0x10.
struct tAIEventData {
    tAIEventData() {}
    tAIEventData(const WScriptNullType& null)
    {
        Being = -1;
        EventId = 0;
        Arg = 0.0f;
        Null = null;
    }

    /* 0x0 */ int Being;
    /* 0x4 */ int EventId;
    /* 0x8 */ float Arg;
    /* 0xC */ WScriptNullType Null;
};

// SignalFunc's arguments (PSP layout). Size 0x10.
struct tSignalData {
    tSignalData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tSignalData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Signal = -1;
        Arg = 0.0f;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ int Signal;
    /* 0x8 */ float Arg;
    /* 0xC */ WScriptNullType Null;
};

// HideInstanceFunc's arguments (PSP layout). Size 0x8.
struct tHideInstanceData {
    tHideInstanceData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tHideInstanceData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// ShowInstanceFunc's arguments (PSP layout). Size 0x8.
struct tShowInstanceData {
    tShowInstanceData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tShowInstanceData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// PlayAudioFunc's arguments (PSP layout). Size 0xC.
struct tPlayAudioData {
    tPlayAudioData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tPlayAudioData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        SoundId = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ unsigned int SoundId;
    /* 0x8 */ WScriptNullType Null;
};

// AttachAudioFunc's arguments (PSP layout). Size 0x10.
struct tAttachAudioData {
    tAttachAudioData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAttachAudioData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        SoundId = 0xFFFFFFFF;
        Mesh = -1;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ unsigned int SoundId;
    /* 0x8 */ int Mesh;
    /* 0xC */ WScriptNullType Null;
};

// DetachAudioFunc's arguments (PSP layout). Size 0x10.
struct tDetachAudioData {
    tDetachAudioData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tDetachAudioData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        SoundId = 0xFFFFFFFF;
        Mesh = -1;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ unsigned int SoundId;
    /* 0x8 */ int Mesh;
    /* 0xC */ WScriptNullType Null;
};

// ExpireFunc's arguments (PSP layout). Size 0xC.
struct tExpireData {
    tExpireData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tExpireData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ int Type;
    /* 0x8 */ WScriptNullType Null;
};

// LoseFocusFunc's arguments (PSP layout). Size 0x8.
struct tLoseFocusData {
    tLoseFocusData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tLoseFocusData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// HasActiveObjectFunc's arguments (no PSP layout). Size 0xC.
struct tHasActiveObjectData {
    tHasActiveObjectData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tHasActiveObjectData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Unknown04 = 1;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Unknown04;
    /* 0x08 */ WScriptNullType Null;
};

// AddMagnetFunc's arguments (PSP layout). Size 0x10.
struct tAddMagnetData {
    tAddMagnetData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddMagnetData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Radius = 400.0f;
        Speed = 30.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ float Radius;
    /* 0x08 */ float Speed;
    /* 0x0C */ WScriptNullType Null;
};

// IsIconEnabledFunc's arguments (PSP layout). Size 0x8.
struct tIsIconEnabledData {
    tIsIconEnabledData() {}
    tIsIconEnabledData(const WScriptNullType& null)
    {
        Type = 0;
        Null = null;
    }

    /* 0x00 */ int Type;
    /* 0x04 */ WScriptNullType Null;
};

// AddParentFunc's arguments (PSP layout). Size 0x1C.
struct tAddParentData {
    tAddParentData()
    {
        InstId.m_ID = 0xFFFFFFFF;
        ParentId.m_ID = 0xFFFFFFFF;
    }
    tAddParentData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        ParentId.m_ID = 0xFFFFFFFF;
        Mesh = 0;
        OffsetX = unknownDefaultFloat(0.0f);
        OffsetY = unknownDefaultFloat(0.0f);
        OffsetZ = unknownDefaultFloat(0.0f);
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ tResourceID ParentId;
    /* 0x08 */ int Mesh;
    /* 0x0C */ float OffsetX;
    /* 0x10 */ float OffsetY;
    /* 0x14 */ float OffsetZ;
    /* 0x18 */ WScriptNullType Null;
};

// AddChildFunc's arguments (PSP layout). Size 0x1C.
struct tAddChildData {
    tAddChildData()
    {
        InstId.m_ID = 0xFFFFFFFF;
        ChildId.m_ID = 0xFFFFFFFF;
    }
    tAddChildData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        ChildId.m_ID = 0xFFFFFFFF;
        Mesh = 0;
        OffsetX = unknownDefaultFloat(0.0f);
        OffsetY = unknownDefaultFloat(0.0f);
        OffsetZ = unknownDefaultFloat(0.0f);
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ tResourceID ChildId;
    /* 0x08 */ int Mesh;
    /* 0x0C */ float OffsetX;
    /* 0x10 */ float OffsetY;
    /* 0x14 */ float OffsetZ;
    /* 0x18 */ WScriptNullType Null;
};

// The instance a script argument names, or the script's own instance.
static inline tInstanceRecord* GetScriptInstance(const tResourceID& instId)
{
    return instId == tResourceID::Invalid() ? cWScriptMan::TheWScriptMan->Inst
                                            : cWorld::getTheWorld()->getInstanceResource(instId);
}

} // namespace ssx::online::ssx3::game

#endif /* WSCRIPT_WSCRIPTARGS_H */
