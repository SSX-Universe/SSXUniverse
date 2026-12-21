// Copied from SSX 3 (the decomp's src/wscript/wscriptargs.h).
#ifndef WSCRIPT_WSCRIPTARGS_H
#define WSCRIPT_WSCRIPTARGS_H

#include "common.h"
#include "outside.h"
#include "luno/lunotable.h"
#include "wscript/wscriptman.h"
#include "wscript/wscriptnulltype.h"
#include "object/animobject.h"
#include "object/animcombo.h"
#include "object/debouncenode.h"
#include "object/instancenode.h"
#include "object/flagnode.h"
#include "object/flexbridgenode.h"
#include "object/railmodifier.h"
#include "object/flexrailnode.h"
#include "object/effectmodifier.h"
#include "object/movenode.h"
#include "world/world.h"
#include "world/worldcache.h"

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

// MovieFunc's arguments (PSP layout). Size 0xC.
struct tMovieData {
    tMovieData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMovieData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Cmd = 1;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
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

// NISFunc's arguments (PSP layout). Size 0xC.
struct tNISData {
    tNISData() {}
    tNISData(const WScriptNullType& null)
    {
        ScriptId = 0xFFFFFFFF;
        Cmd = 0;
        Null = null;
    }

    /* 0x0 */ unsigned int ScriptId;
    /* 0x4 */ int Cmd;
    /* 0x8 */ WScriptNullType Null;
};

// CollectPoolFunc's arguments (PSP layout). Size 0xC.
struct tCollectPoolData {
    tCollectPoolData() {}
    tCollectPoolData(const WScriptNullType& null)
    {
        PoolId = 0xFFFFFFFF;
        PoolSize = 1;
        Null = null;
    }

    /* 0x0 */ unsigned int PoolId;
    /* 0x4 */ int PoolSize;
    /* 0x8 */ WScriptNullType Null;
};

// CollectInstFunc's arguments (PSP layout). Size 0x58.
struct tCollectInstData {
    tCollectInstData()
    {
        InstId1.m_ID = 0xFFFFFFFF;
        InstId2.m_ID = 0xFFFFFFFF;
        InstId3.m_ID = 0xFFFFFFFF;
        InstId4.m_ID = 0xFFFFFFFF;
        InstId5.m_ID = 0xFFFFFFFF;
        InstId6.m_ID = 0xFFFFFFFF;
        InstId7.m_ID = 0xFFFFFFFF;
        InstId8.m_ID = 0xFFFFFFFF;
        InstId9.m_ID = 0xFFFFFFFF;
        InstId10.m_ID = 0xFFFFFFFF;
        InstId11.m_ID = 0xFFFFFFFF;
        InstId12.m_ID = 0xFFFFFFFF;
        InstId13.m_ID = 0xFFFFFFFF;
        InstId14.m_ID = 0xFFFFFFFF;
        InstId15.m_ID = 0xFFFFFFFF;
        InstId16.m_ID = 0xFFFFFFFF;
        InstId17.m_ID = 0xFFFFFFFF;
        InstId18.m_ID = 0xFFFFFFFF;
        InstId19.m_ID = 0xFFFFFFFF;
        InstId20.m_ID = 0xFFFFFFFF;
    }
    tCollectInstData(const WScriptNullType& null)
    {
        PoolId = 0xFFFFFFFF;
        InstId1.m_ID = 0xFFFFFFFF;
        InstId2.m_ID = 0xFFFFFFFF;
        InstId3.m_ID = 0xFFFFFFFF;
        InstId4.m_ID = 0xFFFFFFFF;
        InstId5.m_ID = 0xFFFFFFFF;
        InstId6.m_ID = 0xFFFFFFFF;
        InstId7.m_ID = 0xFFFFFFFF;
        InstId8.m_ID = 0xFFFFFFFF;
        InstId9.m_ID = 0xFFFFFFFF;
        InstId10.m_ID = 0xFFFFFFFF;
        InstId11.m_ID = 0xFFFFFFFF;
        InstId12.m_ID = 0xFFFFFFFF;
        InstId13.m_ID = 0xFFFFFFFF;
        InstId14.m_ID = 0xFFFFFFFF;
        InstId15.m_ID = 0xFFFFFFFF;
        InstId16.m_ID = 0xFFFFFFFF;
        InstId17.m_ID = 0xFFFFFFFF;
        InstId18.m_ID = 0xFFFFFFFF;
        InstId19.m_ID = 0xFFFFFFFF;
        InstId20.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int PoolId;
    /* 0x4 */ tResourceID InstId1;
    /* 0x8 */ tResourceID InstId2;
    /* 0xC */ tResourceID InstId3;
    /* 0x10 */ tResourceID InstId4;
    /* 0x14 */ tResourceID InstId5;
    /* 0x18 */ tResourceID InstId6;
    /* 0x1C */ tResourceID InstId7;
    /* 0x20 */ tResourceID InstId8;
    /* 0x24 */ tResourceID InstId9;
    /* 0x28 */ tResourceID InstId10;
    /* 0x2C */ tResourceID InstId11;
    /* 0x30 */ tResourceID InstId12;
    /* 0x34 */ tResourceID InstId13;
    /* 0x38 */ tResourceID InstId14;
    /* 0x3C */ tResourceID InstId15;
    /* 0x40 */ tResourceID InstId16;
    /* 0x44 */ tResourceID InstId17;
    /* 0x48 */ tResourceID InstId18;
    /* 0x4C */ tResourceID InstId19;
    /* 0x50 */ tResourceID InstId20;
    /* 0x54 */ WScriptNullType Null;
};

// CollectFunc's arguments (PSP layout). Size 0xC.
struct tCollectData {
    tCollectData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tCollectData(const WScriptNullType& null)
    {
        PoolId = 0xFFFFFFFF;
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int PoolId;
    /* 0x4 */ tResourceID InstId;
    /* 0x8 */ WScriptNullType Null;
};

// MissionFunc's arguments (PSP layout). Size 0xC.
struct tMissionData {
    tMissionData() {}
    tMissionData(const WScriptNullType& null)
    {
        MissionId = 0xFFFFFFFF;
        Cmd = -1;
        Null = null;
    }

    /* 0x0 */ unsigned int MissionId;
    /* 0x4 */ int Cmd;
    /* 0x8 */ WScriptNullType Null;
};

// CollectCountFunc's arguments (PSP layout). Size 0x8.
struct tCollectCountData {
    tCollectCountData() {}
    tCollectCountData(const WScriptNullType& null)
    {
        PoolId = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int PoolId;
    /* 0x4 */ WScriptNullType Null;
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

// GotoTaskFunc's arguments (PSP layout). Size 0x8.
struct tGotoTaskData {
    tGotoTaskData() {}
    tGotoTaskData(const WScriptNullType& null)
    {
        TaskId = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int TaskId;
    /* 0x4 */ WScriptNullType Null;
};

// AdvanceToTaskFunc's arguments (PSP layout). Size 0x8.
struct tAdvanceToTaskData {
    tAdvanceToTaskData() {}
    tAdvanceToTaskData(const WScriptNullType& null)
    {
        TaskId = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int TaskId;
    /* 0x4 */ WScriptNullType Null;
};

// RiderInVolumeFunc's arguments (PSP layout). Size 0x8.
struct tRiderInVolumeData {
    tRiderInVolumeData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tRiderInVolumeData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// SetGamePathFunc's arguments (PSP layout). Size 0x8.
struct tSetGamePathData {
    tSetGamePathData() {}
    tSetGamePathData(const WScriptNullType& null)
    {
        Path = -1;
        Null = null;
    }

    /* 0x0 */ int Path;
    /* 0x4 */ WScriptNullType Null;
};

// SetGameModeFunc's arguments (PSP layout). Size 0xC.
struct tSetGameModeData {
    tSetGameModeData() {}
    tSetGameModeData(const WScriptNullType& null)
    {
        Mode = -1;
        Cmd = -1;
        Null = null;
    }

    /* 0x0 */ int Mode;
    /* 0x4 */ int Cmd;
    /* 0x8 */ WScriptNullType Null;
};

// SectionFunc's arguments (PSP layout). Size 0x10.
struct tSectionData {
    tSectionData() {}
    tSectionData(int location, int cmd, int mode, const WScriptNullType& null)
    {
        Location = location;
        Cmd = cmd;
        Mode = mode;
        Null = null;
    }

    /* 0x0 */ int Location;
    /* 0x4 */ int Cmd;
    /* 0x8 */ int Mode;
    /* 0xC */ WScriptNullType Null;
};

// IsGamePathFunc's arguments (PSP layout). Size 0x8.
struct tIsGamePathData {
    tIsGamePathData() {}
    tIsGamePathData(int value, const WScriptNullType& null)
    {
        Path = value;
        Null = null;
    }

    /* 0x0 */ int Path;
    /* 0x4 */ WScriptNullType Null;
};

// IsGameModeFunc's arguments (PSP layout). Size 0x8.
struct tIsGameModeData {
    tIsGameModeData() {}
    tIsGameModeData(int value, const WScriptNullType& null)
    {
        Mode = value;
        Null = null;
    }

    /* 0x0 */ int Mode;
    /* 0x4 */ WScriptNullType Null;
};

// IsGameEventFunc's arguments (PSP layout). Size 0x8.
struct tIsGameEventData {
    tIsGameEventData() {}
    tIsGameEventData(int value, const WScriptNullType& null)
    {
        Event = value;
        Null = null;
    }

    /* 0x0 */ int Event;
    /* 0x4 */ WScriptNullType Null;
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

// ProcessFunc's arguments (PSP layout). Size 0xC.
struct tProcessData {
    tProcessData() {}
    tProcessData(const WScriptNullType& null)
    {
        ProcessId = 0xFFFFFFFF;
        Cmd = 0;
        Null = null;
    }

    /* 0x0 */ unsigned int ProcessId;
    /* 0x4 */ int Cmd;
    /* 0x8 */ WScriptNullType Null;
};

// EndMissionFunc's arguments (PSP layout). Size 0x8.
struct tEndMissionData {
    tEndMissionData() {}
    tEndMissionData(const WScriptNullType& null)
    {
        MissionId = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int MissionId;
    /* 0x4 */ WScriptNullType Null;
};

// EndProcessFunc's arguments (PSP layout). Size 0x8.
struct tEndProcessData {
    tEndProcessData() {}
    tEndProcessData(const WScriptNullType& null)
    {
        ProcessId = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int ProcessId;
    /* 0x4 */ WScriptNullType Null;
};

// EndTaskFunc's arguments (PSP layout). Size 0x8.
struct tEndTaskData {
    tEndTaskData() {}
    tEndTaskData(const WScriptNullType& null)
    {
        ProcessId = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ unsigned int ProcessId;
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

// CurrentTrickFunc's arguments (PSP layout). Size 0x8.
struct tCurrentTrickData {
    tCurrentTrickData() {}
    tCurrentTrickData(const WScriptNullType& null)
    {
        Cmd = -1;
        Null = null;
    }

    /* 0x0 */ int Cmd;
    /* 0x4 */ WScriptNullType Null;
};

// UpdateDisplayPointsFunc's arguments (PSP layout). Size 0xC.
struct tUpdateDisplayPointsData {
    tUpdateDisplayPointsData() {}
    tUpdateDisplayPointsData(const WScriptNullType& null)
    {
        Points = 0;
        Goal = -1;
        Null = null;
    }

    /* 0x0 */ int Points;
    /* 0x4 */ int Goal;
    /* 0x8 */ WScriptNullType Null;
};

// UpdateDisplayCountFunc's arguments (PSP layout). Size 0xC.
struct tUpdateDisplayCountData {
    tUpdateDisplayCountData() {}
    tUpdateDisplayCountData(const WScriptNullType& null)
    {
        Count = 0;
        Max = 0;
        Null = null;
    }

    /* 0x0 */ int Count;
    /* 0x4 */ int Max;
    /* 0x8 */ WScriptNullType Null;
};

// UpdateDisplayTicksFunc's arguments (PSP layout). Size 0xC.
struct tUpdateDisplayTicksData {
    tUpdateDisplayTicksData() {}
    tUpdateDisplayTicksData(const WScriptNullType& null)
    {
        Ticks = 0;
        Dir = -1;
        Null = null;
    }

    /* 0x0 */ int Ticks;
    /* 0x4 */ int Dir;
    /* 0x8 */ WScriptNullType Null;
};

// PassthroughGateFunc's arguments (PSP layout). Size 0x8.
struct tPassthroughGateData {
    tPassthroughGateData() {}
    tPassthroughGateData(const WScriptNullType& null)
    {
        GateId = -1;
        Null = null;
    }

    /* 0x0 */ int GateId;
    /* 0x4 */ WScriptNullType Null;
};

// ReplayFunc's arguments (PSP layout). Size 0x8.
struct tReplayData {
    tReplayData() {}
    tReplayData(const WScriptNullType& null)
    {
        Cmd = -1;
        Null = null;
    }

    /* 0x0 */ int Cmd;
    /* 0x4 */ WScriptNullType Null;
};

// CameraFunc's arguments (PSP layout). Size 0xC.
struct tCameraData {
    tCameraData() {}
    tCameraData(const WScriptNullType& null)
    {
        Cmd = 0;
        Type = 0;
        Null = null;
    }

    /* 0x0 */ int Cmd;
    /* 0x4 */ int Type;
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

// MakeFenceFunc's arguments (PSP layout). Size 0x10.
struct tMakeFenceData {
    tMakeFenceData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeFenceData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        Flexibility = 0.5f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ float Flexibility;
    /* 0x0C */ WScriptNullType Null;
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

// MakeAnimDeltaFunc's arguments (PSP layout). Size 0x2C.
struct tMakeAnimDeltaData {
    tMakeAnimDeltaData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeAnimDeltaData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 1;
        Dir = 0;
        FromTime = -1.0f;
        ToTime = -1.0f;
        Speed = 30.0f;
        SpeedRange = 0.0f;
        StartTime = -1.0f;
        RandomStart = 0;
        ForceVisible = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ int Dir;
    /* 0x0C */ float FromTime;
    /* 0x10 */ float ToTime;
    /* 0x14 */ float Speed;
    /* 0x18 */ float SpeedRange;
    /* 0x1C */ float StartTime;
    /* 0x20 */ int RandomStart;
    /* 0x24 */ int ForceVisible;
    /* 0x28 */ WScriptNullType Null;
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

// MakeConveyorFunc's arguments (PSP layout). Size 0x34.
struct tMakeConveyorData {
    tMakeConveyorData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeConveyorData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Vel = 100.0f;
        UScroll = unknownDefaultFloat(0.0f);
        VScroll = unknownDefaultFloat(0.0f);
        Rotate0 = 0;
        Rotate1 = 0;
        Rotate2 = 0;
        Rotate3 = 0;
        Rotate4 = 0;
        Rotate5 = 0;
        Rotate6 = 0;
        Rotate7 = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ float Vel;
    /* 0x08 */ float UScroll;
    /* 0x0C */ float VScroll;
    /* 0x10 */ int Rotate0;
    /* 0x14 */ int Rotate1;
    /* 0x18 */ int Rotate2;
    /* 0x1C */ int Rotate3;
    /* 0x20 */ int Rotate4;
    /* 0x24 */ int Rotate5;
    /* 0x28 */ int Rotate6;
    /* 0x2C */ int Rotate7;
    /* 0x30 */ WScriptNullType Null;
};

// MakeCounterFunc's arguments (PSP layout). Size 0xC.
struct tMakeCounterData {
    tMakeCounterData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeCounterData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        StartCount = 3;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int StartCount;
    /* 0x08 */ WScriptNullType Null;
};

// MakeFloatingFunc's arguments (PSP layout). Size 0x20.
struct tMakeFloatingData {
    tMakeFloatingData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeFloatingData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        LSpring = 10.0f;
        LDamp = 10.0f;
        ASpring = 40.0f;
        ADamp = 10.0f;
        ForceScale = 0.2f;
        TorqueScale = 10.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ float LSpring;
    /* 0x08 */ float LDamp;
    /* 0x0C */ float ASpring;
    /* 0x10 */ float ADamp;
    /* 0x14 */ float ForceScale;
    /* 0x18 */ float TorqueScale;
    /* 0x1C */ WScriptNullType Null;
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

// UpdateDisplayTrickFunc's arguments (PSP layout): the parts of a trick name. Size 0x44.
struct tUpdateDisplayTrickData {
    tUpdateDisplayTrickData() {}
    tUpdateDisplayTrickData(int rail, int railSpin, int takeOff, int orient, int spin, int reps, int flip, int special, int postSpin, int uberGrind, int grab, int toLate, int lateGrab, int handPlant, int land, int press,
                            const WScriptNullType& null)
    {
        Rail = rail;
        RailSpin = railSpin;
        TakeOff = takeOff;
        Orient = orient;
        Spin = spin;
        Reps = reps;
        Flip = flip;
        Special = special;
        PostSpin = postSpin;
        UberGrind = uberGrind;
        Grab = grab;
        ToLate = toLate;
        LateGrab = lateGrab;
        HandPlant = handPlant;
        Land = land;
        Press = press;
        Null = null;
    }

    /* 0x0 */ int Rail;
    /* 0x4 */ int RailSpin;
    /* 0x8 */ int TakeOff;
    /* 0xC */ int Orient;
    /* 0x10 */ int Spin;
    /* 0x14 */ int Reps;
    /* 0x18 */ int Flip;
    /* 0x1C */ int Special;
    /* 0x20 */ int PostSpin;
    /* 0x24 */ int UberGrind;
    /* 0x28 */ int Grab;
    /* 0x2C */ int ToLate;
    /* 0x30 */ int LateGrab;
    /* 0x34 */ int HandPlant;
    /* 0x38 */ int Land;
    /* 0x3C */ int Press;
    /* 0x40 */ WScriptNullType Null;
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

// The arguments of TransportFunc and SetupMissionRiderFunc (PSP layout). Size 0x8.
struct tTransportData {
    tTransportData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tTransportData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ WScriptNullType Null;
};

// RiderActionFunc's arguments (PSP layout). Size 0x8.
struct tRiderActionData {
    tRiderActionData() {}
    tRiderActionData(const WScriptNullType& null)
    {
        Type = 0;
        Null = null;
    }

    /* 0x00 */ int Type;
    /* 0x04 */ WScriptNullType Null;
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

// RiderMetricFunc's arguments (PSP layout). Size 0x8.
struct tRiderMetricData {
    tRiderMetricData() {}
    tRiderMetricData(const WScriptNullType& null)
    {
        Cmd = -1;
        Null = null;
    }

    /* 0x00 */ int Cmd;
    /* 0x04 */ WScriptNullType Null;
};

// Crowd3dFunc's arguments (PSP layout). Size 0xC.
struct tCrowd3dData {
    tCrowd3dData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tCrowd3dData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Cmd = -1;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Cmd;
    /* 0x08 */ WScriptNullType Null;
};

// Crowd2dFunc's arguments (PSP layout). Size 0x14.
struct tCrowd2dData {
    tCrowd2dData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tCrowd2dData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Cmd = -1;
        Mesh = 0;
        Context = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Cmd;
    /* 0x08 */ int Mesh;
    /* 0x0C */ int Context;
    /* 0x10 */ WScriptNullType Null;
};

// UpdateDisplayHeightFunc's arguments (PSP layout). Size 0x8.
struct tUpdateDisplayHeightData {
    tUpdateDisplayHeightData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tUpdateDisplayHeightData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ WScriptNullType Null;
};

// RiderHeightFunc's arguments (no PSP layout). Size 0x8.
struct tRiderHeightData {
    tRiderHeightData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tRiderHeightData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ WScriptNullType Null;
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

// LightningFunc's arguments (PSP layout). Size 0x8.
struct tLightningData {
    tLightningData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tLightningData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ WScriptNullType Null;
};

// MiniAvalancheFunc's arguments (no PSP layout: the PSP's MiniAvalancheFunc is empty). Up to eight instances
// become nodes of avalanche Id. Size 0xC8.
struct tMiniAvalancheData {
    tMiniAvalancheData()
    {
        InstId[0].m_ID = 0xFFFFFFFF;
        InstId[1].m_ID = 0xFFFFFFFF;
        InstId[2].m_ID = 0xFFFFFFFF;
        InstId[3].m_ID = 0xFFFFFFFF;
        InstId[4].m_ID = 0xFFFFFFFF;
        InstId[5].m_ID = 0xFFFFFFFF;
        InstId[6].m_ID = 0xFFFFFFFF;
        InstId[7].m_ID = 0xFFFFFFFF;
    }
    tMiniAvalancheData(const WScriptNullType& null)
    {
        Id = 0;
        InstId[0].m_ID = 0xFFFFFFFF;
        InstId[1].m_ID = 0xFFFFFFFF;
        InstId[2].m_ID = 0xFFFFFFFF;
        InstId[3].m_ID = 0xFFFFFFFF;
        InstId[4].m_ID = 0xFFFFFFFF;
        InstId[5].m_ID = 0xFFFFFFFF;
        InstId[6].m_ID = 0xFFFFFFFF;
        InstId[7].m_ID = 0xFFFFFFFF;
        Type[0] = 0;
        Type[1] = 0;
        Type[2] = 0;
        Type[3] = 0;
        Type[4] = 0;
        Type[5] = 0;
        Type[6] = 0;
        Type[7] = 0;
        Life[0] = 10.0f;
        Life[1] = 10.0f;
        Life[2] = 10.0f;
        Life[3] = 10.0f;
        Life[4] = 10.0f;
        Life[5] = 10.0f;
        Life[6] = 10.0f;
        Life[7] = 10.0f;
        FadeIn[0] = unknownDefaultFloat(0.0f);
        FadeIn[1] = unknownDefaultFloat(0.0f);
        FadeIn[2] = unknownDefaultFloat(0.0f);
        FadeIn[3] = unknownDefaultFloat(0.0f);
        FadeIn[4] = unknownDefaultFloat(0.0f);
        FadeIn[5] = unknownDefaultFloat(0.0f);
        FadeIn[6] = unknownDefaultFloat(0.0f);
        FadeIn[7] = unknownDefaultFloat(0.0f);
        FadeOut[0] = 3.0f;
        FadeOut[1] = 3.0f;
        FadeOut[2] = 3.0f;
        FadeOut[3] = 3.0f;
        FadeOut[4] = 3.0f;
        FadeOut[5] = 3.0f;
        FadeOut[6] = 3.0f;
        FadeOut[7] = 3.0f;
        Speed[0] = 1.0f;
        Speed[1] = 1.0f;
        Speed[2] = 1.0f;
        Speed[3] = 1.0f;
        Speed[4] = 1.0f;
        Speed[5] = 1.0f;
        Speed[6] = 1.0f;
        Speed[7] = 1.0f;
        Null = null;
    }

    /* 0x00 */ int Id;
    /* 0x04 */ _tResourceID InstId[8]; // the plain base: retail builds no array constructor loop
    /* 0x24 */ int Type[8];
    /* 0x44 */ float Life[8]; // seconds
    /* 0x64 */ float FadeIn[8];
    /* 0x84 */ float FadeOut[8];
    /* 0xA4 */ float Speed[8];
    /* 0xC4 */ WScriptNullType Null;
};

// TriggerMiniAvalancheFunc's arguments (no PSP layout). Size 0x8.
struct tTriggerMiniAvalancheData {
    tTriggerMiniAvalancheData() {}
    tTriggerMiniAvalancheData(const WScriptNullType& null)
    {
        Id = 0;
        Null = null;
    }

    /* 0x00 */ int Id;
    /* 0x04 */ WScriptNullType Null;
};

// AddAvaSplineFunc's arguments (no PSP layout). Size 0x8.
struct tAddAvaSplineData {
    tAddAvaSplineData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddAvaSplineData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ WScriptNullType Null;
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

// MessageCenterFunc's arguments (PSP layout). Size 0xC.
struct tMessageCenterData {
    tMessageCenterData() {}
    tMessageCenterData(const WScriptNullType& null)
    {
        TitleId = 0;
        MsgId = 0;
        Null = null;
    }

    /* 0x00 */ unsigned int TitleId;
    /* 0x04 */ unsigned int MsgId;
    /* 0x08 */ WScriptNullType Null;
};

// DangerStartFunc's arguments (PSP layout). Size 0x10.
struct tDangerStartData {
    tDangerStartData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tDangerStartData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Radius = 1000.0f;
        Delay = 0.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ float Radius;
    /* 0x08 */ float Delay;
    /* 0x0C */ WScriptNullType Null;
};

// DangerEndFunc's arguments (PSP layout). Size 0x8.
struct tDangerEndData {
    tDangerEndData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tDangerEndData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ WScriptNullType Null;
};

// EnableDangerZoneFunc's arguments (PSP layout). Size 0xC.
struct tEnableDangerZoneData {
    tEnableDangerZoneData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tEnableDangerZoneData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Level = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Level;
    /* 0x08 */ WScriptNullType Null;
};

// DisableDangerZoneFunc's arguments (PSP layout). Size 0x8.
struct tDisableDangerZoneData {
    tDisableDangerZoneData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tDisableDangerZoneData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ WScriptNullType Null;
};

// AddRiderPositionFunc's arguments (PSP layout). Size 0x18.
struct tAddRiderPositionData {
    tAddRiderPositionData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddRiderPositionData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Being = -1;
        OffsetX = unknownDefaultFloat(0.0f);
        OffsetY = unknownDefaultFloat(0.0f);
        OffsetZ = unknownDefaultFloat(0.0f);
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Being; // the rider's index in cAI::Riders, or -1
    /* 0x08 */ float OffsetX;
    /* 0x0C */ float OffsetY;
    /* 0x10 */ float OffsetZ;
    /* 0x14 */ WScriptNullType Null;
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

// The checking function's arguments (CheckGateFunc; PSP layout of tCheckGateData). Size 0x10.
struct tCheckGateData {
    tCheckGateData()
    {
        InstId1.m_ID = 0xFFFFFFFF;
        InstId2.m_ID = 0xFFFFFFFF;
        InstId3.m_ID = 0xFFFFFFFF;
    }
    tCheckGateData(const WScriptNullType& null)
    {
        InstId1.m_ID = 0xFFFFFFFF;
        InstId2.m_ID = 0xFFFFFFFF;
        InstId3.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId1; // the gate before
    /* 0x04 */ tResourceID InstId2; // the gate checked
    /* 0x08 */ tResourceID InstId3; // the gate after
    /* 0x0C */ WScriptNullType Null;
};

// The instance a script argument names, or the script's own instance.
static inline tInstanceRecord* GetScriptInstance(const tResourceID& instId)
{
    return instId == tResourceID::Invalid() ? cWScriptMan::TheWScriptMan->Inst
                                            : cWorld::getTheWorld()->getInstanceResource(instId);
}

} // namespace ssx::online::ssx3::game

#endif /* WSCRIPT_WSCRIPTARGS_H */
