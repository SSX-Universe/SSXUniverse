// Copied from SSX 3 (the decomp's src/ui/uistate.cpp).
#include "fe/hudworld.h"
#include "bx/hashname.h"
#include "ui/uistate.h"
#include "ui/uiscreen.h"
#include "ui/uiengine.h"
#include "ui/uiinput.h"
#include "bx/hashname.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

cUIState::cUIState(cUIEngine* engine)
    : mHashName(0), mpEngine(engine), mCurrentCtrl(-1), mCtrlBits(0xF), mpParentState(0)
{
    mpScreen = 0;
    mUserNum = -1;
}

cUIState::cUIState(cUIEngine* engine, cUIState* parentState)
    : mHashName(0), mpEngine(engine), mCurrentCtrl(-1), mCtrlBits(0xF), mpParentState(parentState)
{
    mpScreen = 0;
    mUserNum = -1;
}

cUIState::~cUIState()
{
    mScreens.destroyList();
}

void cUIState::setCtrlBitsByCtrlIndex(char ctrl)
{
    if (ctrl < 0) {
        mCtrlBits = 0xFF;
        return;
    }
    char bit = 1 << ctrl;
    mCtrlBits |= bit;
}

void cUIState::clearCtrlBits(char ctrl)
{
    char mask = ~(1 << ctrl);
    mCtrlBits &= mask;
}

void cUIState::onDestroyScreen()
{
    mScreens.destroyList();
}

void cUIState::onGainFocus(cUIState*)
{
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (screen != 0) {
        onMenuGainFocus(&screen->mRootGroup);
    }
}

void cUIState::onInputAlways(cUIInput *) {}

// Polls both pads (mCtrlBits says which ones may press a key). The first pad with input goes to
// onInputBegin, then to the focused screens until one takes it, and finally to onInputAlways.
void cUIState::onUpdate()
{
    cUIInput* input = getEngine()->mpInput;
    char mask = mCtrlBits;
    for (mCurrentCtrl = 0; mCurrentCtrl < 2; mCurrentCtrl++) {
        input->setPadNum(mCurrentCtrl);
        if (input->isActive() && (input->getKeyReady() || (input->keyPressed() && (mask & 1)))) {
            if (!onInputBegin(input)) {
                cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
                if (screen) {
                    do {
                        if (screen->hasFocus() && screen->onInput(input)) {
                            break;
                        }
                        screen = static_cast<cUIScreen*>(screen->next());
                    } while (!screen->isSentinel());
                }
            }
            onInputAlways(input);
            break;
        }
        mask >>= 1;
    }
    mCurrentCtrl = -1;
}

void cUIState::onMenuGainFocus(cUIGroup* group)
{
    group->setFocus(true);
}

void cUIState::onRender2D()
{
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (screen != 0) {
        onPreRender2D();
        do {
            cUIThing* root = &screen->mRootGroup;
            if (root->isVisible()) {
                root->render2D(0.0f, 0.0f);
            }
            screen = static_cast<cUIScreen*>(screen->next());
        } while (!screen->isSentinel());
    }
}

void cUIState::addScreen(cUIScreen* screen)
{
    mScreens.addToEnd(screen);
}

void cUIState::hideScreens()
{
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (screen != 0) {
        do {
            cUIThing* root = &screen->mRootGroup;
            if (root->isVisible()) {
                root->setVisible(false);
            }
            screen = static_cast<cUIScreen*>(screen->next());
        } while (!screen->isSentinel());
    }
}

void cUIState::showScreens()
{
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (screen != 0) {
        do {
            cUIThing* root = &screen->mRootGroup;
            if (root->isVisible()) {
                root->setVisible(true);
            }
            screen = static_cast<cUIScreen*>(screen->next());
        } while (!screen->isSentinel());
    }
}

void cUIState::updateScreens()
{
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (screen != 0) {
        do {
            screen->update();
            screen = static_cast<cUIScreen*>(screen->next());
        } while (!screen->isSentinel());
    }
}

void cUIState::hideObjSafe(const char* name)
{
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (screen != 0) {
        do {
            cUIThing* thing = screen->getObjectByHashName(GetHashValue32(name));
            if (thing != 0) {
                thing->setVisible(false);
                return;
            }
            screen = static_cast<cUIScreen*>(screen->next());
        } while (!screen->isSentinel());
    }
}

void cUIState::showObjSafe(const char* name)
{
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (screen != 0) {
        do {
            cUIThing* thing = screen->getObjectByHashName(GetHashValue32(name));
            if (thing != 0) {
                thing->setVisible(true);
                return;
            }
            screen = static_cast<cUIScreen*>(screen->next());
        } while (!screen->isSentinel());
    }
}

} // namespace ssx::online::ssx3::game
