// Copied from SSX 3 (the decomp's src/wscript/wscriptfunc.cpp).
#include "common.h"
#include "camera/camera.h"
#include "object/meshanimnode.h"
#include "object/debouncenode.h"
#include "object/animdelta.h"
#include "object/animcombo.h"
#include "object/animteeter.h"
#include "object/conveyornode.h"
#include "object/counternode.h"
#include "object/floatingnode.h"
#include "object/animobject.h"
#include "object/boostnode.h"
#include "util/objectinterface.h"
#include "object/flagnode.h"
#include "object/flexbridgenode.h"
#include "wscript/wscriptargs.h"
#include "object/particlenode.h"
#include "object/splinemodifier.h"
#include "object/modifierblock.h"
#include "object/physicsmodifier.h"
#include "outside.h"
#include "ssx/core/log.h"
#include "ai/rider.h"
#include "ai/player.h"
#include "luno/lunotable.h"
#include "wscript/wscriptman.h"
#include "wscript/wscriptprocess.h"
#include "object/railmannode.h"
#include "object/instancenode.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "ai/riderhandler.h"
#include "ai/trickname.h"
#include "bx/bxutil.h"
#include "main/sectionman.h"
#include "main/crowdman2d.h"
#include "object/crowdman3d.h"
#include "visualfx/avalanche.h"
#include "visualfx/worldlightman.h"
#include "render/screentint.h"
#include "ai/dangerman.h"
#include "object/floatrailnode.h"
#include "object/springrailnode.h"
#include "object/movenode.h"

namespace ssx::online::ssx3::game {

// The script functions that give a moving instance a particle effect, a position, a parent or child, a spline,
// a texture scroll or flip, or a boost (PSP names and file order: they follow AddRollerFunc). The PSP build stubs
// out MakeParticleFunc and AddParticleFunc.

// Whether a particle effect at pos is worth making (no source name; see docs/unnamed_symbols.md): always while a
// NIS plays (the PSP's cSSXScriptEngine::IsNISActive), otherwise only within 300 m of a player or mission rider.
static inline bool func_unknownParticleInRange(const t4Vector& pos)
{
    bool nisActive = ScriptEngine->mPlayingNISList != keNISList_Num; // cSSXScriptEngine::IsNISActive
    if (nisActive) {
        return true;
    }
    int count = SSXApp->getGame()->getAI()->NumberOfPlayersAllocated;
    for (int i = 0; i < count; i++) {
        if (~(pos - SSXApp->getGame()->getAI()->Players[i]->getPosition()) < 30000.0f) {
            return true;
        }
    }
    count = SSXApp->getGame()->getAI()->NumberOfMissionRidersLoaded;
    for (int i = 0; i < count; i++) {
        if (~(pos - SSXApp->getGame()->getAI()->MissionRiders[i]->getPosition()) < 30000.0f) {
            return true;
        }
    }
    return false;
}

// .data
// GetScriptSectionMode's sModes (eSectionManMode values; main/sectionman.h is included further down), which the
// C++ build defines inside that inline.
int D_00445E40[8] = {2, 3, 4, 5, 1, 1, 1, 0};
// Not referenced by any code (purpose unknown).
int D_00445E60[4] = {0x3C, 0x3D, 0x3E, 0};
unsigned int D_00445E70[10] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1};
unsigned int D_00445E98[14] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1, 0x2, 0x2, 0x2, 0x1};
unsigned int D_00445ED0[10] = {0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x2, 0x2};
unsigned int D_00445EF8[12] = {0x1, 0x2, 0x2, 0x2, 0x1, 0x1, 0x1, 0x1, 0x1, 0x1, 0x1, 0x1};
unsigned int D_00445F28[8] = {0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x0};
unsigned int D_00445F48[10] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1};
unsigned int D_00445F70[8] = {0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2};
unsigned int D_00445F90[4] = {0x1, 0x1, 0x1, 0x0};
unsigned int D_00445FA0[4] = {0x1, 0x1, 0x2, 0x2};
unsigned int D_00445FB0[4] = {0x1, 0x2, 0x1, 0x1};
unsigned int D_00445FC0[26] = {0x1, 0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1};
unsigned int D_00446028[4] = {0x1, 0x1, 0x2, 0x0};
unsigned int D_00446038[10] = {0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1, 0x0};
unsigned int D_00446060[16] = {0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1, 0x0};
unsigned int D_004460A0[4] = {0x1, 0x2, 0x2, 0x2};
unsigned int D_004460B0[56] = {0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1, 0x2, 0x1, 0x2, 0x1, 0x0};
unsigned int D_00446190[6] = {0x1, 0x1, 0x2, 0x2, 0x2, 0x0};
unsigned int D_004461A8[6] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2};
unsigned int D_004461C0[6] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2};
unsigned int D_004461D8[12] = {0x1, 0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x1, 0x2, 0x2, 0x0};
unsigned int D_00446208[12] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1};
unsigned int D_00446238[12] = {0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2};
unsigned int D_00446268[6] = {0x1, 0x1, 0x1, 0x1, 0x2, 0x0};
unsigned int D_00446280[8] = {0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2};
unsigned int D_004462A0[56] = {0x1, 0x1, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x1, 0x1, 0x2, 0x1, 0x2, 0x1, 0x0};

int checkActiveNode(cInstanceNode* node, int type, void* data)
{
    if (node->isType(ATYPE_FENCE)) {
        return 1;
    }
    if (node->isType(ATYPE_DEAD)) {
        return 1;
    }
    if (node->isType(ATYPE_DEADFADE)) {
        return 1;
    }
    if (node->isType(type)) {
        node->makeActive();
        return 1;
    }

    tInstanceRecord* instance = node->Instance;
    switch (type) {
    case ATYPE_PARTICLE:
        instance->m_pActiveNode = 0;
        new cParticleNode(1, instance, static_cast<tMakeParticleData*>(data), node);
        return -1;
    case ATYPE_MESHANIM:
        instance->m_pActiveNode = 0;
        new cMeshAnimNode(1, instance, static_cast<tMakeMeshAnimData*>(data),
                                                       cWScriptMan::TheWScriptMan->CollideInfo, node);
        return -1;
    case ATYPE_DEBOUNCE:
        instance->m_pActiveNode = 0;
        new cDebounceNode(1, instance, static_cast<tMakeDebounceData*>(data), node);
        return -1;
    case ATYPE_DEADFADE:
        instance->m_pActiveNode = 0;
        new cDeadFadeNode(1, instance, static_cast<tMakeDeadFadeData*>(data), node);
        return -1;
    default:
        delete node;
        return 0;
    }
}

// Gives an instance (the argument's, or the script's own) its AnimDelta behaviour.
luno::cLunoVar MakeAnimDeltaFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeAnimDeltaData init = tMakeAnimDeltaData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeAnimDeltaData data;
    tMakeAnimDeltaData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 2, params)) {
        return luno::gLunoNil;
    }
    new cAnimDeltaNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its AnimCombo behaviour.
luno::cLunoVar MakeAnimComboFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeAnimComboData init = tMakeAnimComboData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarInt};
    tMakeAnimComboData data;
    tMakeAnimComboData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 3, params)) {
        return luno::gLunoNil;
    }
    new cAnimComboNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its AnimTeeter behaviour.
luno::cLunoVar MakeAnimTeeterFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeAnimTeeterData init = tMakeAnimTeeterData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarFloat, luno::kLunoVarFloat};
    tMakeAnimTeeterData data;
    tMakeAnimTeeterData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 4, params)) {
        return luno::gLunoNil;
    }
    new cAnimTeeterNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Conveyor behaviour.
luno::cLunoVar MakeConveyorFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeConveyorData init = tMakeConveyorData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeConveyorData data;
    tMakeConveyorData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 15, params)) {
        return luno::gLunoNil;
    }
    new cConveyorNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Counter behaviour.
luno::cLunoVar MakeCounterFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeCounterData init = tMakeCounterData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeCounterData data;
    tMakeCounterData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 7, params)) {
        return luno::gLunoNil;
    }
    new cCounterNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Floating behaviour.
luno::cLunoVar MakeFloatingFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeFloatingData init = tMakeFloatingData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tMakeFloatingData data;
    tMakeFloatingData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 14, params)) {
        return luno::gLunoNil;
    }
    new cFloatingNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its AnimObject behaviour.
luno::cLunoVar MakeAnimObjectFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeAnimObjectData init = tMakeAnimObjectData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeAnimObjectData data;
    tMakeAnimObjectData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 1, params)) {
        return luno::gLunoNil;
    }
    new cAnimObjectNode(1, ATYPE_ANIMOBJECT, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Boost behaviour.
luno::cLunoVar MakeBoostFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeBoostData init = tMakeBoostData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tMakeBoostData data;
    tMakeBoostData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 8, params)) {
        return luno::gLunoNil;
    }
    new cBoostNode(1, ATYPE_BOOST, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Object behaviour.
luno::cLunoVar MakeObjectFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeObjectData init = tMakeObjectData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeObjectData data;
    tMakeObjectData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 17, params)) {
        return luno::gLunoNil;
    }
    new cObjectNode(1, inst, params->Solid, params->ForceVisible != 0);
    return luno::gLunoNil;
}

void makeDead(tInstanceRecord* instance, const tMakeDeadData* data)
{
    switch (data->Type) {
    case 1:
        if (instance->m_pActiveNode) {
            if (instance->m_pActiveNode->ObjNodeType == ATYPE_DEAD) {
                return;
            }
            delete instance->m_pActiveNode;
        }
        instance->m_iFlags &= 0xFFFF0300;
        instance->m_iFlags |= instance->m_iFlags >> 16;
        instance->m_iFlags |= 2;
        break;
    case 0:
        if (instance->m_pActiveNode) {
            if (instance->m_pActiveNode->ObjNodeType == ATYPE_DEAD) {
                return;
            }
            delete instance->m_pActiveNode;
        }
        new cDeadNode(instance);
        break;
    case 3:
        if (instance->m_pActiveNode) {
            if (instance->m_pActiveNode->ObjNodeType == ATYPE_DEAD ||
                instance->m_pActiveNode->ObjNodeType == ATYPE_RESTORE) {
                return;
            }
            delete instance->m_pActiveNode;
        }
        new cRestoreNode(instance);
        break;
    }
}

// Gives an instance (the argument's, or the script's own) its Dead behaviour.
luno::cLunoVar MakeDeadFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeDeadData init = tMakeDeadData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeDeadData data;
    tMakeDeadData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode == 0 || !checkActiveNode(inst->m_pActiveNode, 6, params)) {
        makeDead(inst, params);
    }
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its DeadFade behaviour.
luno::cLunoVar MakeDeadFadeFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeDeadFadeData init = tMakeDeadFadeData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tMakeDeadFadeData data;
    tMakeDeadFadeData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 22, params)) {
        return luno::gLunoNil;
    }
    new cDeadFadeNode(1, inst, params, 0);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Debounce behaviour.
luno::cLunoVar MakeDebounceFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeDebounceData init = tMakeDebounceData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeDebounceData data;
    tMakeDebounceData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 0, params)) {
        return luno::gLunoNil;
    }
    new cDebounceNode(1, inst, params, 0);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Flag behaviour.
luno::cLunoVar MakeFlagFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeFlagData init = tMakeFlagData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarInt};
    tMakeFlagData data;
    tMakeFlagData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 10, params)) {
        return luno::gLunoNil;
    }
    new cFlagNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its Fence behaviour.
luno::cLunoVar MakeFenceFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeFenceData init = tMakeFenceData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat};
    tMakeFenceData data;
    tMakeFenceData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 9, params)) {
        return luno::gLunoNil;
    }
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its FlexBridge behaviour.
luno::cLunoVar MakeFlexBridgeFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeFlexBridgeData init = tMakeFlexBridgeData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt};
    tMakeFlexBridgeData data;
    tMakeFlexBridgeData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 5, params)) {
        return luno::gLunoNil;
    }
    new cFlexBridgeNode(1, inst, params);
    return luno::gLunoNil;
}

// Gives an instance (the argument's, or the script's own) its MeshAnim behaviour.
luno::cLunoVar MakeMeshAnimFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeMeshAnimData init = tMakeMeshAnimData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeMeshAnimData data;
    tMakeMeshAnimData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0 && checkActiveNode(inst->m_pActiveNode, 11, params)) {
        return luno::gLunoNil;
    }
    new cMeshAnimNode(1, inst, params, cWScriptMan::TheWScriptMan->CollideInfo, 0);
    return luno::gLunoNil;
}

// Gives a moving instance a roller, with the script's current intersection and collision info.
luno::cLunoVar AddRollerFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddRollerData init = tAddRollerData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat,
                                                luno::kLunoVarFloat, luno::kLunoVarInt};
    tAddRollerData data;
    tAddRollerData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node != 0 && node->isMoveNode()) {
        node->addRoller(*params, cWScriptMan::TheWScriptMan->IntersectInfo, cWScriptMan::TheWScriptMan->CollideInfo);
    }
    return luno::gLunoNil;
}

// Makes the instance a particle emitter. The node keeps the data, so it is allocated.
luno::cLunoVar MakeParticleFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeParticleData init = tMakeParticleData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarNil};
    tMakeParticleData* params = new tMakeParticleData;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        delete params;
        return luno::gLunoNil;
    }
    if (inst->m_pActiveNode != 0) {
        int result = checkActiveNode(inst->m_pActiveNode, ATYPE_PARTICLE, params);
        if (result != 0) {
            if (result > 0) {
                delete params;
            }
            return luno::gLunoNil;
        }
    }
    if (params->LifeR > params->Life) {
        params->LifeR = params->Life;
    }
    new cParticleNode(1, inst, params, 0);
    return luno::gLunoNil;
}

// Puts a moving instance at a rider, offset in the rider's frame.
luno::cLunoVar AddRiderPositionFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddRiderPositionData init = tAddRiderPositionData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarFloat,
                                                luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarNil};
    tAddRiderPositionData data;
    tAddRiderPositionData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node != 0 && node->isMoveNode() && params->Being != -1) {
        t4Vector position =
            static_cast<cBeing*>(SSXApp->getGame()->getAI()->Riders[params->Being])->getPosition();
        position += static_cast<cBeing*>(SSXApp->getGame()->getAI()->Riders[params->Being])->getTransform() *
                    t4Vector(params->OffsetX, params->OffsetY, params->OffsetZ, 0.0f);
        node->addPosition(position);
    }
    return luno::gLunoNil;
}

// Attaches a moving instance to a mesh of another (living) instance.
luno::cLunoVar AddParentFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddParentData init = tAddParentData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarInt,
                                                luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tAddParentData data;
    tAddParentData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (params->ParentId != tResourceID::Invalid()) {
        tInstanceRecord* parent = cWorld::getTheWorld()->getInstanceResource(params->ParentId);
        cInstanceNode* parentNode = parent != 0 ? parent->m_pActiveNode.get() : 0;
        if (parentNode != 0 && !parentNode->isType(ATYPE_DEAD)) {
            cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
            if (node != 0 && node->isMoveNode()) {
                tInstanceRecord* parentInst = parentNode->Instance;
                node->addParent(parentInst, params->Mesh,
                                t4Vector(params->OffsetX, params->OffsetY, params->OffsetZ, 0.0f));
            }
        }
    }
    return luno::gLunoNil;
}

// Attaches another moving instance to a mesh of this (living) one.
luno::cLunoVar AddChildFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddChildData init = tAddChildData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarInt,
                                                luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tAddChildData data;
    tAddChildData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (params->ChildId != tResourceID::Invalid()) {
        cInstanceNode* parentNode = inst->m_pActiveNode;
        if (parentNode != 0 && !parentNode->isType(ATYPE_DEAD)) {
            tInstanceRecord* child = cWorld::getTheWorld()->getInstanceResource(params->ChildId);
            cMoveNode* node = static_cast<cMoveNode*>(child != 0 ? child->m_pActiveNode.get() : 0);
            if (node != 0 && node->isMoveNode()) {
                tInstanceRecord* parentInst = parentNode->Instance;
                node->addParent(parentInst, params->Mesh,
                                t4Vector(params->OffsetX, params->OffsetY, params->OffsetZ, 0.0f));
            }
        }
    }
    return luno::gLunoNil;
}

// Moves a moving instance along a spline.
luno::cLunoVar AddSplineFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddSplineData init = tAddSplineData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarInt,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarNil};
    tAddSplineData data;
    tAddSplineData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (params->SplineId != tResourceID::Invalid()) {
        cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
        if (node != 0 && node->isMoveNode()) {
            node->addSpline(*params);
        }
    }
    return luno::gLunoNil;
}

// Moves copies of a moving instance's model along a spline.
luno::cLunoVar AddMultiSplineFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddMultiSplineData init = tAddMultiSplineData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,   luno::kLunoVarInt};
    tAddMultiSplineData data;
    tAddMultiSplineData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (params->SplineId != tResourceID::Invalid()) {
        cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
        if (node != 0 && node->isMoveNode()) {
            node->addSpline(*params);
        }
    }
    return luno::gLunoNil;
}

// Scrolls a moving instance's texture.
luno::cLunoVar AddUVScrollFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddUVScrollData init = tAddUVScrollData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tAddUVScrollData data;
    tAddUVScrollData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node != 0 && node->isMoveNode()) {
        node->addUVScroll(*params);
    }
    return luno::gLunoNil;
}

// Flips through a moving instance's textures.
luno::cLunoVar AddTexFlipFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddTexFlipData init = tAddTexFlipData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt,   luno::kLunoVarInt,
                                                luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarNil};
    tAddTexFlipData data;
    tAddTexFlipData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node != 0 && node->isMoveNode()) {
        node->addTexFlip(*params);
    }
    return luno::gLunoNil;
}

// Makes a moving instance a boost pad.
luno::cLunoVar AddBoostFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddBoostData init = tAddBoostData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarFloat,
                                                luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
                                                luno::kLunoVarFloat, luno::kLunoVarFloat};
    tAddBoostData data;
    tAddBoostData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node != 0 && node->isMoveNode()) {
        node->addBoost(*params);
    }
    return luno::gLunoNil;
}

// Gives an instance a particle effect when it is near enough to be seen (a moving instance gets a particle
// modifier, a still one a particle node). The effect keeps the data, so it is allocated.
luno::cLunoVar AddParticleFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddParticleData init = tAddParticleData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt,   luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarInt,   luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarNil};
    tAddParticleData* params = new tAddParticleData;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->LifeR > params->Life) {
        params->LifeR = params->Life;
    }
    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node != 0) {
        if (node->isMoveNode()) {
            t4Vector position = node->getRootTransform()->getOffset();
            if (func_unknownParticleInRange(position)) {
                node->addParticle(params);
                return luno::gLunoNil;
            }
        }
    } else {
        t4Vector position = inst->m_fmTransform.getOffset();
        if (func_unknownParticleInRange(position)) {
            new cParticleNode(1, inst, static_cast<tMakeParticleData*>(params), 0);
            return luno::gLunoNil;
        }
    }
    delete params;
    return luno::gLunoNil;
}

void setGamePath(int path);
bool isGamePath(unsigned int path);
bool isGameMode(unsigned int mode);
bool isGameEvent(unsigned int gameEvent);

// The rider that the running script is for.
static inline cRider* GetRider(int being)
{
    cBeing* rider = SSXApp->getGame()->AI->getRider(being);
    return static_cast<cRider*>(rider);
}

static inline cRider* GetScriptRider() { return GetRider(cWScriptMan::TheWScriptMan->Being); }

static inline bool IsRiderHumanPlayer(int being)
{
    if (being != -1) {
        return !GetRider(being)->isComputer();
    }
    return false;
}

// Whether the running script is for a human player's rider.
static inline bool IsScriptRiderHuman() { return IsRiderHumanPlayer(cWScriptMan::TheWScriptMan->Being); }

// The instance sound calls of the audio system (PSP names).
static inline void worldSound(tInstanceRecord* inst, int soundId)
{
    cAudioInterface::bxAudio()->WorldSound(inst, soundId);
}

static inline void attachSound(tInstanceRecord* inst, int soundId, int mesh)
{
    cAudioInterface::bxAudio()->AttachSound(inst, soundId, mesh);
}

static inline void detachSound(tInstanceRecord* inst, int soundId, int mesh)
{
    cAudioInterface::bxAudio()->DetachSound(inst, soundId, mesh);
}

// The section mode a script's mode number stands for.
static inline eSectionManMode GetScriptSectionMode(unsigned int mode)
{
    eSectionManMode result = kSMMode_None;
    if (mode < 8) {
        // Script modes 0-3 are race, slopestyle, big air and half-pipe, 4-6 freeride, 7 none.
        static eSectionManMode sModes[] = {kSMMode_Race, kSMMode_SlopeStype, kSMMode_BigAir, kSMMode_HalfPipe,
                                           kSMMode_Freeride, kSMMode_Freeride, kSMMode_Freeride, kSMMode_None};
        result = sModes[mode];
    }
    return result;
}

// Adds a particle effect to a mesh of a moving instance (PS2 only; no source name, see docs/unnamed_symbols.md).
luno::cLunoVar AddDynamicParticleFunc(int numArgs, luno::cLunoCArg* args)
{
    static tDynamicParticleData init = tDynamicParticleData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarNil};
    tDynamicParticleData* params = new tDynamicParticleData;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->LifeR > params->Life) {
        params->LifeR = params->Life;
    }
    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node != 0 && node->isMoveNode()) {
        // The node keeps the data.
        node->addDynamicParticle(params, params->Mesh, t4Vector(params->OffsetX, params->OffsetY, params->OffsetZ, 1.0f));
        return luno::gLunoNil;
    }
    delete params;
    return luno::gLunoNil;
}

// Hangs a rail spline on a moving instance.
luno::cLunoVar AddRailFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddRailData init = tAddRailData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tAddRailData data;
    tAddRailData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (params->SplineId != tResourceID::Invalid()) {
        cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
        if (node != 0 && node->isMoveNode()) {
            node->addRail(*params);
        }
    }
    return luno::gLunoNil;
}

// Makes the instance a float rail.
luno::cLunoVar MakeFloatRailFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeFloatRailData init = tMakeFloatRailData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeFloatRailData data;
    tMakeFloatRailData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    cInstanceNode* node = inst->m_pActiveNode;
    if (node != 0 && checkActiveNode(node, 0x14, params)) {
        return luno::gLunoNil;
    }
    new cFloatRailNode(inst, params);
    return luno::gLunoNil;
}

// Makes the instance a spring rail.
luno::cLunoVar MakeSpringRailFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMakeSpringRailData init = tMakeSpringRailData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tMakeSpringRailData data;
    tMakeSpringRailData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst == 0) {
        return luno::gLunoNil;
    }
    cInstanceNode* node = inst->m_pActiveNode;
    if (node != 0 && checkActiveNode(node, 0x15, params)) {
        return luno::gLunoNil;
    }
    params->TorqueScale *= 0.001f;
    new cSpringRailNode(inst, params);
    return luno::gLunoNil;
}

// Sends a world event to a rider.
luno::cLunoVar AIEventFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAIEventData init = tAIEventData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat};
    tAIEventData data;
    tAIEventData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->Being == -1) {
        params->Being = cWScriptMan::TheWScriptMan->Being;
    }
    SSXApp->getGame()->AI->getRider(params->Being)->flagEventWorld(params->EventId, params->Arg);
    return luno::gLunoNil;
}

// Signals an instance's node.
luno::cLunoVar SignalFunc(int numArgs, luno::cLunoCArg* args)
{
    static tSignalData init = tSignalData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat};
    tSignalData data;
    tSignalData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cInstanceNode* node = inst->m_pActiveNode;
    if (node != 0) {
        node->signal(params->Signal, params->Arg);
    }
    return luno::gLunoNil;
}

// Hides an instance.
luno::cLunoVar HideInstanceFunc(int numArgs, luno::cLunoCArg* args)
{
    static tHideInstanceData init = tHideInstanceData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tHideInstanceData data;
    tHideInstanceData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        if (node != 0) {
            if (node->isType(0x10) || node->isType(6)) {
                return luno::gLunoNil;
            }
            delete node;
        }
        new cHideNode(inst);
    }
    return luno::gLunoNil;
}

// Shows a hidden instance again.
luno::cLunoVar ShowInstanceFunc(int numArgs, luno::cLunoCArg* args)
{
    static tShowInstanceData init = tShowInstanceData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tShowInstanceData data;
    tShowInstanceData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        if (node != 0 && node->isType(0x10)) {
            delete node;
        }
    }
    return luno::gLunoNil;
}

// Plays a sound on an instance.
luno::cLunoVar PlayAudioFunc(int numArgs, luno::cLunoCArg* args)
{
    static tPlayAudioData init = tPlayAudioData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarIndex};
    tPlayAudioData data;
    tPlayAudioData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        worldSound(inst, params->SoundId);
    }
    return luno::gLunoNil;
}

// Attaches a sound to an instance.
luno::cLunoVar AttachAudioFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAttachAudioData init = tAttachAudioData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarIndex, luno::kLunoVarInt};
    tAttachAudioData data;
    tAttachAudioData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        attachSound(inst, params->SoundId, params->Mesh);
    }
    return luno::gLunoNil;
}

// Detaches a sound from an instance.
luno::cLunoVar DetachAudioFunc(int numArgs, luno::cLunoCArg* args)
{
    static tDetachAudioData init = tDetachAudioData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarIndex, luno::kLunoVarInt};
    tDetachAudioData data;
    tDetachAudioData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        detachSound(inst, params->SoundId, params->Mesh);
    }
    return luno::gLunoNil;
}

// Expires an instance's node, with or without its expire script.
luno::cLunoVar ExpireFunc(int numArgs, luno::cLunoCArg* args)
{
    static tExpireData init = tExpireData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tExpireData data;
    tExpireData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cInstanceNode* node = inst->m_pActiveNode;
    if (node != 0) {
        if (params->Type == 0) {
            node->expire(false);
        } else if (params->Type == 1) {
            node->expire(true);
        }
    }
    return luno::gLunoNil;
}

// Takes the focus from an instance's node.
luno::cLunoVar LoseFocusFunc(int numArgs, luno::cLunoCArg* args)
{
    static tLoseFocusData init = tLoseFocusData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tLoseFocusData data;
    tLoseFocusData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cInstanceNode* node = inst->m_pActiveNode;
    if (node != 0) {
        node->loseFocus();
    }
    return luno::gLunoNil;
}

// Moves the script rider to an instance.
luno::cLunoVar TransportFunc(int numArgs, luno::cLunoCArg* args)
{
    static tTransportData init = tTransportData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tTransportData data;
    tTransportData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    int being = cWScriptMan::TheWScriptMan->Being;
    if (being >= 0 && inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        const t4Matrix* transform = &inst->m_fmTransform;
        if (node != 0) {
            transform = node->getRootTransform();
        }
        SSXApp->getGame()->AI->getRider(being)->transport(*transform);
    }
    return luno::gLunoNil;
}

// Starts the script rider's mission at an instance.
luno::cLunoVar SetupMissionRiderFunc(int numArgs, luno::cLunoCArg* args)
{
    static tTransportData init = tTransportData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tTransportData data;
    tTransportData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    int being = cWScriptMan::TheWScriptMan->Being;
    if (being >= 0 && inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        const t4Matrix* transform = &inst->m_fmTransform;
        if (node != 0) {
            transform = node->getRootTransform();
        }
        SSXApp->getGame()->AI->getRider(being)->initForMission(*transform);
    }
    return luno::gLunoNil;
}

// Turns a rail spline on or off.
luno::cLunoVar RailFunc(int numArgs, luno::cLunoCArg* args)
{
    static tRailData init = tRailData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tRailData data;
    tRailData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->SplineId != tResourceID::Invalid()) {
        if (params->Cmd == 1) {
            cRailManNode::addRail(params->SplineId, 1);
        } else if (params->Cmd == 0) {
            cRailManNode::addRail(params->SplineId, 0);
        }
    }
    return luno::gLunoNil;
}

// Queues a NIS by script ID or category, or plays the queued list.
luno::cLunoVar NISFunc(int numArgs, luno::cLunoCArg* args)
{
    static tNISData init = tNISData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex, luno::kLunoVarInt};
    tNISData data;
    tNISData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    unsigned int scriptId = params->ScriptId;
    switch (params->Cmd) {
    case 0:
        ScriptEngine->AddToNISListByScriptHashID(keNISList_Main, scriptId, 3, -1, -1, -1);
        ScriptEngine->ReadyNISList(keNISList_Main);
        break;
    case 1:
        ScriptEngine->AddToNISListByScriptCategory(keNISList_Main,
                                                   static_cast<eSSXScriptCategory>(scriptId), 3, false, -1, -1,
                                                   -1);
        ScriptEngine->ReadyNISList(keNISList_Main);
        break;
    case 2:
        ScriptEngine->PlayNISList(keNISList_Main, true, false);
        break;
    }
    return luno::gLunoNil;
}

// Creates a collectible pool.
luno::cLunoVar CollectPoolFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCollectPoolData init = tCollectPoolData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex, luno::kLunoVarInt};
    tCollectPoolData data;
    tCollectPoolData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->PoolId != 0xFFFFFFFF) {
        cWScriptMan::TheWScriptMan->collectPool(params->PoolId, params->PoolSize);
    }
    return luno::gLunoNil;
}

// Adds up to 20 instances to a collectible pool.
luno::cLunoVar CollectInstFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCollectInstData init = tCollectInstData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tCollectInstData data;
    tCollectInstData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->PoolId != 0xFFFFFFFF) {
        cWScriptMan::TheWScriptMan->collectInst(params->PoolId, &params->InstId1, 20);
    }
    return luno::gLunoNil;
}

// Collects an instance into the script rider's pool (the current instance by default).
luno::cLunoVar CollectFunc(int numArgs, luno::cLunoCArg* args)
{
    int being = cWScriptMan::TheWScriptMan->Being;
    if (IsRiderHumanPlayer(being)) {
        static tCollectData init = tCollectData(WScriptNullType());
        static const luno::eLunoVarType types[] = {luno::kLunoVarIndex, luno::kLunoVarInt};
        tCollectData data;
        tCollectData* params = &data;
        GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

        if (params->PoolId != 0xFFFFFFFF) {
            if (params->InstId == tResourceID::Invalid()) {
                params->InstId = cWScriptMan::TheWScriptMan->Inst->m_RID;
            }
            cWScriptMan::TheWScriptMan->collect(being, params->PoolId, params->InstId);
            return luno::cLunoVar(1);
        }
    }
    return luno::cLunoVar(0);
}

// Runs a mission command and returns its result.
luno::cLunoVar MissionFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMissionData init = tMissionData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex, luno::kLunoVarInt};
    tMissionData data;
    tMissionData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->MissionId != 0xFFFFFFFF) {
        return luno::cLunoVar(cWScriptMan::TheWScriptMan->doMissionCmd(params->MissionId, params->Cmd, -1));
    }
    return luno::gLunoNil;
}

// Plays a movie on an instance (PSP name); empty on PS2.
static inline void movie(tInstanceRecord* inst, int cmd) {}

// Movies are not played from scripts on PS2.
luno::cLunoVar MovieFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMovieData init = tMovieData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tMovieData data;
    tMovieData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        movie(inst, params->Cmd);
    }
    return luno::gLunoNil;
}

// Returns a pool's collected count.
luno::cLunoVar CollectCountFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCollectCountData init = tCollectCountData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex};
    tCollectCountData data;
    tCollectCountData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->PoolId != 0xFFFFFFFF) {
        return luno::cLunoVar(cWScriptMan::TheWScriptMan->collectCount(params->PoolId));
    }
    return luno::cLunoVar(0);
}

// Returns an instance's animation frame, or -1.
luno::cLunoVar AnimFrameFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAnimFrameData init = tAnimFrameData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tAnimFrameData data;
    tAnimFrameData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        return luno::cLunoVar(node != 0 ? node->getAnimFrame() : -1.0f);
    }
    return luno::cLunoVar(-1.0f);
}

// Returns an instance's animation direction, or 0.
luno::cLunoVar AnimDirFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAnimDirData init = tAnimDirData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tAnimDirData data;
    tAnimDirData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        int dir = 0;
        if (node != 0) {
            dir = node->getAnimDir();
        }
        return luno::cLunoVar(dir);
    }
    return luno::cLunoVar(0);
}

luno::cLunoVar FrameUpdateEventFunc(int numArgs, luno::cLunoCArg* args)
{
    static tFrameUpdateEventData init = tFrameUpdateEventData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarFloat};
    tFrameUpdateEventData data;
    tFrameUpdateEventData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        float frame = params->Frame;
        return luno::cLunoVar(node != 0 ? node->frameUpdateEvent(frame * (1.0f / 30.0f)) : 0);
    }
    return luno::cLunoVar(0);
}

luno::cLunoVar GotoTaskFunc(int numArgs, luno::cLunoCArg* args)
{
    static tGotoTaskData init = tGotoTaskData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex};
    tGotoTaskData data;
    tGotoTaskData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->gotoTask(params->TaskId);
    return luno::cLunoVar(0);
}

luno::cLunoVar AdvanceToTaskFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAdvanceToTaskData init = tAdvanceToTaskData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex};
    tAdvanceToTaskData data;
    tAdvanceToTaskData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->advanceToTask(params->TaskId);
    return luno::cLunoVar(0);
}

luno::cLunoVar RiderInVolumeFunc(int numArgs, luno::cLunoCArg* args)
{
    static tRiderInVolumeData init = tRiderInVolumeData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tRiderInVolumeData data;
    tRiderInVolumeData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        int inside = 1;
        if (GetScriptRider()->isIntersecting(inst)) {
            return luno::cLunoVar(inside);
        }
    }
    return luno::cLunoVar(0);
}

luno::cLunoVar SetGamePathFunc(int numArgs, luno::cLunoCArg* args)
{
    static tSetGamePathData init = tSetGamePathData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tSetGamePathData data;
    tSetGamePathData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    setGamePath(params->Path);
    return luno::gLunoNil;
}

luno::cLunoVar SetGameModeFunc(int numArgs, luno::cLunoCArg* args)
{
    static tSetGameModeData init = tSetGameModeData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tSetGameModeData data;
    tSetGameModeData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (IsScriptRiderHuman()) {
        int modeNum = params->Mode;
        int cmd = params->Cmd;
        cSectionMan* sectionMan = SSXApp->getGame()->SectionMan;
        eSectionManMode mode = GetScriptSectionMode(modeNum);
        if (cmd == 0) {
            if (mode != kSMMode_Freeride) {
                cWScriptMan::TheWScriptMan->failActiveLocalMission();
            }
            sectionMan->eventbegin(mode);
        }
    }
    return luno::gLunoNil;
}

// Loads, activates or switches a world section for the script's human rider (the PSP's inline sectionCommand).
static inline void sectionCommand(int location, int cmd, int modeNum)
{
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    cSectionMan* sectionMan = SSXApp->getGame()->getSectionMan();
    eSectionManMode mode = GetScriptSectionMode(modeNum);
    eBELocationID locationID = race->getLocationIDFromScript(location);
    // ONLINE
    log::Debug("SSX 3: a script {} location {}, set off by rider {} on part {}", cmd == 0 ? "loads" : cmd == 2 ? "goes over to" : cmd == 5 ? "changes the sky at" : "says something of",
               cmd == 5 ? static_cast<int>(sectionMan->mBELocationID) : static_cast<int>(locationID), cWScriptMan::TheWScriptMan->Being, sectionMan->getBESectionIDFromWorldSectionID(static_cast<int>(GetScriptRider()->PatchRID.m_Section)));
    switch (cmd) {
    case 0:
        sectionMan->load(locationID, mode);
        break;
    case 1:
        break;
    case 2:
        sectionMan->activate(locationID, mode);
        break;
    case 3:
        SSXApp->getGame()->setState(0xE, 2, false);
        cAudioInterface::bxAudio()->StartSpeechCooldown();
        break;
    case 4:
        SSXApp->getGame()->setState(0xE, 0, false);
        break;
    case 5:
        sectionMan->tiggerskyswap();
        break;
    }
}

luno::cLunoVar SectionFunc(int numArgs, luno::cLunoCArg* args)
{
    static tSectionData init = tSectionData(-1, -1, -1, WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tSectionData data;
    tSectionData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (IsScriptRiderHuman()) {
        sectionCommand(params->Location, params->Cmd, params->Mode);
    }
    return luno::gLunoNil;
}

luno::cLunoVar RemoveModifierFunc(int numArgs, luno::cLunoCArg* args)
{
    static tRemoveModifierData init = tRemoveModifierData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tRemoveModifierData data;
    tRemoveModifierData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cInstanceNode* node = inst->m_pActiveNode;
        int type = params->Type;
        if (node != 0) {
            if (node->isMoveNode()) {
                cMoveNode* move = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
                switch (type) {
                case 0:
                    if (move->ModifierBlock != 0) {
                        move->ModifierBlock->fadeEffectModifier();
                    }
                    break;
                case 1:
                    if (move->ModifierBlock != 0) {
                        move->ModifierBlock->remHaloModifier();
                    }
                    break;
                }
            }
        }
    }
    return luno::gLunoNil;
}

// 99.34%: numArgs and the return pointer use swapped registers (see docs/problematic_functions.md).
luno::cLunoVar IsGamePathFunc(int numArgs, luno::cLunoCArg* args)
{
    static tIsGamePathData init = tIsGamePathData(-1, WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tIsGamePathData data;
    tIsGamePathData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int result = isGamePath(params->Path);
    return luno::cLunoVar(result);
}

// 99.34%: numArgs and the return pointer use swapped registers (see docs/problematic_functions.md).
luno::cLunoVar IsGameModeFunc(int numArgs, luno::cLunoCArg* args)
{
    static tIsGameModeData init = tIsGameModeData(-1, WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tIsGameModeData data;
    tIsGameModeData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int result = isGameMode(params->Mode);
    return luno::cLunoVar(result);
}

// 99.34%: numArgs and the return pointer use swapped registers (see docs/problematic_functions.md).
luno::cLunoVar IsGameEventFunc(int numArgs, luno::cLunoCArg* args)
{
    static tIsGameEventData init = tIsGameEventData(-1, WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tIsGameEventData data;
    tIsGameEventData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int result = isGameEvent(params->Event);
    return luno::cLunoVar(result);
}

luno::cLunoVar SetCurrentInstanceFunc(int numArgs, luno::cLunoCArg* args)
{
    static tSetCurrentInstanceData init = tSetCurrentInstanceData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tSetCurrentInstanceData data;
    tSetCurrentInstanceData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan* man = cWScriptMan::TheWScriptMan;
    man->Inst = cWorld::getTheWorld()->getInstanceResource(params->InstId);
    return luno::gLunoNil;
}

luno::cLunoVar ProcessFunc(int numArgs, luno::cLunoCArg* args)
{
    static tProcessData init = tProcessData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex, luno::kLunoVarInt};
    tProcessData data;
    tProcessData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->doProcessCmd(params->ProcessId, params->Cmd);
    return luno::gLunoNil;
}

luno::cLunoVar EndMissionFunc(int numArgs, luno::cLunoCArg* args)
{
    static tEndMissionData init = tEndMissionData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex};
    tEndMissionData data;
    tEndMissionData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->doMissionCmd(params->MissionId, 0, -1);
    return luno::gLunoNil;
}

luno::cLunoVar EndProcessFunc(int numArgs, luno::cLunoCArg* args)
{
    static tEndProcessData init = tEndProcessData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex};
    tEndProcessData data;
    tEndProcessData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->doProcessCmd(params->ProcessId, 0);
    return luno::gLunoNil;
}

luno::cLunoVar EndTaskFunc(int numArgs, luno::cLunoCArg* args)
{
    static tEndTaskData init = tEndTaskData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex};
    tEndTaskData data;
    tEndTaskData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->doProcessCmd(params->ProcessId, 2);
    return luno::gLunoNil;
}

// Asks the script rider about what it's doing.
luno::cLunoVar RiderActionFunc(int numArgs, luno::cLunoCArg* args)
{
    static tRiderActionData init = tRiderActionData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tRiderActionData data;
    tRiderActionData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cRider* rider = GetScriptRider();
    int value;
    // PORT: the scripts' own numbers, not eMissionQuery's (fixed upstream in e8867bfb).
    switch (params->Type) {
    case 3: // Wipeout
        value = rider->getMissionInt(kMQ_Wipeout);
        break;
    case 4: // Reset
        value = rider->getMissionInt(kMQ_Reset);
        break;
    case 1: // Air
        value = rider->getMissionInt(kMQ_Air);
        break;
    case 0: // Ground
        value = rider->getMissionInt(kMQ_Ground);
        break;
    case 2: // Railslide
        value = rider->getMissionInt(kMQ_Railslide);
        break;
    case 5: // GrabHeld
        value = rider->getMissionInt(kMQ_GrabHeld);
        break;
    case 6: // TweakHeld
        value = rider->getMissionInt(kMQ_TweakHeld);
        break;
    case 7: // UberHeld
        value = rider->getMissionInt(kMQ_UberHeld);
        break;
    case 9: // TotalPoints
        value = rider->getMissionInt(kMQ_TotalPoints);
        break;
    case 10: // NosePress
        value = rider->getMissionInt(kMQ_NosePress);
        break;
    case 11: // TailPress
        value = rider->getMissionInt(kMQ_TailPress);
        break;
    case 12: // Boosting
        value = rider->getMissionInt(kMQ_Boosting);
        break;
    case 13: // Stall
        value = rider->getMissionInt(kMQ_Stall);
        break;
    case 14: // OffAxis
        value = rider->getMissionInt(kMQ_OffAxis);
        break;
    case 15: // Inverted
        value = rider->getMissionInt(kMQ_Inverted);
        break;
    case 16: // NumPerfectLanding
        value = rider->getMissionInt(kMQ_NumPerfectLanding);
        break;
    case 17: // NumLastSecondLanding
        value = rider->getMissionInt(kMQ_NumLastSecondLanding);
        break;
    case 8: // TotalStylePoints
        value = rider->getMissionInt(kMQ_TotalStylePoints);
        break;
    case 18: // Punching
        value = rider->getMissionInt(kMQ_Punching);
        break;
    default:
        value = 0;
        break;
    }
    return luno::cLunoVar(value);
}

// Whether an instance has an active node.
luno::cLunoVar HasActiveObjectFunc(int numArgs, luno::cLunoCArg* args)
{
    static tHasActiveObjectData init = tHasActiveObjectData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tHasActiveObjectData data;
    tHasActiveObjectData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0 && inst->m_pActiveNode != 0) {
        return luno::cLunoVar(1);
    }
    return luno::cLunoVar(0);
}

// The distance the script's rider covers in one timer tick.
luno::cLunoVar RiderDistanceFunc(int numArgs, luno::cLunoCArg* args)
{
    cRider* rider = GetScriptRider();
    return luno::cLunoVar(~rider->getVelocity() * (1.0f / 60.0f));
}

luno::cLunoVar RiderSpeedFunc(int numArgs, luno::cLunoCArg* args)
{
    cRider* rider = GetScriptRider();
    return luno::cLunoVar(~rider->getVelocity());
}

luno::cLunoVar CurrentInstanceFunc(int numArgs, luno::cLunoCArg* args)
{
    tResourceID instId;
    if (cWScriptMan::TheWScriptMan->Inst != 0) {
        instId = cWScriptMan::TheWScriptMan->Inst->m_RID;
    } else {
        instId.m_ID = 0xFFFFFFFF;
    }
    return luno::cLunoVar(static_cast<int>(instId.m_ID));
}

luno::cLunoVar CurrentTaskFunc(int numArgs, luno::cLunoCArg* args)
{
    unsigned int taskId;
    if (cWScriptMan::TheWScriptMan->CurrentProcess != 0) {
        taskId = cWScriptMan::TheWScriptMan->CurrentProcess->getRunningTaskId();
    } else {
        taskId = 0xFFFFFFFF;
    }
    return luno::cLunoVar(taskId);
}

// The spline of the rail the script rider is sliding on, or invalid.
luno::cLunoVar CurrentRailFunc(int numArgs, luno::cLunoCArg* args)
{
    cRider* rider = GetScriptRider();
    tResourceID splineId;
    if (rider->getMissionInt(kMQ_Railslide)) {
        splineId = rider->RiderHandler->SplineID;
    } else {
        splineId.m_ID = 0xFFFFFFFF;
    }
    return luno::cLunoVar(static_cast<int>(splineId.m_ID));
}

luno::cLunoVar AIRandomFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAIRandomData init = tAIRandomData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarFloat, luno::kLunoVarFloat};
    tAIRandomData data;
    tAIRandomData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    return luno::cLunoVar(worldFrand(params->Lo, params->Hi));
}

luno::cLunoVar CurrentTrickFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCurrentTrickData init = tCurrentTrickData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tCurrentTrickData data;
    tCurrentTrickData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    return luno::cLunoVar(cWScriptMan::TheWScriptMan->getCurrentTrick(cWScriptMan::TheWScriptMan->Being, params->Cmd));
}

// One of the mission counts of the script rider.
luno::cLunoVar RiderMetricFunc(int numArgs, luno::cLunoCArg* args)
{
    static tRiderMetricData init = tRiderMetricData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tRiderMetricData data;
    tRiderMetricData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cRider* rider = GetScriptRider();
    int value;
    // PORT: the scripts' own numbers, not eMissionQuery's (fixed upstream in e8867bfb).
    switch (params->Cmd) {
    case 3: // Wipeout
        value = rider->getMissionInt(kMQ_Wipeout);
        break;
    case 4: // Reset
        value = rider->getMissionInt(kMQ_Reset);
        break;
    case 1: // Air
        value = rider->getMissionInt(kMQ_Air);
        break;
    case 0: // Ground
        value = rider->getMissionInt(kMQ_Ground);
        break;
    case 2: // Railslide
        value = rider->getMissionInt(kMQ_Railslide);
        break;
    case 5: // GrabHeld
        value = rider->getMissionInt(kMQ_GrabHeld);
        break;
    case 6: // TweakHeld
        value = rider->getMissionInt(kMQ_TweakHeld);
        break;
    case 7: // UberHeld
        value = rider->getMissionInt(kMQ_UberHeld);
        break;
    case 9: // TotalPoints
        value = rider->getMissionInt(kMQ_TotalPoints);
        break;
    case 10: // NosePress
        value = rider->getMissionInt(kMQ_NosePress);
        break;
    case 11: // TailPress
        value = rider->getMissionInt(kMQ_TailPress);
        break;
    case 12: // Boosting
        value = rider->getMissionInt(kMQ_Boosting);
        break;
    case 13: // Stall
        value = rider->getMissionInt(kMQ_Stall);
        break;
    case 14: // OffAxis
        value = rider->getMissionInt(kMQ_OffAxis);
        break;
    case 15: // Inverted
        value = rider->getMissionInt(kMQ_Inverted);
        break;
    case 16: // NumPerfectLanding
        value = rider->getMissionInt(kMQ_NumPerfectLanding);
        break;
    case 17: // NumLastSecondLanding
        value = rider->getMissionInt(kMQ_NumLastSecondLanding);
        break;
    case 8: // TotalStylePoints
        value = rider->getMissionInt(kMQ_TotalStylePoints);
        break;
    case 18: // Punching
        value = rider->getMissionInt(kMQ_Punching);
        break;
    default:
        value = 0;
        break;
    }
    return luno::cLunoVar(value);
}

// Adds an instance to the 3D crowd or removes it.
luno::cLunoVar Crowd3dFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCrowd3dData init = tCrowd3dData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tCrowd3dData data;
    tCrowd3dData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        tResourceID id = inst->m_RID;
        if (params->Cmd == 0) {
            if (TheCrowdMan3d != 0) { // ONLINE: none without its pictures
                TheCrowdMan3d->add(id);
            }
        } else if (params->Cmd == 1) {
            if (TheCrowdMan3d != 0) { // ONLINE: none without its pictures
                TheCrowdMan3d->remove(id);
            }
        }
    }
    return luno::gLunoNil;
}

// Controls the 2D crowd of an instance.
luno::cLunoVar Crowd2dFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCrowd2dData init = tCrowd2dData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tCrowd2dData data;
    tCrowd2dData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        int cmd = params->Cmd;
        int mesh = params->Mesh;
        int context = params->Context;
        tResourceID id = inst->m_RID;
        if (cmd == 0) {
            if (TheCrowdMan2d != 0) { // ONLINE: none without its pictures
                TheCrowdMan2d->setCrowdMaterial(id, mesh, context);
            }
        } else if (cmd == 1) {
        } else if (cmd == 2) {
            if (TheCrowdMan2d != 0) { // ONLINE: none without its pictures
                TheCrowdMan2d->add(id);
            }
        } else if (cmd == 3) {
            if (TheCrowdMan2d != 0) { // ONLINE: none without its pictures
                TheCrowdMan2d->remove(id);
            }
        }
    }
    return luno::gLunoNil;
}

void setGamePath(int path) {}

// Whether the current race's game path is the one the script's number stands for.
bool isGamePath(unsigned int path)
{
    if (path < 4) {
        static const int sPaths[] = {0, 1, 2, 0};
        return sPaths[path] == static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace))->getGamePath();
    }
    return false;
}

// Whether the current race's game mode is the one the script's number stands for.
bool isGameMode(unsigned int mode)
{
    if (mode < 8) {
        static const int sModes[] = {0, 1, 2, 3, 4, 5, 6, 0};
        return sModes[mode] == static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace))->getGameMode();
    }
    return false;
}

// Whether the current race's game event is the one the script's number stands for.
bool isGameEvent(unsigned int gameEvent)
{
    if (gameEvent < 15) {
        static const int sEvents[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 1};
        return sEvents[gameEvent] == static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace))->getGameEvent();
    }
    return false;
}

luno::cLunoVar RiderIsHumanFunc(int numArgs, luno::cLunoCArg* args)
{
    if (IsScriptRiderHuman()) {
        return luno::cLunoVar(1);
    }
    return luno::cLunoVar(0);
}

// Marks the script's rider as in a tunnel.
luno::cLunoVar RiderInTunnelFunc(int numArgs, luno::cLunoCArg* args)
{
    int being = cWScriptMan::TheWScriptMan->Being;
    if (being != -1) {
        GetRider(being)->InTunnel = true;
    }
    return luno::gLunoNil;
}

luno::cLunoVar UpdateDisplayPointsFunc(int numArgs, luno::cLunoCArg* args)
{
    static tUpdateDisplayPointsData init = tUpdateDisplayPointsData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tUpdateDisplayPointsData data;
    tUpdateDisplayPointsData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->updateMissionPoints(params->Points, params->Goal);
    return luno::gLunoNil;
}

luno::cLunoVar UpdateDisplayCountFunc(int numArgs, luno::cLunoCArg* args)
{
    static tUpdateDisplayCountData init = tUpdateDisplayCountData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tUpdateDisplayCountData data;
    tUpdateDisplayCountData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->updateMissionCount(params->Count, params->Max);
    return luno::gLunoNil;
}

luno::cLunoVar UpdateDisplayTicksFunc(int numArgs, luno::cLunoCArg* args)
{
    static tUpdateDisplayTicksData init = tUpdateDisplayTicksData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tUpdateDisplayTicksData data;
    tUpdateDisplayTicksData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cWScriptMan::TheWScriptMan->updateMissionTicks(params->Ticks, params->Dir);
    return luno::gLunoNil;
}

// Shows the mission height above an instance.
luno::cLunoVar UpdateDisplayHeightFunc(int numArgs, luno::cLunoCArg* args)
{
    static tUpdateDisplayHeightData init = tUpdateDisplayHeightData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tUpdateDisplayHeightData data;
    tUpdateDisplayHeightData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int being = cWScriptMan::getTheWScriptMan()->Being;
    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cWScriptMan::getTheWScriptMan()->updateMissionHeight(being, inst);
    }
    return luno::gLunoNil;
}

luno::cLunoVar PassthroughGateFunc(int numArgs, luno::cLunoCArg* args)
{
    static tPassthroughGateData init = tPassthroughGateData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tPassthroughGateData data;
    tPassthroughGateData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int being = cWScriptMan::TheWScriptMan->Being;
    SSXApp->getGameManager()->riderGateHit(being, params->GateId);
    return luno::gLunoNil;
}

// Shows the trick a mission asks for.
luno::cLunoVar UpdateDisplayTrickFunc(int numArgs, luno::cLunoCArg* args)
{
    static tUpdateDisplayTrickData init =
        tUpdateDisplayTrickData(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt};
    tUpdateDisplayTrickData data;
    tUpdateDisplayTrickData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tTrickNameDef trick;
    trick.rail = params->Rail;
    trick.railSpin = params->RailSpin;
    trick.takeoff = params->TakeOff;
    trick.orient = params->Orient;
    trick.spin = params->Spin;
    trick.reps = params->Reps;
    trick.flip = params->Flip;
    trick.special = params->Special;
    trick.postSpin = params->PostSpin;
    trick.uberGrind = params->UberGrind;
    trick.grab = params->Grab;
    trick.toLate = params->ToLate;
    trick.lateGrab = params->LateGrab;
    trick.handplant = params->HandPlant;
    trick.land = params->Land;
    trick.press = params->Press;
    trick.monster = 0;
    cWScriptMan::TheWScriptMan->updateMissionTrick(trick);
    return luno::gLunoNil;
}

// Fades a moving instance.
luno::cLunoVar AddFadeFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddFadeData init = tAddFadeData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarFloat};
    tAddFadeData data;
    tAddFadeData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node == 0 || !node->isMoveNode()) {
        return luno::gLunoNil;
    }
    node->addFade(*params);
    return luno::gLunoNil;
}

luno::cLunoVar ReplayFunc(int numArgs, luno::cLunoCArg* args)
{
    static tReplayData init = tReplayData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tReplayData data;
    tReplayData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    SSXApp->getGame()->Replay->eventWScript(cWScriptMan::TheWScriptMan->Being, params->Cmd);
    return luno::gLunoNil;
}

// The height of the script rider above an instance.
luno::cLunoVar RiderHeightFunc(int numArgs, luno::cLunoCArg* args)
{
    static tRiderHeightData init = tRiderHeightData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tRiderHeightData data;
    tRiderHeightData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int being = cWScriptMan::TheWScriptMan->Being;
    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cRider* rider = GetRider(being);
        float height;
        if (rider != 0) {
            float z = rider->getPosition().z;
            t4Vector origin = inst->m_fmTransform.getOffset();
            height = z - origin.z;
        } else {
            height = 0.0f;
        }
        return luno::cLunoVar(height);
    }
    return luno::cLunoVar(0.0f);
}

// Debounces a moving instance.
luno::cLunoVar AddDebounceFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddDebounceData init = tAddDebounceData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarFloat};
    tAddDebounceData data;
    tAddDebounceData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
    if (node == 0 || !node->isMoveNode()) {
        return luno::gLunoNil;
    }
    node->addDebounce(*params);
    return luno::gLunoNil;
}

// Does nothing with its arguments on PS2.
luno::cLunoVar CameraFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCameraData init = tCameraData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tCameraData data;
    tCameraData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    return luno::gLunoNil;
}

// Shakes the local players' cameras (the PSP's inline cameraShake): by their distance from inst when there is one,
// otherwise only the camera of the being's own rider.
static inline void cameraShake(int being, int type, tInstanceRecord* inst, float scale)
{
    if (type >= 0 && type < 1) {
        static eCamShakeType sShakeTypes[] = {eCST_Avalanche};
        cGame* game = SSXApp->getGame();
        int numPlayers = game->getAI()->getNumPlayers();
        if (inst != 0) {
            for (int i = 0; i < numPlayers; i++) {
                const t4Vector& pos = game->getAI()->getPlayer(i)->getPosition();
                cInstanceNode* node = inst->m_pActiveNode;
                const t4Matrix* transform = node != 0 ? node->getRootTransform() : &inst->m_fmTransform;
                float dist = ~(pos - transform->getOffset());
                int view = game->getAI()->getPlayer(i)->getViewIndex();
                if (std::vector<cRider::tGiven>* given = game->getAI()->getPlayer(i)->Given) { // ONLINE
                    given->push_back({ cRider::tGiven::kGiven_Shake, i, 0, dist * scale, t4Vector::Zero, t4Vector::Zero });
                } else if (view >= 0) { // ONLINE: those with a view, not computer riders
                    game->getViewMan()->getView(view)->shakeCamera(sShakeTypes[type], 1.0f, dist * scale);
                }
            }
        } else {
            for (int i = 0; i < numPlayers; i++) {
                if (game->getAI()->getPlayer(i)->getAIIndex() == being) {
                    int view = game->getAI()->getPlayer(i)->getViewIndex();
                    if (std::vector<cRider::tGiven>* given = game->getAI()->getPlayer(i)->Given) { // ONLINE
                        given->push_back({ cRider::tGiven::kGiven_Shake, i, 0, 0.0f, t4Vector::Zero, t4Vector::Zero });
                    } else if (view >= 0) { // ONLINE
                        game->getViewMan()->getView(view)->shakeCamera(sShakeTypes[type], 1.0f, 0.0f);
                    }
                    break;
                }
            }
        }
    }
}

luno::cLunoVar CameraShakeFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCameraShakeData init = tCameraShakeData(0, 1, tResourceID(0xFFFFFFFF), 1.0f, WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
                                                luno::kLunoVarFloat};
    tCameraShakeData data;
    tCameraShakeData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = 0;
    if (params->Proximity != 0) {
        inst = GetScriptInstance(params->InstId);
    }
    cameraShake(cWScriptMan::TheWScriptMan->Being, params->Type, inst, params->Scale);
    return luno::gLunoNil;
}

// Makes a moving instance a magnet.
luno::cLunoVar AddMagnetFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddMagnetData init = tAddMagnetData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tAddMagnetData data;
    tAddMagnetData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
        if (node != 0 && node->isMoveNode()) {
            node->addMagnet(*node->getRootTransform(), params->Radius, params->Speed);
        }
    }
    return luno::gLunoNil;
}

// Flashes lightning for a human player's script.
luno::cLunoVar LightningFunc(int numArgs, luno::cLunoCArg* args)
{
    static tLightningData init = tLightningData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tLightningData data;
    tLightningData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int being = cWScriptMan::TheWScriptMan->Being;
    if (being != -1) {
        cBeing* rider = SSXApp->getGame()->AI->getRider(being);
        if (rider->isHuman()) {
            cScreenTint::DoLightningFlash(0.0f);
        }
    }
    return luno::gLunoNil;
}

// Gives a moving instance a halo.
luno::cLunoVar AddHaloFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddHaloData init = tAddHaloData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt};
    tAddHaloData data;
    tAddHaloData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
        if (node != 0 && node->isMoveNode()) {
            node->addHalo(*params);
        }
    }
    return luno::gLunoNil;
}

// Makes up to eight instances the nodes of a mini avalanche (PS2 only: the PSP's MiniAvalancheFunc is empty).
luno::cLunoVar MiniAvalancheFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMiniAvalancheData init = tMiniAvalancheData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarNil};
    tMiniAvalancheData data;
    tMiniAvalancheData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    // The declaration order below and the read of Id through p (p is then the InstId pointer) give
    // retail registers and its ori for the InstId pointer.
    int* p = &params->Id;
    int id = *p++;
    int* type = params->Type;
    float* speed = params->Speed;
    float* fadeOut = params->FadeOut;
    float* fadeIn = params->FadeIn;
    float* life = params->Life;
    _tResourceID* instIds = (_tResourceID*)p;
    for (int i = 0; i < 8; i++) {
        if (instIds->m_ID != 0xFFFFFFFF) {
            tInstanceRecord* inst = cWorld::getTheWorld()->getInstanceResource(*instIds);
            cAvalanche::addAvalancheNode(id, inst, *life, *fadeIn, *fadeOut, *speed, *type);
        }
        type++;
        speed++;
        fadeOut++;
        fadeIn++;
        life++;
        instIds++;
    }
    return luno::gLunoNil;
}

// Triggers a mini avalanche.
luno::cLunoVar TriggerMiniAvalancheFunc(int numArgs, luno::cLunoCArg* args)
{
    static tTriggerMiniAvalancheData init = tTriggerMiniAvalancheData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tTriggerMiniAvalancheData data;
    tTriggerMiniAvalancheData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int id = params->Id;
    if (!cAvalanche::m_badCookie) {
        cAvalanche::triggerAvalanche(id);
    }
    return luno::gLunoNil;
}

// Gives a moving instance an avalanche spline.
luno::cLunoVar AddAvaSplineFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddAvaSplineData init = tAddAvaSplineData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tAddAvaSplineData data;
    tAddAvaSplineData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        cMoveNode* node = static_cast<cMoveNode*>(inst->m_pActiveNode.get());
        if (node != 0 && node->isMoveNode()) {
            node->addAvaSpline(inst);
        }
    }
    return luno::gLunoNil;
}

// Gives an avalanche node's instance a particle emitter (PS2 only: the PSP's SetAvalancheEmitterDataFunc is
// empty). The arguments have tAddParticleData's layout and defaults.
luno::cLunoVar SetAvalancheEmitterDataFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAddParticleData init = tAddParticleData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarNil};
    tAddParticleData data;
    tAddParticleData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    if (params->InstId != tResourceID::Invalid()) {
        tInstanceRecord* inst = cWorld::getTheWorld()->getInstanceResource(params->InstId);
        cAvalanche::setAvalancheNodeEmitterData(inst, reinterpret_cast<tParticleData*>(params));
    }
    return luno::gLunoNil;
}

// Whether the rules show a script icon.
luno::cLunoVar IsIconEnabledFunc(int numArgs, luno::cLunoCArg* args)
{
    static tIsIconEnabledData init = tIsIconEnabledData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tIsIconEnabledData data;
    tIsIconEnabledData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int enabled;
    bool yes = true; // from a local, as retail stores the value with movz
    switch (params->Type) {
    case 0:
        enabled = 0;
        if (!cBERules::getUnknownBit6()) {
            enabled = yes;
        }
        break;
    case 1:
        enabled = 0;
        if (!cBERules::getUnknownBit8()) {
            enabled = yes;
        }
        break;
    case 2:
        enabled = 0;
        if (!cBERules::getUnknownBit7()) {
            enabled = yes;
        }
        break;
    default:
        enabled = true;
        break;
    }
    return luno::cLunoVar(static_cast<int>(enabled));
}

// Adds a message to the message center, unless the game is online.
luno::cLunoVar MessageCenterFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMessageCenterData init = tMessageCenterData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex, luno::kLunoVarIndex};
    tMessageCenterData data;
    tMessageCenterData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    unsigned int titleId = params->TitleId;
    unsigned int msgId = params->MsgId;
    cBENetworkInterface* network =
        static_cast<cBENetworkInterface*>(SSXApp->getBE()->getInterface(kInt_Network));
    if (!network->getIsNetworkGame()) {
        addMessage(titleId, msgId);
    }
    return luno::gLunoNil;
}

// Marks an instance as a danger.
luno::cLunoVar DangerStartFunc(int numArgs, luno::cLunoCArg* args)
{
    static tDangerStartData init = tDangerStartData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat};
    tDangerStartData data;
    tDangerStartData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        float radius = params->Radius;
        float delay = params->Delay;
        tResourceID id = inst->m_RID;
        SSXApp->getGame()->AI->getDangerMan()->AddDangerElem(id, radius, delay);
    }
    return luno::gLunoNil;
}

// Stops an instance being a danger.
luno::cLunoVar DangerEndFunc(int numArgs, luno::cLunoCArg* args)
{
    static tDangerEndData init = tDangerEndData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tDangerEndData data;
    tDangerEndData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        tResourceID id = inst->m_RID;
        SSXApp->getGame()->AI->getDangerMan()->RemoveDangerElem(id);
    }
    return luno::gLunoNil;
}

// Enables a danger zone.
luno::cLunoVar EnableDangerZoneFunc(int numArgs, luno::cLunoCArg* args)
{
    static tEnableDangerZoneData init = tEnableDangerZoneData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt};
    tEnableDangerZoneData data;
    tEnableDangerZoneData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        int level = params->Level;
        SSXApp->getGame()->AI->getDangerMan()->AddDangerVolume(inst->m_RID, level);
    }
    return luno::gLunoNil;
}

// Disables a danger zone.
luno::cLunoVar DisableDangerZoneFunc(int numArgs, luno::cLunoCArg* args)
{
    static tDisableDangerZoneData init = tDisableDangerZoneData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt};
    tDisableDangerZoneData data;
    tDisableDangerZoneData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        SSXApp->getGame()->AI->getDangerMan()->RemoveDangerVolume(inst->m_RID);
    }
    return luno::gLunoNil;
}

// Adds a particle effect to one of the multi-particle manager's slots.
luno::cLunoVar MultiParticleFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMultiParticleData init = tMultiParticleData(WScriptNullType());
    static const luno::eLunoVarType types[] = {
        luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat,
        luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarInt, luno::kLunoVarFloat, luno::kLunoVarInt,
        luno::kLunoVarInt};
    tMultiParticleData data;
    tMultiParticleData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    cMultiParticleMan::TheMultiParticleMan->addParticle(params->Id, params, params->MaxInst);
    return luno::gLunoNil;
}

// Adds an instance to (or removes it from) one of the multi-particle manager's effects.
luno::cLunoVar MultiParticleInstFunc(int numArgs, luno::cLunoCArg* args)
{
    static tMultiParticleInstData init = tMultiParticleInstData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
                                                luno::kLunoVarNil};
    tMultiParticleInstData data;
    tMultiParticleInstData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    tInstanceRecord* inst = GetScriptInstance(params->InstId);
    if (inst != 0) {
        if (params->Cmd == 0) {
            cMultiParticleMan::TheMultiParticleMan->addInst(params->Id, inst->m_RID);
        } else {
            cMultiParticleMan::TheMultiParticleMan->remInst(params->Id, inst->m_RID);
        }
    }
    return luno::gLunoNil;
}

// Script function: checks the rider's progress through the gates (cWScriptMan::checkGate of the previous, the
// checked and the next gate; 1 passed, 0 near, -1 missed) and plays world sound 92 at the checked gate when it
// passed. Returns the result (devvy: CheckGateFunc; no source name).
luno::cLunoVar CheckGateFunc(int numArgs, luno::cLunoCArg* args)
{
    static tCheckGateData init = tCheckGateData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarInt, luno::kLunoVarInt, luno::kLunoVarInt,
                                                luno::kLunoVarNil};
    tCheckGateData data;
    tCheckGateData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    int result = cWScriptMan::TheWScriptMan->checkGate(params->InstId1, params->InstId2, params->InstId3);
    if (result == 1) {
        tInstanceRecord* inst = cWorld::getTheWorld()->getInstanceResource(params->InstId2);
        if (inst != 0) {
            cAudioInterface::bxAudio()->WorldSound(inst, 0x5C);
        }
    }
    return luno::cLunoVar(result);
}

// ShowMessageIconFunc's arguments (PSP layout, DevvyDont's tShowMessageIconData). Size 0xC.
struct tShowMessageIconData {
    tShowMessageIconData() {}
    tShowMessageIconData(const WScriptNullType& null)
    {
        TitleId = 0;
        MsgId = 0;
        Null = null;
    }

    /* 0x0 */ unsigned int TitleId;
    /* 0x4 */ unsigned int MsgId;
    /* 0x8 */ WScriptNullType Null;
};

// Script function (no source name; ShowMessageIconFunc in DevvyDont's decomp): shows a message icon, returning whether
// the message center could take one.
luno::cLunoVar ShowMessageIconFunc(int numArgs, luno::cLunoCArg* args)
{
    static tShowMessageIconData init = tShowMessageIconData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarIndex, luno::kLunoVarIndex};
    tShowMessageIconData data;
    tShowMessageIconData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    bool shown = canPostMessage(params->TitleId, params->MsgId) != 0;
    return luno::cLunoVar(static_cast<int>(shown));
}

} // namespace ssx::online::ssx3::game
