// Copied from SSX 3 (the decomp's src/util/objectinterface.cpp).
#include "common.h"
#include "outside.h"
#include "util/objectinterface.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "ai/being.h"

namespace ssx::online::ssx3::game {

void cObjectInterface::runCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect,
    cRider* being)
{
    cWScriptMan::TheWScriptMan->doOnCollideScript(collide, intersect, being);
}

// Runs the instance's on-expire script; returns false if it has none.
bool cObjectInterface::runExpireScript(tInstanceRecord* instance)
{
    if (cWScriptMan::TheWScriptMan->hasOnExpireScript(instance)) {
        cWScriptMan::TheWScriptMan->doOnExpireScript(instance);
        return true;
    }
    return false;
}

// Runs the instance's on-lose-focus script; returns false if it has none.
bool cObjectInterface::runOnLoseFocusScript(tInstanceRecord* instance)
{
    if (cWScriptMan::TheWScriptMan->hasOnLoseFocusScript(instance)) {
        cWScriptMan::TheWScriptMan->doOnLoseFocusScript(instance);
        return true;
    }
    return false;
}

void cObjectInterface::runInitScript(tInstanceRecord* instance)
{
    cWScriptMan::TheWScriptMan->doOnInitScript(instance);
}

void cObjectInterface::runFrameUpdateScript(tInstanceRecord* instance)
{
    cWScriptMan::TheWScriptMan->doOnFrameUpdateScript(instance);
}

int cObjectInterface::getNumBeings()
{
    return SSXApp->getGame()->getAI()->NumberOfRidersAllocated;
}

cRider* cObjectInterface::getBeing(int index)
{
    return SSXApp->getGame()->getAI()->getRider(index);
}

int cObjectInterface::getAIIndex(cRider* being)
{
    return being->getAIIndex();
}

const t4Vector& cObjectInterface::getPosition(int index)
{
    return SSXApp->getGame()->getAI()->getRider(index)->getPosition();
}

cWorld* cObjectInterface::getWorld()
{
    return cWorld::getTheWorld();
}

cBXNash* cObjectInterface::getNash()
{
    return SSXApp->getGame()->getNash();
}

void cObjectInterface::addToFocusBox(tInstanceRecord* instance)
{
    instance->m_iFlags |= 0x100; // ONLINE: see ../../things.cpp
}

float cObjectInterface::getUpdateTime()
{
    return TICK_DT;
}

float cObjectInterface::getUpdateHz()
{
    return SSXApp->getTimerHz();
}

int cObjectInterface::getAITick()
{
    return SSXApp->getGame()->getAI()->getAITick();
}

void cObjectInterface::makeDead(tInstanceRecord* instance, const tMakeDeadData* data)
{
    game::makeDead(instance, data);
}

} // namespace ssx::online::ssx3::game
