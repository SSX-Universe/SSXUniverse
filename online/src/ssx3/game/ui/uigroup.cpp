// Copied from SSX 3 (the decomp's src/ui/uigroup.cpp).
#include "fe/hudworld.h"
#include "ui/uiinput.h"
#include "ui/uiengine.h"
#include "ui/uiscreen.h"
#include "ui/uimenu.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

void cUIGroup::setUIData(tUIBaseObject* data)
{
    cUIThing::setUIData(data);
}

void cUIGroup::setFocus(bool focus)
{
    cListOpSetFocus op(focus);
    mList.traverseFlat(&op);
    mAttr.mFocused = focus != 0;
}

// The group itself, or the first child (searched recursively) with that hash name.
cUIThing* cUIGroup::getObjectByHashName(unsigned int hashName)
{
    if (cUIThing::getObjectByHashName(hashName) != 0) {
        return this;
    }
    cUIThing* child = static_cast<cUIThing*>(mList.first());
    if (child != 0) {
        do {
            cUIThing* found = child->getObjectByHashName(hashName);
            if (found != 0) {
                return found;
            }
            child = static_cast<cUIThing*>(child->next());
        } while (!child->isSentinel());
    }
    return 0;
}

// Refreshes the localised text of every child.
void cUIGroup::updateLocale()
{
    cUIThing* child = static_cast<cUIThing*>(mList.first());
    if (child != 0) {
        do {
            child->updateLocale();
            child = static_cast<cUIThing*>(child->next());
        } while (!child->isSentinel());
    }
}

bool cUIGroup::onInput(const cUIInput* input)
{
    if (isStatic()) {
        return false;
    }
    cListOpOnInput op(input);
    return mList.traverseFlat(&op) != 0;
}

void cUIGroup::render3D(cUIRenderContext* context)
{
    cUIThing* child = static_cast<cUIThing*>(mList.first());
    if (child != 0) {
        while (!child->isSentinel()) {
            child->render3D(context);
            child = static_cast<cUIThing*>(child->next());
        }
    }
}

// Draws the visible children at the group's position.
void cUIGroup::render2D(float x, float y)
{
    cUIThing* child = static_cast<cUIThing*>(mList.first());
    if (child != 0) {
        do {
            if (child->isVisible()) {
                // PORT: anchors.
                float childX = child->mPosition.x + mPosition.x + x;
                if (!portUIAnchorHides(child->mAttr.mAnchor, childX, child->mSize.x)) {
                    float offset = portUIAnchorOffset(child->mAttr.mAnchor, childX);
                    child->render2D(mPosition.x + x + offset, mPosition.y + y);
                }
            }
            child = static_cast<cUIThing*>(child->next());
        } while (!child->isSentinel());
    }
}

// Updates the children, then the group itself.
void cUIGroup::update(unsigned short frame)
{
    cUIThing* child = static_cast<cUIThing*>(mList.first());
    if (child != 0) {
        while (!child->isSentinel()) {
            child->update(frame);
            child = static_cast<cUIThing*>(child->next());
        }
    }
    cUIThing::update(frame);
}

} // namespace ssx::online::ssx3::game
