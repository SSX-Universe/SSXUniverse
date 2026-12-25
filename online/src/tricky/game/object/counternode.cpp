// Copied from SSX Tricky's decomp (object/counternode.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "object/courseplay.h"
#include "object/counternode.h"
#include "object/railmannode.h"
#include "object/scriptnode.h"
#include "ps2/tick.h"

namespace ssx::online::tricky::game {
cControllerNode::cControllerNode(const int bucket, const int type, tInstanceRecord* inst)
    : cBxSortObjNode(bucket, type)
{
    Instance = inst;
    activeNode(inst) = this;
}

cControllerNode::~cControllerNode()
{
    clearActiveNode(Instance);
}

// Gives the instance the flags back that it started with, and deletes the node.
void cControllerNode::loseFocus()
{
    Instance->m_iFlags &= INST_START_FLAGS;
    Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
    Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
    delete this;
}

// The same, unless the instance has a script for it. It stays active with its group.
void cControllerNode::expire(const bool runscript)
{
    if (runscript && runExpireScript()) {
        return;
    }
    Instance->m_iFlags &= INST_START_FLAGS | INST_GROUP_ACTIVE;
    Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
    Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
    delete this;
}

bool cControllerNode::runExpireScript()
{
    int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnExpire);
    if (script >= 0) {
        cScriptNode::startScript(script, Instance);
        return true;
    }
    return false;
}

void cControllerNode::signal(int signal, float arg)
{
    if (signal == kNodeSignal_Start) {
        Instance->m_iFlags &= ~INST_STOPPED;
    } else if (signal == kNodeSignal_Stop) {
        Instance->m_iFlags |= INST_STOPPED;
    }
}

// Attaches the instance to this node unless another node already drives it.
void cControllerNode::setActiveNode(tInstanceRecord* inst)
{
    if (inst != 0 && activeNode(inst) == 0) {
        activeNode(inst) = this;
    }
}

// Detaches the instance from this node if this is the node driving it.
void cControllerNode::clearActiveNode(tInstanceRecord* inst)
{
    if (inst != 0 && activeNode(inst) == this) {
        activeNode(inst) = 0;
    }
}

float cControllerNode::intersectInstance(cBoarder* rider, tIntersectInfo* info)
{
    return cCoursePlay::Playing->Ground->riderIn(*rider, Instance, info);
}

void cControllerNode::runCollideScript(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnCollide);
    if (script != -1) {
        cScriptNode::run(kBucket_Objects, script, Instance, rider, start, end);
    }
}

void cControllerNode::makeThisDead()
{
    tInstanceRecord* inst = Instance;
    delete this;
    new cDeadNode(inst, 0);
}

void makeDead(tInstanceRecord* inst, const tMakeDeadData* data)
{
    switch (data->Type) {
    case kMakeDead_Remove:
        if (activeNode(inst) != 0) {
            if (activeNode(inst)->ObjNodeType == ATYPE_DEAD) {
                break;
            }
            delete activeNode(inst);
        }
        inst->m_iFlags &= INST_START_FLAGS | INST_GROUP_ACTIVE;
        inst->m_iFlags = inst->m_iFlags | (inst->m_iFlags >> INST_START_SHIFT) | INST_DRAWN_BY_COURSE;
        break;
    case kMakeDead_Expire:
        if (activeNode(inst) != 0) {
            activeNode(inst)->expire(true);
        }
        break;
    case kMakeDead_Dead:
        if (activeNode(inst) != 0) {
            if (activeNode(inst)->ObjNodeType == ATYPE_DEAD) {
                break;
            }
            delete activeNode(inst);
        }
        new cDeadNode(inst, 0);
        break;
    case kMakeDead_DeadAndStopped:
        if (activeNode(inst) != 0) {
            if (activeNode(inst)->ObjNodeType == ATYPE_DEAD) {
                break;
            }
            delete activeNode(inst);
        }
        new cDeadNode(inst, 1);
        break;
    case kMakeDead_Restore:
        if (activeNode(inst) != 0) {
            if (activeNode(inst)->ObjNodeType == ATYPE_DEAD || activeNode(inst)->ObjNodeType == ATYPE_RESTORE) {
                break;
            }
            delete activeNode(inst);
        }
        new cRestoreNode(inst);
        break;
    }
}

cDeadNode::cDeadNode(tInstanceRecord* inst, int stopped) : cControllerNode(kBucket_Dead, ATYPE_DEAD, inst)
{
    Instance->m_iFlags &= ~INST_COLLISION;
    Instance->m_iFlags &= ~INST_DRAWN_BY_COURSE;
    Instance->m_iFlags |= INST_DRAWN_BY_NODE;
    if (stopped) {
        Instance->m_iFlags |= INST_STOPPED;
    }
}

cDeadNode::~cDeadNode()
{
    Instance->m_iFlags &= ~INST_COLLISION;
    Instance->m_iFlags &= ~INST_DRAWN_BY_COURSE;
    Instance->m_iFlags |= INST_DRAWN_BY_NODE;
}

cRestoreNode::cRestoreNode(tInstanceRecord* inst) : cControllerNode(kBucket_Objects, ATYPE_RESTORE, inst)
{
    Instance->m_iFlags &= ~INST_COLLISION;
    Instance->m_iFlags &= ~INST_DRAWN_BY_COURSE;
    Instance->m_iFlags |= INST_DRAWN_BY_NODE;
}

cRestoreNode::~cRestoreNode()
{
}

cCounterNode::cCounterNode(const int bucket, tInstanceRecord* inst, tMakeCounterData* data)
    : cControllerNode(bucket, ATYPE_COUNTER, inst)
{
    Count = static_cast<short>(data->StartCount);
    Counted = 0;
    Timeout = static_cast<int>(data->Timeout * 60.0f);
}

void cCounterNode::update()
{
    if (Count <= 0) {
        int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnTrigger);
        if (script >= 0) {
            cScriptNode::startScript(script, Instance);
            if (cCoursePlay::Playing->isGone(this)) { // ONLINE
                return;
            }
        }
        expire(false);
    } else if (tickFrame60() && Timeout > 0 && --Timeout == 0) {
        expire(true);
    }
}

void cCounterNode::loseFocus()
{
    if (Timeout >= 0) {
        Instance->m_iFlags &= INST_START_FLAGS;
        Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
        Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
        delete this;
    }
}

void cCounterNode::expire(const bool runscript)
{
    if (runscript && runExpireScript()) {
        return;
    }
    Instance->m_iFlags &= INST_START_FLAGS | INST_GROUP_ACTIVE;
    Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
    Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
    delete this;
}

// Counts the node down. Two of the signals count each argument from 1 to 10 once only, one of those only after the argument
// before it.
void cCounterNode::signal(int signal, float arg)
{
    int bit = 0;
    bool decrement = false;
    if (arg == 1.0f) {
        bit = 0x1;
    } else if (arg == 2.0f) {
        bit = 0x2;
    } else if (arg == 3.0f) {
        bit = 0x4;
    } else if (arg == 4.0f) {
        bit = 0x8;
    } else if (arg == 5.0f) {
        bit = 0x10;
    } else if (arg == 6.0f) {
        bit = 0x20;
    } else if (arg == 7.0f) {
        bit = 0x40;
    } else if (arg == 8.0f) {
        bit = 0x80;
    } else if (arg == 9.0f) {
        bit = 0x100;
    } else if (arg == 10.0f) {
        bit = 0x200;
    }
    if (signal == kCounterSignal_CountOnce) {
        if (!(Counted & bit)) {
            Counted |= bit;
            decrement = true;
        }
    } else if (signal == kCounterSignal_CountInOrder) {
        if (!(Counted & bit)) {
            if (arg == 1.0f) {
                Counted |= 1;
                decrement = true;
            } else if (Counted & (bit >> 1)) {
                Counted |= bit;
                decrement = true;
            }
        }
    } else if (signal == kCounterSignal_Count) {
        decrement = true;
    } else {
        cControllerNode::signal(signal, arg);
    }
    if (decrement && Count > 0) {
        Count--;
    }
}

} // namespace ssx::online::tricky::game
