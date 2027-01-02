// Copied from SSX (2000)'s decomp (object/scriptnode.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "object/scriptnode.h"
#include "object/animobject.h"
#include "object/counternode.h"
#include "object/railmannode.h"
#include "object/splinepathnode.h"
#include "ps2/tick.h"

namespace ssx::online::ssx1::game {
// ONLINE: how long a command has to be for what it does to be in it.
static int sizeOf(const tScriptArgCommand& command)
{
    enum { kHeader = sizeof(tScriptCommand), kOne = kHeader + 4, kTwo = kHeader + 8, kThree = kHeader + 12 };
    switch (command.Type) {
    case kScript_MakeNode:
        if (command.Size < kOne) {
            return kOne;
        }
        switch (command.Args[0].Integer) {
        case ATYPE_ROLLER: return sizeof(tMakeRollerData);
        case ATYPE_DEBOUNCE: return sizeof(tMakeDebounceData);
        case ATYPE_DEAD: return sizeof(tMakeDeadData);
        case ATYPE_COUNTER: return sizeof(tMakeCounterData);
        case ATYPE_BOOST: return sizeof(tMakeBoostData);
        case ATYPE_TIMER: return sizeof(tMakeTimerData);
        case ATYPE_RAIL: return sizeof(tMakeRailData);
        case ATYPE_LAPBOOST: return sizeof(tMakeLapBoostData);
        case ATYPE_RANDOMBOOST: return sizeof(tMakeRandomBoostData);
        case ATYPE_UVSCROLL: return sizeof(tMakeUVScrollData);
        case ATYPE_UVSCROLLTEXFLIP: return sizeof(tMakeUVScrollTexFlipData);
        case ATYPE_FLAG: return sizeof(tMakeFlagData);
        case ATYPE_CROWDBOX: return offsetof(tMakeCrowdBoxData, Type);
        case ATYPE_TEXFLIP: return sizeof(tMakeTexFlipData);
        case ATYPE_FENCE: return sizeof(tMakeFenceData);
        case ATYPE_PARTICLE: return sizeof(tMakeParticleData);
        case ATYPE_CRACKED: return sizeof(tMakeCrackedData);
        case ATYPE_ZBOOST: return sizeof(tMakeZBoostData);
        case ATYPE_MESHANIM: return offsetof(tMakeMeshAnimData, VelScale); // the files end there, and nothing reads it
        case ATYPE_TRICKTRIGGER: return sizeof(tMakeTrickTriggerData);
        case ATYPE_ANIMOBJECT: case ATYPE_ANIMDELTA: return sizeof(tAnimObjectData);
        case ATYPE_ANIMTEXFLIP: return sizeof(tAnimTexFlipData);
        case ATYPE_ANIMCOMBO: return sizeof(tAnimComboData);
        default: return kOne;
        }
    case kScript_Check:
        return kThree;
    case kScript_RunScriptOnOther:
        return kThree;
    case kScript_Signal: case kScript_SignalUnchecked:
        return kTwo;
    case kScript_ResetRider:
        return kHeader;
    case kScript_MakeEffect:
        if (command.Size < kOne) {
            return kOne;
        }
        switch (command.Args[0].Integer) {
        case kScriptEffect_Emitter: return sizeof(tMakeParticleData);
        case kScriptEffect_SplinePath: return sizeof(tSplinePathData);
        case kScriptEffect_CrowdBox: return sizeof(tMakeCrowdBoxData);
        default: return kOne;
        }
    case kScript_Wait: case kScript_AddPoints: case kScript_PlaySound: case kScript_Expire: case kScript_LoseFocus:
    case kScript_TrickMultiplier: case kScript_BoostPowerUp: case kScript_TimeBonus: case kScript_SpeedBoost: case kScript_TrickBoost:
        return kOne;
    }
    return kHeader;
}

bool isGift(int command)
{
    return command == kScript_AddPoints || command == kScript_TrickMultiplier || command == kScript_BoostPowerUp || command == kScript_TimeBonus
        || command == kScript_SpeedBoost || command == kScript_TrickBoost;
}

static bool needsRider(const tScriptArgCommand& command)
{
    switch (command.Type) {
    case kScript_AddPoints: case kScript_ResetRider: case kScript_TrickMultiplier: case kScript_BoostPowerUp: case kScript_TimeBonus:
    case kScript_SpeedBoost: case kScript_TrickBoost:
        return true;
    }
    return false;
}

static void runNew(cScriptNode* node)
{
    cCoursePlay::Playing->Deep++;
    node->runCommands();
    cCoursePlay::Playing->Deep--;
}

void cScriptNode::run(const int bucket, const int script, void* instance, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    runNew(new cScriptNode(bucket, script, instance, rider, start, end));
}

cScriptNode::cScriptNode(const int bucket, const int script, void* instance, cBoarder* rider,
                         const tCollideInfo* start, const tIntersectInfo* end)
    : cBxSortObjNode(bucket, ATYPE_SCRIPT)
{
    setRider(rider, start, end);
    Instance = static_cast<tInstanceRecord*>(instance);
    Script = getWScriptScript(&gCourseData, script);
    CommandOffset = 0;
    Delay = 0.0f;
    CommandIndex = 0;
}

// Keeps the rider and a copy of the hit that started the script; a missing part is cleared.
void cScriptNode::setRider(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    Rider = rider;
    HasStart = 0;
    HasEnd = 0;
    if (start) {
        memcpy(&Start, start, sizeof(Start));
        HasStart = 1;
    } else {
        Start = {};
    }
    if (end) {
        memcpy(&End, end, sizeof(End));
        HasEnd = 1;
    } else {
        End = {};
    }
}

cScriptNode::~cScriptNode()
{
}

void cScriptNode::update()
{
    if (!tickFrame60()) { // PORT: scripts keep the original's 60 steps a second (ps2/tick.h)
        return;
    }
    runCommands();
}

// Starts the collision script of an instance, or tells the node that drives it about the collision.
void onInstanceCollide(tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    if (activeNode(inst) == 0 || activeNode(inst)->isIdle()) {
        int script = getWScriptHeaderId(&gCourseData, inst, kInstanceScript_OnCollide);
        if (script != -1) {
            cScriptNode::run(kBucket_Objects, script, inst, rider, start, end);
        }
    } else {
        activeNode(inst)->onCollide(rider, start, end);
    }
}

// Counts the delay down, then runs the script's commands until one has to wait or the script ends; then deletes the node.
void cScriptNode::runCommands()
{
    if (Delay > 0.0f) {
        Delay -= 1.0f / 60.0f;
        if (Delay >= 0.0f) {
            return;
        }
        Delay = 0.0f;
    }
    if (Script == 0 || !(CommandIndex < Script->NumCommands)) {
        delete this;
        return;
    }
    while (CommandIndex < Script->NumCommands) {
        int result = runCommand();
        if (result == 0) {
            CommandOffset += cCoursePlay::Playing->getCommand(Script, CommandOffset)->Size;
            CommandIndex++;
            break;
        }
        if (result == -1) {
            delete this;
            return;
        }
        CommandOffset += cCoursePlay::Playing->getCommand(Script, CommandOffset)->Size;
        CommandIndex++;
    }
    if (CommandIndex < Script->NumCommands) {
        return;
    }
    delete this;
}

// ONLINE: the instance that a command names by its part of the course and its place there, 0 where there is none.
static tInstanceRecord* getOther(const tScriptArgCommand* command)
{
    int section = command->Args[0].Integer;
    int index = command->Args[1].Integer;
    if (section < 0 || section > 0xFFFF || index < 0 || index > 0xFFFF) {
        return 0;
    }
    tInstanceId id;
    id.Section = static_cast<unsigned short>(section);
    id.Index = static_cast<unsigned short>(index);
    return findCourseInstance(&gCourseData, id);
}

// Runs the current command. Returns 1 to go on with the next one, 0 to wait and -1 to end the script.
int cScriptNode::runCommand()
{
    tScriptArgCommand* command = cCoursePlay::Playing->getCommand(Script, CommandOffset);
    // ONLINE: nothing has checked the file's commands, and a rider may be needed who isn't there.
    if (!command || !cCoursePlay::Playing->mayRun() || command->Size < sizeOf(*command)) {
        return -1;
    }
    if (!Rider && needsRider(*command)) {
        return 1;
    }
    if (cCoursePlay::Playing->OnlyGives && !isGift(command->Type) && !(command->Type == kScript_MakeEffect && Rider && !Rider->IsComputer)) { // ONLINE
        return 1;
    }
    switch (command->Type) {
    case kScript_MakeNode:
        if (Instance) {
            makeNode(command);
        }
        break;
    case kScript_MakeEffect:
        makeEffect(command);
        break;
    case kScript_Signal:
    case kScript_SignalUnchecked: {
        if (Instance == 0) {
            break;
        }
        cControllerNode* node = activeNode(Instance);
        if (node) {
            node->signal(command->Args[0].Integer, command->Args[1].Real);
        }
        break;
    }
    case kScript_Expire:
        if (Instance) {
            cControllerNode* node = activeNode(Instance);
            if (node) {
                if (command->Args[0].Integer == 0) {
                    node->expire(false);
                } else if (command->Args[0].Integer == 1) {
                    node->expire(true);
                }
            }
        }
        return 1;
    case kScript_LoseFocus:
        if (Instance) {
            cControllerNode* node = activeNode(Instance);
            if (node && command->Args[0].Integer == 0) {
                node->loseFocus();
            }
        }
        break;
    case kScript_Wait:
        Delay = command->Args[0].Real;
        return 0;
    case kScript_Check:
        switch (command->Args[0].Integer) {
        case kScriptCheck_Speed:
            if (Rider) {
                float speed = ~Rider->Velocity;
                // Only the lower limit is turned from km/h into cm/s.
                if (command->Args[1].Integer == kScriptLimit_AtMost) {
                    if (speed > command->Args[2].Real) {
                        return -1;
                    }
                } else if (command->Args[1].Integer == kScriptLimit_AtLeast) {
                    if (speed < command->Args[2].Real * 27.777777f) {
                        return -1;
                    }
                }
            }
            break;
        case kScriptCheck_Random:
            if (command->Args[1].Integer == kScriptLimit_AtMost) {
                if (AIfrand(0.0f, 1.0f) > command->Args[2].Real) {
                    return -1;
                }
            } else if (command->Args[1].Integer == kScriptLimit_AtLeast) {
                if (AIfrand(0.0f, 1.0f) < command->Args[2].Real) {
                    return -1;
                }
                return 1;
            }
            break;
        }
        break;
    case kScript_AddPoints:
        Rider->give(tGift::kPoints, static_cast<float>(command->Args[0].Integer));
        break;
    case kScript_RunScriptOnOther: {
        tInstanceRecord* other = getOther(command);
        if (other) {
            const tCollideInfo* start = HasStart ? &Start : 0;
            const tIntersectInfo* end = HasEnd ? &End : 0;
            cScriptNode::run(kBucket_Objects, command->Args[2].Integer, other, Rider, start, end);
        }
        break;
    }
    case kScript_PlaySound:
        if (Instance) {
            cCoursePlay::Playing->Ground->worldSound(Instance, command->Args[0].Integer);
        }
        break;
    case kScript_ResetRider:
        Rider->give(tGift::kReset, 0.0f);
        break;
    case kScript_TrickMultiplier:
        Rider->give(tGift::kMultiplier, command->Args[0].Real);
        break;
    case kScript_BoostPowerUp:
        Rider->give(tGift::kBoost, command->Args[0].Real);
        break;
    case kScript_TimeBonus:
        Rider->give(tGift::kTime, command->Args[0].Real);
        break;
    case kScript_SpeedBoost:
        Rider->give(tGift::kSpeedBoost, command->Args[0].Real);
        break;
    case kScript_TrickBoost:
        Rider->give(tGift::kTrickBoost, command->Args[0].Real);
        break;
    }
    return 1;
}

// Makes the node a command asks for on the script's instance, in place of the one that drives it now.
void cScriptNode::makeNode(tScriptArgCommand* command)
{
    cControllerNode* node = activeNode(Instance);
    const tCollideInfo* start = HasStart ? &Start : 0;
    const int started = start != 0; // ONLINE: rather than the pointer
    if (node) {
        if (node->ObjNodeType == ATYPE_DEAD) {
            return;
        }
        if (node->isIdle()) {
            if (node->isType(command->Args[0].Integer)) {
                node->wakeUp();
                return;
            }
        } else if (node->isType(command->Args[0].Integer)) {
            return;
        }
        delete node;
    }
    switch (command->Args[0].Integer) {
    case ATYPE_ROLLER:
        new
            cRollerNode(kBucket_Objects, Instance, Rider, &Start, &End, ps2_ptr_cast<tMakeRollerData*>(command));
        break;
    case ATYPE_DEBOUNCE:
        new
            cDebounceNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeDebounceData*>(command));
        break;
    case ATYPE_ANIMOBJECT:
        new
            cAnimObjectNode(kBucket_Objects, ATYPE_ANIMOBJECT, Instance, ps2_ptr_cast<tAnimObjectData*>(command),
                            started, 1);
        break;
    case ATYPE_ANIMDELTA:
        new
            cAnimDeltaNode(kBucket_Objects, Instance, ps2_ptr_cast<tAnimObjectData*>(command), started);
        break;
    case ATYPE_ANIMCOMBO:
        new
            cAnimComboNode(kBucket_Objects, Instance, ps2_ptr_cast<tAnimObjectData*>(command), started);
        break;
    case ATYPE_DEAD:
        makeDead(Instance, ps2_ptr_cast<tMakeDeadData*>(command));
        break;
    case ATYPE_COUNTER:
        new
            cCounterNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeCounterData*>(command));
        break;
    case ATYPE_BOOST:
        new
            cBoostNode(kBucket_Objects, ATYPE_BOOST, Instance, ps2_ptr_cast<tMakeBoostData*>(command));
        break;
    case ATYPE_TIMER:
        new cTimerNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeTimerData*>(command));
        break;
    case ATYPE_CRACKED:
        new
            cCrackedNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeCrackedData*>(command), &Start);
        break;
    case ATYPE_ZBOOST:
        new cZBoostNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeZBoostData*>(command));
        break;
    case ATYPE_MESHANIM:
        new
            cMeshAnimNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeMeshAnimData*>(command), start);
        break;
    case ATYPE_TRICKTRIGGER:
        if (Rider) {
            new
                cTrickTriggerNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeTrickTriggerData*>(command),
                                  Rider);
        }
        break;
    case ATYPE_PARTICLE:
        new cParticleNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeParticleData*>(command));
        break;
    case ATYPE_LAPBOOST:
        new cLapBoostNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeLapBoostData*>(command));
        break;
    case ATYPE_RANDOMBOOST:
        new cRandomBoostNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeRandomBoostData*>(command));
        break;
    case ATYPE_RAIL:
        new cRailNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeRailData*>(command));
        break;
    case ATYPE_ANIMTEXFLIP:
        new cAnimTexFlipNode(kBucket_Objects, Instance, ps2_ptr_cast<tAnimObjectData*>(command), started);
        break;
    case ATYPE_UVSCROLL:
        new cUVScrollNode(kBucket_Objects, ATYPE_UVSCROLL, Instance, ps2_ptr_cast<tMakeUVScrollData*>(command));
        break;
    case ATYPE_UVSCROLLTEXFLIP:
        new cUVScrollTexFlipNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeUVScrollTexFlipData*>(command));
        break;
    case ATYPE_TEXFLIP:
        new cTexFlipNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeTexFlipData*>(command));
        break;
    case ATYPE_FENCE:
        new cFenceNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeFenceData*>(command), &Start);
        break;
    case ATYPE_FLAG:
        new cFlagNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeFlagData*>(command));
        break;
    case ATYPE_CROWDBOX:
        new cCrowdBoxNode(kBucket_Objects, Instance, ps2_ptr_cast<tMakeCrowdBoxData*>(command));
        break;
    }
}

// Makes the emitter or the spline path a command asks for.
void cScriptNode::makeEffect(tScriptArgCommand* command)
{
    if (!Instance || (activeNode(Instance) && activeNode(Instance)->ObjNodeType == ATYPE_DEAD)) {
        return;
    }
    switch (command->Args[0].Integer) {
    case kScriptEffect_Emitter:
        new cEmitterNode(kBucket_Emitters, Instance, ps2_ptr_cast<tMakeParticleData*>(command));
        break;
    case kScriptEffect_CrowdBox:
        if (activeNode(Instance)) {
            activeNode(Instance)->addScriptData(ps2_ptr_cast<tMakeNodeData*>(command));
        }
        break;
    case kScriptEffect_SplinePath: {
        const tSplinePathData* data = ps2_ptr_cast<tSplinePathData*>(command);
        if (cSplinePathNode::canMake(data)) { // ONLINE: the game only asks for a path that isn't -1
            new cSplinePathNode(kBucket_Objects, Instance, data);
        }
        break;
    }
    }
}

} // namespace ssx::online::ssx1::game
