// Copied from SSX 3 (the decomp's src/fe/ovstatemapclass.h).
#ifndef FE_OVSTATEMAPCLASS_H
#define FE_OVSTATEMAPCLASS_H

#include "fe/ovstatemap.h"

namespace ssx::online::ssx3::game {

// The session points of where the player is.
class cOVState_MAP : public cOVState {
public:
    cOVState_MAP(cUIEngine* pEngine) : cOVState(pEngine) {}
    virtual void onUpdate();
    virtual void onCreateScreen();
    virtual void onDestroyScreen();
    void setupPopup();
    void setupPlayerIndicator();
    void setupLocalSessionList();
    void setupMapPic();
    virtual void onGainFocus(cUIState* pPrevState);
    virtual bool onGainTransition(bool bFirstTime);
    virtual void onInputAlways(cUIInput* pInput);
    void showIndicators();
    void setupScreenExit();
    void cleanupIndicators();
    void setWidgetHiliteColor(cUIText* pText);
    void setWidgetUnHiliteColor(cUIText* pText);
    virtual void onMenuGainFocus(cUIGroup*) {}
    virtual void onWidgetEvent(cUIThing* pWidget, unsigned int Event);
    virtual int onWidgetMenu(cUIMenu* pMenu, unsigned int Event, unsigned int index);

    bool mSessionPopupActive;
    int mSessionPointsOnPic;
    int mMapTexture; // ONLINE: the one that is to come up, in place of a file on its way
    bool mMapTextureSet;
    float mMapPicAlpha;
    cUIIcon* mpMap;
    int mSelectedSessionPoint;
    bool mScreenExiting;
    cUIIcon* mpPlayerIcon = 0;
    cUIIcon* mpSessionIcons[tHUDMap::kMostSessions] = {};
    cUIIcon* mpSessionHighlights[tHUDMap::kMostSessions] = {};
    t3Vector mHighlightOriginalPos[tHUDMap::kMostSessions];
    float mIndicatorSize;
    float mIndicatorSizeDiff;
};

} // namespace ssx::online::ssx3::game

#endif /* FE_OVSTATEMAPCLASS_H */
