// Copied from SSX 3 (the decomp's src/wscript/wscriptfunc.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "object/meshanimnode.h"
#include "object/debouncenode.h"
#include "outside.h"
#include "object/animteeter.h"
#include "object/animobject.h"
#include "object/boostnode.h"
#include "util/objectinterface.h"
#include "wscript/wscriptargs.h"
#include "camera/camera.h"
#include "object/railmannode.h"
#include "object/particlenode.h"
#include "object/splinemodifier.h"
#include "object/modifierblock.h"
#include "object/physicsmodifier.h"
#include "ai/rider.h"
#include "ai/player.h"
#include "object/instancenode.h"
#include "ai/riderhandler.h"
#include "ai/trickname.h"
#include "bx/bxutil.h"
#include "object/movenode.h"

namespace ssx::online::ssx3::game {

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
    cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
    if (node != 0 && node->isMoveNode()) {
        // ONLINE: only what is made of balls can roll, and only when hit.
        const tIntersectInfo* hit = cWScriptMan::TheWScriptMan->IntersectInfo;
        if (hit != 0 && hit->SphTree != 0 && hit->Inst == inst && params->Mass > 0.0f) {
            node->addRoller(*params, hit, cWScriptMan::TheWScriptMan->CollideInfo);
        }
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
        cInstanceNode* parentNode = parent != 0 ? parent->m_pActiveNode : 0;
        if (parentNode != 0 && !parentNode->isType(ATYPE_DEAD)) {
            cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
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
        cInstanceNode* parentNode = inst != 0 ? inst->m_pActiveNode : 0;
        if (parentNode != 0 && !parentNode->isType(ATYPE_DEAD)) {
            tInstanceRecord* child = cWorld::getTheWorld()->getInstanceResource(params->ChildId);
            cMoveNode* node = static_cast<cMoveNode*>(child != 0 ? child->m_pActiveNode : 0);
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
        cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
        if (node != 0 && node->isMoveNode()) {
            node->addSpline(*params);
        }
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
    cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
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
    cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
    if (node != 0) {
        if (node->isMoveNode()) {
            t4Vector position = node->getRootTransform()->getOffset();
            if (true) {
                node->addParticle(params);
                return luno::gLunoNil;
            }
        }
    } else if (inst != 0) {
        t4Vector position = inst->m_fmTransform.getOffset();
        if (true) {
            new cParticleNode(1, inst, static_cast<tMakeParticleData*>(params), 0);
            return luno::gLunoNil;
        }
    }
    delete params;
    return luno::gLunoNil;
}

// The rider that the running script is for.
static inline cRider* GetRider(int being)
{
    return being >= 0 ? SSXApp->getGame()->AI->getRider(being) : 0; // ONLINE: scripts can ask without one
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
    cWorld::getTheWorld()->sound(inst, soundId, -1, 0);
}

static inline void attachSound(tInstanceRecord* inst, int soundId, int mesh)
{
    cWorld::getTheWorld()->sound(inst, soundId, mesh, 1);
}

static inline void detachSound(tInstanceRecord* inst, int soundId, int mesh)
{
    cWorld::getTheWorld()->sound(inst, soundId, mesh, 2);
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
    cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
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
        cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
        if (node != 0 && node->isMoveNode()) {
            node->addRail(*params);
        }
    }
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
    // ONLINE: who is moved by another machine has it happen there.
    cRider* rider = params->Being >= 0 && params->Being < SSXApp->getGame()->AI->getNumRiders() ? GetRider(params->Being) : 0;
    if (rider != 0 && !rider->Elsewhere) {
        rider->flagEventWorld(params->EventId, params->Arg);
    }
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
    cInstanceNode* node = inst != 0 ? inst->m_pActiveNode : 0;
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
    cInstanceNode* node = inst != 0 ? inst->m_pActiveNode : 0;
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
    cInstanceNode* node = inst != 0 ? inst->m_pActiveNode : 0;
    if (node != 0) {
        node->loseFocus();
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
                cMoveNode* move = static_cast<cMoveNode*>(inst->m_pActiveNode);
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
    return luno::cLunoVar(rider != 0 ? ~rider->getVelocity() * (1.0f / 60.0f) : 0.0f);
}

luno::cLunoVar RiderSpeedFunc(int numArgs, luno::cLunoCArg* args)
{
    cRider* rider = GetScriptRider();
    return luno::cLunoVar(rider != 0 ? ~rider->getVelocity() : 0.0f);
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

luno::cLunoVar AIRandomFunc(int numArgs, luno::cLunoCArg* args)
{
    static tAIRandomData init = tAIRandomData(WScriptNullType());
    static const luno::eLunoVarType types[] = {luno::kLunoVarFloat, luno::kLunoVarFloat};
    tAIRandomData data;
    tAIRandomData* params = &data;
    GET_SCRIPT_ARGS(params, &init, types, numArgs, args);

    return luno::cLunoVar(worldFrand(params->Lo, params->Hi));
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
    if (cRider* rider = GetRider(being)) { // ONLINE: there may be none
        rider->InTunnel = true;
    }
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
    cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
    if (node == 0 || !node->isMoveNode()) {
        return luno::gLunoNil;
    }
    node->addFade(*params);
    return luno::gLunoNil;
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
    cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
    if (node == 0 || !node->isMoveNode()) {
        return luno::gLunoNil;
    }
    node->addDebounce(*params);
    return luno::gLunoNil;
}

// Shakes the local players' cameras (the PSP's inline cameraShake): by their distance from inst when there is one,
// otherwise only the camera of the being's own rider.
static inline void cameraShake(int being, int type, tInstanceRecord* inst, float scale)
{
    if (type >= 0 && type < 1) {
        static eCamShakeType sShakeTypes[] = {eCST_Avalanche};
        // ONLINE: there is one camera, on one of the riders.
        cGame* game = SSXApp->getGame();
        for (int i = 0; i < game->getAI()->getNumRiders(); i++) {
            cRider* rider = game->getAI()->getRider(i);
            if (rider == 0 || rider->getViewIndex() != 0 || game->getViewMan() == 0) {
                continue;
            }
            if (inst != 0) {
                cInstanceNode* node = inst->m_pActiveNode;
                const t4Matrix* transform = node != 0 ? node->getRootTransform() : &inst->m_fmTransform;
                game->getViewMan()->getView(0)->shakeCamera(sShakeTypes[type], 1.0f, ~(rider->getPosition() - transform->getOffset()) * scale);
            } else if (rider->getAIIndex() == being) {
                game->getViewMan()->getView(0)->shakeCamera(sShakeTypes[type], 1.0f, 0.0f);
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
        cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
        if (node != 0 && node->isMoveNode()) {
            node->addMagnet(*node->getRootTransform(), params->Radius, params->Speed);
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
        cMoveNode* node = inst != 0 ? static_cast<cMoveNode*>(inst->m_pActiveNode) : 0;
        if (node != 0 && node->isMoveNode()) {
            node->addHalo(*params);
        }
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

// ONLINE: a flag is a cloth, which the online engine draws in place of the thing itself.
luno::cLunoVar MakeFlagFunc(int numArgs, luno::cLunoCArg* args)
{
    tInstanceRecord* inst = cWScriptMan::TheWScriptMan->Inst;
    if (inst != 0 && inst->m_pActiveNode == 0) {
        new cHideNode(inst);
    }
    return luno::gLunoNil;
}

// ONLINE: luno/lunovm.cpp's gLunoCFuncHooks, of those that are here.
luno::cLunoVar callScriptFunc(unsigned int function, int numArgs, luno::cLunoCArg* args)
{
    switch (function) {
    case 0: return MakeObjectFunc(numArgs, args);
    case 1: return MakeDebounceFunc(numArgs, args);
    case 2: return MakeDeadFunc(numArgs, args);
    case 3: return MakeAnimObjectFunc(numArgs, args);
    case 6: return MakeAnimTeeterFunc(numArgs, args);
    case 7: return MakeBoostFunc(numArgs, args);
    case 12: return MakeFlagFunc(numArgs, args);
    case 13: return MakeMeshAnimFunc(numArgs, args);
    case 15: return AddRollerFunc(numArgs, args);
    case 16: return MakeParticleFunc(numArgs, args);
    case 17: return AddParentFunc(numArgs, args);
    case 18: return AddChildFunc(numArgs, args);
    case 19: return AddSplineFunc(numArgs, args);
    case 24: return AddBoostFunc(numArgs, args);
    case 25: return AddParticleFunc(numArgs, args);
    case 26: return AddDynamicParticleFunc(numArgs, args);
    case 27: return AIEventFunc(numArgs, args);
    case 28: return SignalFunc(numArgs, args);
    case 29: return HideInstanceFunc(numArgs, args);
    case 30: return PlayAudioFunc(numArgs, args);
    case 31: return AttachAudioFunc(numArgs, args);
    case 32: return ExpireFunc(numArgs, args);
    case 33: return LoseFocusFunc(numArgs, args);
    case 35: return RailFunc(numArgs, args);
    case 44: return SetCurrentInstanceFunc(numArgs, args);
    case 48: return AddRailFunc(numArgs, args);
    case 52: return HasActiveObjectFunc(numArgs, args);
    case 54: return AnimFrameFunc(numArgs, args);
    case 55: return FrameUpdateEventFunc(numArgs, args);
    case 58: return ShowInstanceFunc(numArgs, args);
    case 59: return RiderDistanceFunc(numArgs, args);
    case 60: return RiderSpeedFunc(numArgs, args);
    case 61: return CurrentInstanceFunc(numArgs, args);
    case 69: return RemoveModifierFunc(numArgs, args);
    case 71: return MakeDeadFadeFunc(numArgs, args);
    case 72: return RiderIsHumanFunc(numArgs, args);
    case 73: return DetachAudioFunc(numArgs, args);
    case 74: return RiderInTunnelFunc(numArgs, args);
    case 77: return AIRandomFunc(numArgs, args);
    case 84: return AddFadeFunc(numArgs, args);
    case 87: return AddDebounceFunc(numArgs, args);
    case 90: return AddMagnetFunc(numArgs, args);
    case 91: return CameraShakeFunc(numArgs, args);
    case 97: return AddHaloFunc(numArgs, args);
    case 99: return IsIconEnabledFunc(numArgs, args);
    case 109: return AnimDirFunc(numArgs, args);
    default: return luno::gLunoNil;
    }
}

} // namespace ssx::online::ssx3::game
