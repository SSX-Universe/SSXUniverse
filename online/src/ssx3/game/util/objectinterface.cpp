// Copied from SSX 3 (the decomp's src/util/objectinterface.cpp).
#include "common.h"
#include "ai/rider.h"
#include "ai/focusbox.h"
#include "camera/camera.h"
#include "visualfx/avalanche.h"
#include "util/objectinterface.h"
#include "argb.h"
#include "render/graphicsman.h"
#include "outside.h"
#include "ai/being.h"
#include "main/occlude.h"
#include "wscript/wscriptman.h"
#include "world/world.h"

namespace ssx::online::ssx3::game {

void cObjectInterface::runCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect,
    cBeing* being)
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

void cObjectInterface::runScript(const tResourceID& scriptId, tInstanceRecord* instance)
{
    cWScriptMan::TheWScriptMan->runScriptAs(scriptId, instance);
}

void cObjectInterface::runFrameUpdateScript(tInstanceRecord* instance)
{
    cWScriptMan::TheWScriptMan->doOnFrameUpdateScript(instance);
}

int cObjectInterface::getNumBeings()
{
    return SSXApp->getGame()->getAI()->NumberOfRidersAllocated;
}

cBeing* cObjectInterface::getBeing(int index)
{
    return SSXApp->getGame()->getAI()->getRider(index);
}

int cObjectInterface::getAIIndex(cBeing* being)
{
    return being->getAIIndex();
}

const t4Vector& cObjectInterface::getPosition(int index)
{
    return SSXApp->getGame()->getAI()->getRider(index)->getPosition();
}

// The current peak, counted from 1.
int cObjectInterface::getPeakNumber()
{
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    return race->getLocationPeak() + 1;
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
    SSXApp->getGame()->getAI()->getFocusMan()->addfocusinstance(instance);
}

const t4Vector& cObjectInterface::getCameraPosition(int view)
{
    return SSXApp->getGame()->getGameView(view)->getPosition();
}

int cObjectInterface::getNumCameras()
{
    return SSXApp->getGame()->getNumGameView();
}

int cObjectInterface::getCurrentCameraNum()
{
    return SSXApp->getGame()->getCurrentRenderViewNum();
}

float cObjectInterface::getUpdateTime()
{
    return SSXApp->TimerPeriod;
}

float cObjectInterface::getUpdateHz()
{
    return SSXApp->getTimerHz();
}

int cObjectInterface::getAITick()
{
    return SSXApp->getGame()->getAI()->getAITick();
}

cFlagManager* cObjectInterface::getFlagManager()
{
    return SSXApp->getGame()->getFlagManager();
}

void cObjectInterface::makeDead(tInstanceRecord* instance, const tMakeDeadData* data)
{
    game::makeDead(instance, data);
}

cInstanceMan* cObjectInterface::getInstanceMan()
{
    return SSXApp->getGame()->getInstanceMan();
}

void cObjectInterface::getAvaSplineTransform(tInstanceRecord* instance, t4Matrix& matrix)
{
    cAvalanche::getTransform(instance, matrix);
}

// A spinning halo of type 1 or 4 gets a second sprite turning the other way. The degrees-to-radians factor is
// one bit above 0.0174532925f in retail, so its exact value is spelled out.
void cObjectInterface::renderSimpleLightHalo(const t4Vector& position, const t4Vector& colour, int type, float size,
                                             float rotation)
{
    if (!cGraphicsMan::TheGraphicsMan->GetOutCode(position)) {
        tARGB argb(colour.w, colour.x, colour.y, colour.z);
        cGraphicsMan* graphics = GrMan;
        graphics->PushDrawState();
        graphics->SetDrawState(sDrawState::s_defaultDrawState);
        graphics->CurrentDrawState()->depthMaskMode(1);
        graphics->CurrentDrawState()->alphaSortMode(0);
        graphics->CurrentDrawState()->alphaSortRef(0);
        graphics->CurrentDrawState()->blendMode(7);
        graphics->CurrentDrawState()->setDrawLayer(8);
        graphics->CurrentDrawState()->depthTestMode(1);
        graphics->CurrentDrawState()->alphaTestMode(0);
        graphics->CurrentDrawState()->alphaTestRef(0x14);
        graphics->SetTexture(graphics->getEffectTexMap(type + 37), 0);
        if (rotation != 0.0f) {
            graphics->DrawRotatedSprite(position, t2Vector(size, size), t2Vector(0.0f, 0.0f), t2Vector(1.0f, 1.0f),
                                        argb, rotation * 0.0174532942f, 1);
            if (type == 1 || type == 4) {
                graphics->DrawRotatedSprite(position, t2Vector(size, size), t2Vector(0.0f, 0.0f),
                                            t2Vector(1.0f, 1.0f), argb, -rotation * 0.0174532942f, 1);
            }
        } else {
            graphics->DrawSprite(position, t2Vector(size, size), t2Vector(0.0f, 0.0f), t2Vector(1.0f, 1.0f), argb);
        }
        graphics->PopDrawState();
    }
}

// Whether a vis curtain in the occlusion manager's current mask hides the sphere.
bool cObjectInterface::isSphereOccluded(const t4Vector& sphere)
{
    cOcclusionMan* occlusion = SSXApp->getGame()->getOcclusionMan();
    return occlusion->isSphereOccluded(sphere, occlusion->getVisMask());
}

} // namespace ssx::online::ssx3::game
