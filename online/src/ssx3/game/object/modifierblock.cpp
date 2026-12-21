// Copied from SSX 3 (the decomp's src/object/modifierblock.cpp).
#include "common.h"
#include "object/transformmodifier.h"
#include "object/modifierblock.h"
#include "object/movenode.h"
#include "outside.h"
#include "object/splinemodifier.h"
#include "object/parentmodifier.h"
#include "object/rollermodifier.h"
#include "object/magnetmodifier.h"
#include "object/avasplinemodifier.h"
#include "object/physicsmodifier.h"
#include "object/effectmodifier.h"
#include "object/railmodifier.h"

namespace ssx::online::ssx3::game {

tModifierBlock::tModifierBlock()
{
    Effect.Next = 0;
    Effect.Prev = 0;
    Rail.Next = 0;
    Rail.Prev = 0;
    RootTransform = 0;
    UVScroll = 0;
    TexFlip = 0;
    Physics = 0;
}

tModifierBlock::~tModifierBlock()
{
    remTransformModifier();
    remUVScrollModifier();
    remTexFlipModifier();
    remPhysicsModifier();
    remEffectModifier();
    tResourceID id;
    id.m_ID = 0xFFFFFFFF;
    remRailModifier(id);
}

const tBoundBox* tModifierBlock::getBoundBox() const
{
    if (RootTransform) {
        return RootTransform->getBoundBox();
    }
    return 0;
}

void tModifierBlock::setBoundBox(const tBoundBox& boundbox)
{
    if (RootTransform != 0) {
        RootTransform->setBoundBox(boundbox);
    }
}

float tModifierBlock::getRadius() const
{
    if (RootTransform != 0) {
        return RootTransform->getRadius();
    }
    return 0.0f;
}

void tModifierBlock::setRadius(float radius)
{
    if (RootTransform != 0) {
        RootTransform->setRadius(radius);
    }
}

// Updates each modifier; a physics modifier that is no longer active is removed.
void tModifierBlock::preUpdate()
{
    if (RootTransform) {
        RootTransform->update();
    }
    if (UVScroll) {
        UVScroll->update();
    }
    if (TexFlip) {
        TexFlip->update();
    }
    if (Physics) {
        Physics->update();
        if (!Physics->isActive()) {
            remPhysicsModifier();
        }
    }
}

// Updates the effects and rails (each may unlink itself), then the root transform modifier's post-update.
void tModifierBlock::postUpdate()
{
    if (Effect.getNext()) {
        cEffectLink* next;
        for (cEffectLink* link = Effect.getNext(); link; link = next) {
            next = link->getNext();
            static_cast<cEffectModifier*>(link)->update();
        }
    }
    if (Rail.Next) {
        cRailLink* next;
        for (cRailLink* link = Rail.Next; link; link = next) {
            next = link->Next;
            static_cast<cRailModifier*>(link)->update();
        }
    }
    if (RootTransform) {
        RootTransform->postUpdate();
    }
}

// Renders the effects (each may unlink itself) and then the root transform modifier.
void tModifierBlock::render()
{
    if (Effect.getNext()) {
        cEffectLink* next;
        for (cEffectLink* link = Effect.getNext(); link; link = next) {
            next = link->getNext();
            static_cast<cEffectModifier*>(link)->render();
        }
    }
    if (RootTransform) {
        RootTransform->render();
    }
}

bool tModifierBlock::isRootTransformDirty() const
{
    if (RootTransform && RootTransform->isRootTransformDirty()) {
        return true;
    }
    return false;
}

void tModifierBlock::updateRootTransform()
{
    if (RootTransform) {
        RootTransform->updateRootTransform();
    }
}

bool tModifierBlock::isComplete()
{
    if (RootTransform) {
        return RootTransform->isComplete();
    }
    return false;
}

void tModifierBlock::clearComplete()
{
    if (RootTransform != 0) {
        RootTransform->clearComplete();
    }
}

// Passes the signal to every modifier; the next effect is read first in case one unlinks itself.
void tModifierBlock::signal(int signal, float value)
{
    if (RootTransform) {
        RootTransform->signal(signal, value);
    }
    if (UVScroll) {
        UVScroll->signal(signal, value);
    }
    if (TexFlip) {
        TexFlip->signal(signal, value);
    }
    if (Physics) {
        Physics->signal(signal, value);
    }
    cEffectLink* head = Effect.getNext();
    if (head) {
        cEffectLink* link = head;
        cEffectLink* next;
        do {
            next = link->getNext();
            static_cast<cEffectModifier*>(link)->signal(signal, value);
            link = next;
        } while (link);
    }
}

void tModifierBlock::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
    cMoveNode* parent = getParent();
    if (parent != 0) {
        parent->applyForce(info, force);
    }
}

void tModifierBlock::updateIntersectInfo(tIntersectInfo& info)
{
    if (RootTransform != 0) {
        RootTransform->updateIntersectInfo(info);
    }
}

void tModifierBlock::remTransformModifier()
{
    if (RootTransform != 0) {
        delete RootTransform;
        RootTransform = 0;
    }
}

void tModifierBlock::remUVScrollModifier()
{
    if (UVScroll != 0) {
        delete UVScroll;
        UVScroll = 0;
    }
}

void tModifierBlock::remTexFlipModifier()
{
    if (TexFlip != 0) {
        delete TexFlip;
        TexFlip = 0;
    }
}

void tModifierBlock::remPhysicsModifier()
{
    if (Physics != 0) {
        delete Physics;
        Physics = 0;
    }
}

void tModifierBlock::remEffectModifier()
{
    if (Effect.Next != 0) {
        cEffectLink* link = Effect.Next;
        while (link != 0) {
            cEffectLink* next = link->getNext();
            delete link;
            link = next;
        }
    }
}

void tModifierBlock::fadeEffectModifier()
{
    if (Effect.Next != 0) {
        cEffectLink* link = Effect.Next;
        while (link != 0) {
            cEffectLink* next = link->getNext();
            link->fadeEffect();
            link = next;
        }
    }
}

void tModifierBlock::remHaloModifier()
{
    if (Effect.getNext()) {
        cEffectLink* link = Effect.getNext();
        while (link) {
            cEffectLink* next = link->getNext();
            if (link->getType() == 3) { // cHaloModifier::getType()
                delete link;
            }
            link = next;
        }
    }
}

// Deletes the rail attached to splineId, or every rail when splineId is invalid.
void tModifierBlock::remRailModifier(tResourceID splineId)
{
    if (Rail.Next) {
        cRailLink* link = Rail.Next;
        if (splineId != tResourceID::Invalid()) {
            for (; link; link = link->Next) {
                if (static_cast<cRailModifier*>(link)->SplineId == splineId) {
                    delete link;
                    break;
                }
            }
        } else {
            while (link) {
                cRailLink* next = link->Next;
                delete link;
                link = next;
            }
        }
    }
}

// Moves every effect on the other list onto this block, fading each one, and empties the list head.
void tModifierBlock::transferEffectModifier(cEffectLink& effect)
{
    cEffectLink* link = effect.getNext();
    while (link) {
        cEffectLink* next = link->getNext();
        link->fadeEffect();
        Effect.append(link);
        link = next;
    }
    effect.clear();
}

bool tModifierBlock::findRail(tResourceID splineId)
{
    for (cRailLink* link = Rail.Next; link; link = link->Next) {
        if (static_cast<cRailModifier*>(link)->SplineId.m_ID == splineId.m_ID) {
            return true;
        }
    }
    return false;
}

} // namespace ssx::online::ssx3::game
