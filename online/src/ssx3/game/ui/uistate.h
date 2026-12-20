// Copied from SSX 3 (the decomp's src/ui/uistate.h).
#ifndef UI_UISTATE_H
#define UI_UISTATE_H

#include "fe/hudgraphics.h"
#include "ui/uithing.h"
#include "ui/uimenu.h"

namespace ssx::online::ssx3::game {

class cUIGroup;
class cUIInput;
class cUIListBox;
class cUIPair;
class cUIMenu;
class cUIScreen;
class cUIThing;
class cUIEngine;

// cUIState::onWidgetMenu's body (inline in the original header; its callers only match through an inline).
static inline int defaultWidgetMenuResult()
{
    return 0x101;
}

// A front-end state. Virtual order from the retail vtable: slots 2 and 3 are cListNode's traverseFlat and
// traverseRecurse. Only the members used by decompiled code are declared.
class cUIState : public cListNode {
protected:
    // For the derived classes whose constructors aren't declared yet.
    cUIState() {}

public:
    // Widget events passed to onWidgetEvent (PSP names).
    enum tUIStateEvent {
        kONGAINFOCUS = 1,
        kONLOSEFOCUS = 2,
        kONSTART = 3,
        kONSELECT = 4,
        kONNEXT = 5,
        kONPREV = 6,
        kONOPTION = 7,
        kONMISC = 8,
        kONCHANGE = 9,
        kONMENUPREVITEM = 10,
        kONMENUNEXTITEM = 11,
        kONKEYBOARDKEY = 12,
        kONKEYBOARDEND = 13,
        kONKEYBOARDCANCEL = 14,
        kONSCREENPOPUPOPTION0 = 15,
        kONSCREENPOPUPOPTION1 = 16,
        kONSCREENPOPUPOPTION2 = 17,
        kONSCREENPOPUPOPTION3 = 18,
        kONSCREENPOPUPOPTION4 = 19,
        kONSCREENPOPUPPREV = 20,
        kONPOPUPCREATE = 21,
        kONPOPUPDESTROY = 22,
    };

    // The state's mode (PSP names).
    enum tUIStateMode {
        kNONE = 0,
        kPENDINGNEXT = 1,
        kPENDINGCREATE = 2,
        kGAINFOCUS = 3,
        kGAINTRANSITION = 4,
        kUPDATE = 5,
        kLOSETRANSITION = 6,
        kLOSEFOCUS = 7,
        kNOFOCUS = 8,
    };

    // PSP name and layout: bit fields from the least significant bit in one 16-bit word. Its constructor sets every
    // bit, which retail folds into one sh of 0x218 (visible, first time, mode 2).
    struct tAttrState {
        tAttrState()
        {
            mPopFloor = false;
            mEnabled = mIsPopup = mHasPopup = mPendingDelete = mExplicit = mPushCheck = false;
            mMode = 2;
            mVisible = true;
            mFirstTime = true;
        }
        /* 0x0 */ unsigned short mIsPopup : 1;
        /* 0x0 */ unsigned short mHasPopup : 2;
        /* 0x0 */ unsigned short mVisible : 1;
        /* 0x0 */ unsigned short mFirstTime : 1;
        /* 0x0 */ unsigned short mEnabled : 1;
        /* 0x0 */ unsigned short mExplicit : 1;
        /* 0x0 */ unsigned short mPendingDelete : 1;
        /* 0x0 */ unsigned short mMode : 6;
        /* 0x0 */ unsigned short mPushCheck : 1;
        /* 0x0 */ unsigned short mPopFloor : 1;
    };

    cUIState(cUIEngine* engine);
    cUIState(cUIEngine* engine, cUIState* parentState);
    cUIEngine* getEngine() { return mpEngine; }
    void setParentState(cUIState* parentState) { mpParentState = parentState; } // PSP name
    cUIState* getParentState() { return mpParentState; }
    unsigned int getHashName() const { return mHashName; }
    void setHashName(unsigned int hashName) { mHashName = hashName; }
    void setCurrentCtrl(char ctrl) { mCurrentCtrl = ctrl; }
    char getCurrentCtrl() { return mCurrentCtrl; }
    void setAllCtrlBits(char bits) { mCtrlBits = bits; }
    unsigned int getMiscData() const { return miMiscData; }
    void setEnabled(bool enabled) { mAttrState.mEnabled = enabled; }
    void setFirstTime(bool firstTime) { mAttrState.mFirstTime = firstTime; }
    void setVisible(bool visible) { mAttrState.mVisible = visible; }
    // PSP names; retail emits their copies in inline/uistate_3A5800.
    unsigned char getCtrlBitMask() const { return mCtrlBits; }
    void setMiscData(unsigned int data) { miMiscData = data; }
    bool hasPopup() const { return mAttrState.mHasPopup != 0; }
    bool isVisible() const { return mAttrState.mVisible; }
    void setExplicit(bool isExplicit) { mAttrState.mExplicit = isExplicit; }
    void setMode(unsigned char mode) { mAttrState.mMode = mode; }
    void setUserNum(char userNum) { mUserNum = userNum; }
    char getUserNum() const { return mUserNum; } // PSP name
    unsigned char getMode() const { return mAttrState.mMode; }
    bool isPopup() const { return mAttrState.mIsPopup; }
    void setPopup(bool isPopup) { mAttrState.mIsPopup = isPopup; }
    void incrementPopup() { mAttrState.mHasPopup++; }
    // Descriptive names (no PSP or July 17 name): the popup count and the pop-floor bit's setter.
    void decrementPopup()
    {
        if (mAttrState.mHasPopup) {
            mAttrState.mHasPopup--;
        }
    }
    unsigned char numPopup() const { return mAttrState.mHasPopup; }
    void setHasPopup(unsigned char count) { mAttrState.mHasPopup = count; }
    void setPopFloor(bool popFloor) { mAttrState.mPopFloor = popFloor; }
    bool isEnabled() const { return mAttrState.mEnabled; }
    bool isExplicit() const { return mAttrState.mExplicit; }
    void setPushCheck(bool pushCheck) { mAttrState.mPushCheck = pushCheck; }
    bool isPopFloor() const { return mAttrState.mPopFloor; }
    void setPendingDelete(bool pendingDelete) { mAttrState.mPendingDelete = pendingDelete; }
    bool isPendingDelete() const { return mAttrState.mPendingDelete; }
    bool isFirstTime() const { return mAttrState.mFirstTime; }
    bool isPushCheck() const { return mAttrState.mPushCheck; }

    // Show or hide the named screen object, if there is one.
    void updateScreens();
    // Set the visibility of every screen whose root group is visible (PSP names; inlined there).
    void hideScreens();
    void showScreens();
    void showObjSafe(const char* name);
    void hideObjSafe(const char* name);
    void addScreen(cUIScreen* screen);
    cUIScreen* getScreen() { return mpScreen; } // PSP name
    virtual ~cUIState();
    virtual void onCreateScreen() {}
    virtual void onDestroyScreen();
    virtual void onGainFocus(cUIState*);
    virtual bool onGainTransition(bool) { return false; }
    virtual bool onInputBegin(cUIInput *) { return false; }
    virtual void onInputAlways(cUIInput *);
    virtual bool onLoseTransition() { return false; }
    virtual void onLoseFocus(cUIState *) {}
    virtual void onUpdate();
    virtual void onMenuGainFocus(cUIGroup*);
    virtual void onPreRender2D() {}
    virtual void onRender2D();
    virtual bool onScreenEvent(cUIScreen *, unsigned int) { return false; }
    virtual void onPopupEvent(cUIState *, unsigned int) {}
    virtual void onWidgetCreate(cUIThing *) {}
    virtual void onWidgetEvent(cUIThing *, unsigned int) {}
    virtual int onWidgetMenu(cUIMenu *, unsigned int, unsigned int) { return 0x101; }
    virtual int onWidgetPair(cUIPair *, unsigned int) { return 0x101; }
    virtual int onWidgetListBox(cUIListBox *, unsigned int) { return 0x101; }
    virtual void* getData(int) { return 0; }
    virtual int handleEvent(int, void *) { return 0; }

    // Unnamed (not out of line in the PSP build): let a controller in (all of them when negative) or shut it out.
    void setCtrlBitsByCtrlIndex(char ctrl);
    void clearCtrlBits(char ctrl);

    /* 0x0C */ unsigned int mHashName;
    /* 0x10 */ cUIEngine* mpEngine;
    /* 0x14 */ char mCurrentCtrl;
    /* 0x15 */ unsigned char mCtrlBits; // one bit per controller the state listens to
    /* 0x16 */ char Unknown16[0x2];
    /* 0x18 */ unsigned int miMiscData;
    /* 0x1C */ tAttrState mAttrState;
    /* 0x20 */ cUIState* mpParentState;
    /* 0x24 */ cList mScreens;
    /* 0x40 */ cUIScreen* mpScreen;
    /* 0x44 */ char mUserNum;
};

} // namespace ssx::online::ssx3::game

#endif /* UI_UISTATE_H */
