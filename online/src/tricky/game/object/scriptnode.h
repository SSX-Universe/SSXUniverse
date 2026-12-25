// Copied from SSX Tricky's decomp (object/scriptnode.h): changed only to run in SSX Online (// ONLINE:); the script file's records only.
#ifndef OBJECT_SCRIPTNODE_H
#define OBJECT_SCRIPTNODE_H

#include "common.h"

namespace ssx::online::tricky::game {
// Descriptive name: how each command of a script starts.
struct tScriptCommand {
    /* 0x00 */ int Type;
    /* 0x04 */ int Size;
};
// Descriptive names: what a script's command does (runCommand).
enum tScriptCommandType {
    kScript_MakeNode = 0,
    kScript_MakeCamera = 1,
    kScript_MakeEffect = 2,
    kScript_Signal = 3,
    kScript_Wait = 4,
    kScript_Check = 5,
    kScript_AddPoints = 6,
    kScript_RunScriptOnOther = 7,
    kScript_PlaySound = 8,
    kScript_SignalUnchecked = 9, // the same as kScript_Signal, but the script must have an instance
    kScript_Expire = 10,
    kScript_LoseFocus = 11,
    kScript_ResetRider = 13,
    kScript_TrickMultiplier = 14,
    kScript_BoostPowerUp = 15,
    kScript_TimeBonus = 16,
    kScript_SpeedBoost = 17,
    kScript_TrickBoost = 18,
    kScript_RunScript = 21, // for the same rider and hit
    kScript_ShakeCamera = 23,
    kScript_MoveRider = 24,
    kScript_AddRail = 25,
    kScript_RunScriptAlone = 26, // without them
};

// Descriptive names: what kScript_Check asks; the script ends if it isn't so.
enum tScriptCheck {
    kScriptCheck_Speed = 0,
    kScriptCheck_Random = 1,
    kScriptCheck_IsPlayer = 2,
    kScriptCheck_HasNoNode = 3, // no node drives the instance
};

// Descriptive names: how kScript_Check compares a speed or a random number with the command's limit.
enum tScriptLimit { kScriptLimit_AtMost = 0, kScriptLimit_AtLeast = 1 };

// The effects of kScript_MakeEffect.
enum tScriptEffect {
    kScriptEffect_Emitter = 0,
    kScriptEffect_SplinePath = 1,
    kScriptEffect_CollideEmitter = 2,
};

// Descriptive names: how an object of the course is tested for hits.
enum tIntersectMethod {
    kIntersect_Meshes = 1,
    kIntersect_Boxes = 2, // the boxes around its meshes
    kIntersect_SphereTrees = 3,
};

// Descriptive name: a command with numbers after its header. Which of them it reads, and as what, depends on its type.
struct tScriptArgCommand : tScriptCommand {
    union tArg {
        int Integer;
        float Real;
    };
    /* 0x08 */ tArg Args[3];
};
// Descriptive name: a script.
struct tScriptData {
    /* 0x00 */ int NumCommands;
    /* 0x04 */ union {
        int CommandsOffset; // resolved to a pointer
        ps2::ptr32<char> Commands;
    };
};
// A script that is found by its name (descriptive name). Size 0x18.
struct tNamedScript {
    /* 0x00 */ tScriptData Script;
    /* 0x08 */ char Name[0x10];
};
// Descriptive name: what the script file says about an instance.
struct tInstanceScripts {
    /* 0x00 */ float Mass; // 0 for an instance that can't be pushed
    /* 0x04 */ float Elasticity; // how much of a hit's speed it gives back
    /* 0x08 */ int Flags; // the tInstanceFlags it starts with, in the high half
    /* 0x0C */ int SurfaceType; // -1 for none
    /* 0x10 */ short Method; // a tIntersectMethod
    /* 0x12 */ short ModelIndex; // an index into cCourseData's SphereTrees or PolyModelMeshes
    /* 0x14 */ short Index;
};

// The packed sphere trees or collision meshes of one list (descriptive name). Size 0xC.
struct tPackedModels {
    /* 0x0 */ union {
        int DataOffset; // resolved to a pointer
        ps2::ptr32<char> Data;
    };
    /* 0x4 */ int Unknown4;
    /* 0x8 */ int Count;
};
// What the file gives a rail (descriptive name). Size 8.
struct tRailScript {
    /* 0x0 */ unsigned int Flags; // tRailFlags; the high half is what it starts with
    /* 0x4 */ int SurfaceType;
};
// Descriptive names: when each script of an instance runs.
enum tInstanceScriptEvent {
    kInstanceScript_OnFocus = 0, // the instance's part of the course comes into use
    kInstanceScript_OnCollide = 1, // a rider hits it
    kInstanceScript_OnLoseFocus = 2, // its part of the course goes out of use
    kInstanceScript_OnExpire = 3, // its node's time is over
    kInstanceScript_OnTrigger = 4, // the count, the timer or the points of its node are reached, or the ice breaks
};

// Descriptive name: the scripts of an instance.
struct tInstanceScriptRow {
    /* 0x0 */ int Scripts[7]; // one for each tInstanceScriptEvent, -1 for none
};
// The course's .ssf file (descriptive name).
struct tCourseScripts {
    /* 0x00 */ char Unknown00[4];
    /* 0x04 */ union {
        unsigned short Version; // 0x1500
        char Cookie[4];
    };
    /* 0x08 */ char Unknown08[8];
    /* 0x10 */ union {
        int IndicesOffset; // resolved to a pointer
        ps2::ptr32<tInstanceScriptRow> Indices; // tInstanceScripts' Index says which row an instance has
    };
    /* 0x14 */ int NumSphereTreeLists;
    /* 0x18 */ union {
        int SphereTreeListsOffset; // resolved to a pointer
        ps2::ptr32<tPackedModels> SphereTreeLists;
    };
    /* 0x1C */ int NumPolyModelLists;
    /* 0x20 */ union {
        int PolyModelListsOffset; // resolved to a pointer
        ps2::ptr32<tPackedModels> PolyModelLists;
    };
    /* 0x24 */ int NumScripts;
    /* 0x28 */ union {
        int ScriptsOffset; // resolved to a pointer
        ps2::ptr32<tScriptData> Scripts; // the commands follow the table
    };
    /* 0x2C */ int NumNamedScripts;
    /* 0x30 */ union {
        int NamedScriptsOffset; // resolved to a pointer
        ps2::ptr32<tNamedScript> NamedScripts;
    };
    /* 0x34 */ int Unknown34;
    /* 0x38 */ union {
        int InstanceScriptsOffset; // resolved to a pointer
        ps2::ptr32<tInstanceScripts> InstanceScripts;
    };
    /* 0x3C */ int NumInstances;
    /* 0x40 */ union {
        int InstanceIndicesOffset; // resolved to a pointer
        ps2::ptr32<int> InstanceIndices; // for each instance its entry in InstanceScripts
    };
    /* 0x44 */ int NumRails;
    /* 0x48 */ union {
        int RailsOffset; // resolved to a pointer
        ps2::ptr32<tRailScript> Rails;
    };
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_SCRIPTNODE_H */
