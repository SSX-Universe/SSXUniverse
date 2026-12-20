// Copied from SSX 3 (the decomp's src/ui/uiengine.cpp).
#include "fe/hudworld.h"
#include "ui/uistate.h"
#include "ui/uiscreen.h"
#include "render/font.h"
#include "ui/uiengine.h"
#include "ui/uiinput.h"
#include "ui/uisound.h"
#include "ui/uitext.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

cUIEngine::cUIEngine()
    : mpCustomInterface(0), mpFontInterface(0), mpInput(0), mpLocaleInterface(0), mpSound(0)
{
    mAnimBank.mpAnimationBlock = 0;
    mAnimBank.mpEngine = this;
}

// Adds the named screen to the state: a new one unless one is passed in.
cUIScreen* cUIEngine::addScreenByHashName(cUIState* state, unsigned int hashName, cUIScreen* screen)
{
    tUIScreenHeader* header = 0;
    for (tUIScreenData& data : Screens) {
        if (data.mHashName == hashName) {
            header = reinterpret_cast<tUIScreenHeader*>(data.mData.data());
            break;
        }
    }
    if (!header) {
        return 0; // ONLINE: only the screens that are used here are kept
    }
    if (!screen) {
        screen = new cUIScreen(state);
    }
    screen->setData(header);
    state->addScreen(screen);
    screen->createAllObjects();
    return screen;
}

// The graphics manager's default draw state (see docs/unnamed_symbols.md).

// Draws the state stack on a 640x480 orthographic screen with the UI's draw state.
void cUIEngine::render2D()
{
    HUDWorld->Graphics.PushDrawState();
    HUDWorld->Graphics.SetDefaultDrawState();
    HUDWorld->Graphics.PushView();
    HUDWorld->Graphics.PushViewport();
    HUDWorld->Graphics.SetViewportOrthographic(0.0f, 0.0f, 640.0f, 480.0f, -1.0f, 1.0f, false, true);
    HUDWorld->Graphics.SetView(t4Matrix());
    HUDWorld->Graphics.SetDepthMask(1);
    HUDWorld->Graphics.SetPixelTest(2, 0, 0x14);
    HUDWorld->Graphics.SetBlendMode(5);
    HUDWorld->Graphics.SetTextureClamp(3);
    mStateStack.render2D();
    HUDWorld->Graphics.PopViewport();
    HUDWorld->Graphics.PopView();
    HUDWorld->Graphics.PopDrawState();
}

void cUIEngine::render3D()
{
    mStateStack.render3D();
}

void cUIEngine::update()
{
    mpInput->update();
    mStateStack.update();
}

cFont* cUIFontInterface::getFontByHashName(unsigned int hashName)
{
    for (char i = 0; i < mFontCount; i++) {
        if (mFontEntry[i].getHashName() == hashName) {
            return mFontEntry[i].getFont();
        }
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
