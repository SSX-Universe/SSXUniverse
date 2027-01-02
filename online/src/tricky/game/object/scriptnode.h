// Copied from SSX Tricky's decomp (object/scriptnode.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_SCRIPTNODE_H
#define OBJECT_SCRIPTNODE_H

#include "common.h"
#include "bx/bxobjnode.h"
#include "object/courseplay.h"
#include "object/instancerecord.h"
#include "replay/recordheader.h"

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

// ONLINE: whether it is something for the rider: points, a multiplier, a boost or time.
bool isGift(int command);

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
    /* 0x4 */ int Unknown4; // nothing reads it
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
    /* 0x00 */ char Unknown00[4]; // nothing reads it
    /* 0x04 */ union {
        unsigned short Version; // 0x1500
        char Cookie[4];
    };
    /* 0x08 */ char Unknown08[8]; // nothing reads it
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
    /* 0x34 */ int Unknown34; // nothing reads it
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

int getWScriptHeaderId(cCourseData* course, tInstanceRecord* inst, int index);
tScriptData* getWScriptScript(cCourseData* course, int script);

// Descriptive name: a named script by its index, 0 without scripts or for a negative index.
tScriptData* getNamedScript(cCourseData* course, int script);

// Descriptive name: the index of the script with a name, -1 without one.
int findNamedScript(cCourseData* course, const char* name);
// Descriptive name: ends the node that plays this script.
void stopScript(int script);

// Descriptive name: starts an instance's collision script, or tells the node that drives it of the hit.
void onInstanceCollide(tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
// Descriptive name: starts the script of this name, ending a node that plays it already.
void restartScript(const char* name);
// Descriptive name: ends the node that plays the script of this name.
void stopScript(const char* name);

// What a script node writes to the replay. Size 0xB0.
class cScriptNodeState : public cReplayRecordHeader {
public:

    /* 0x08 */ int CommandIndex; // the command that is next
    /* 0x0C */ int CommandOffset; // where it is in the script's commands
    /* 0x10 */ float Delay; // the seconds left of a wait
    /* 0x20 */ tCollideInfo Start; // the hit that started the script, if HasStart
    /* 0x60 */ tIntersectInfo End; // what was hit, if HasEnd
    /* 0xA0 */ int HasStart;
    /* 0xA4 */ int HasEnd;
};

// A node that runs a script.
class cScriptNode : public cBxSortObjNode, public cScriptNodeState {
public:
    cScriptNode(const int bucket, const char* name, cBoarder* rider, const tCollideInfo* start,
                const tIntersectInfo* end);
    cScriptNode(const int bucket, const int script, void* instance, cBoarder* rider, const tCollideInfo* start,
                const tIntersectInfo* end);
    cScriptNode(const int bucket, const int script, cBoarder* rider, const tCollideInfo* start,
                const tIntersectInfo* end);
    virtual ~cScriptNode();
    virtual void update();
    // Descriptive name: keeps the rider and copies of the hit that started the script.
    void setRider(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    // Descriptive name: counts the delay down, then runs commands until one has to wait or the script ends.
    void runCommands();
    // Descriptive name: runs the current command; 1 to go on, 0 to wait, -1 to end the script.
    int runCommand();
    // Descriptive name: makes the node a command asks for, in place of the one that drives the instance.
    void makeNode(tScriptArgCommand* command);
    // Descriptive name: makes the emitter or the spline path a command asks for.
    void makeEffect(tScriptArgCommand* command);
    // Descriptive name: the rider who set the script off.
    cBoarder* getRider() { return Rider; }
    // Descriptive name: starts a script on an instance, without a rider.
    static void startScript(int script, void* instance) { run(kBucket_Objects, script, instance, 0, 0, 0); }
    // ONLINE: makes a node and runs it as far as it goes at once, which the game does in the constructors: it may be gone then.
    static void run(const int bucket, const char* name, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    static void run(const int bucket, const int script, void* instance, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    static void run(const int bucket, const int script, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);

    /* 0xE0 */ tScriptData* Script;
    /* 0xE4 */ tInstanceRecord* Instance; // the instance the script runs on, 0 for none
    /* 0xE8 */ cBoarder* Rider;
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_SCRIPTNODE_H */
