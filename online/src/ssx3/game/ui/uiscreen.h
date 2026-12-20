// Copied from SSX 3 (the decomp's src/ui/uiscreen.h).
#ifndef UI_UISCREEN_H
#define UI_UISCREEN_H

#include "fe/hudgraphics.h"
#include "ui/uithing.h"
#include "ui/uithread.h"
#include "ui/uimenu.h"
#include "ui/uistate.h"

namespace ssx::online::ssx3::game {

// The keyframe block of a UI screen: a count, then that many variable-size frames.
struct tUIKeyframeBlock {
    /* 0x0 */ unsigned int mNumFrames;
};

// One keyframe's header; mByteSize is the size of the whole frame record.
struct tUIFrameHeader {
    /* 0x0 */ unsigned int mHashID;
    /* 0x4 */ unsigned int mByteSize;
    /* 0x8 */ unsigned short mFrameNumber;
    /* 0xA */ unsigned short mNumKCP;
};

// A loaded UI screen. Only the members used by decompiled code are declared.
// The objects block of a UI screen: a count of the objects that follow.
struct tUIObjectBlock {
    /* 0x0 */ unsigned int mNumObjects;
};

class cUIThing;
class cUIInput;

// The header of one keyframe packet (names from the PSP build). Size 0x4.
struct tUIKCPBase {
    /* 0x0 */ unsigned char mTag;
    /* 0x1 */ unsigned char mPad1_tUIKCPBase;
    /* 0x2 */ unsigned short mPacketSize;
};

// Size 0x8.
struct tUIKCPKeyframeJump : public tUIKCPBase {
    /* 0x4 */ unsigned int mFrameHashName;
};

// Sends an event to the screen's state. Size 0x8.
struct tUIKCPEventTrigger : public tUIKCPBase {
    /* 0x4 */ unsigned int mEvent;
};

// Plays an animation on an object. Field names after the sibling packets (not in the PSP debug info).
struct tUIKCPObjectAnim : public tUIKCPBase {
    /* 0x4 */ unsigned int mAnimHashID;
    /* 0x8 */ unsigned int mObjectHashID;
    /* 0xC */ unsigned int mPlayback;
};

// Moves an object; the channel data follows. Size 0xC.
struct tUIKCPObjectSetPos : public tUIKCPBase {
    /* 0x4 */ unsigned int mObjectHashID;
    /* 0x8 */ unsigned int mNumChannels;
};

// Not in the PSP debug info; the field is named after tUIKCPKeyframeJump's.
struct tUIKCPKeyframeSpawn : public tUIKCPBase {
    /* 0x4 */ unsigned int mFrameHashName;
};

// The start of a screen's file data (PSP layout). Size 0x10.
struct tUIScreenHeader {
    /* 0x0 */ unsigned int mHashID;
    /* 0x4 */ unsigned int mObjectBlockOffset;
    /* 0x8 */ unsigned int mFrameBlockOffset;
    /* 0xC */ unsigned int mAnimBlockOffset;
};

// PSP names; 16 bits as in the PSP build (its constructor uses lhu/sh).
struct tAttrScreen {
    tAttrScreen();
    unsigned short mFocused : 1;
    unsigned short mBufferAlloc : 1; // mpBuffer holds the unpacked screen
};

class cUIScreen : public cListNode {
public:
    // Inline in retail (cUIEngine::addScreenByHashName expands it).
    cUIScreen(cUIState* state)
        : mpBuffer(0)
        , mpScreenHeader(0)
        , mpKeyframeBlock(0)
        , mpObjectBlock(0)
        , mppObjectList(0)
        , mpState(state)
    {
    }
    cUIScreen() {} // PSP
    virtual ~cUIScreen();
    void setFocus(bool focus) { mAttrScreen.mFocused = focus != 0; }
    void setData(tUIScreenHeader* pHeader);
    void createAllObjects();
    cUIThing* createObjectByStruct(tUIBaseObject* data);
    void rootGroupPushBack(cUIThing* thing) { mRootGroup.mList.addToEnd(thing); }
    unsigned short getFrameByLabel(unsigned int hashname);
    tUIFrameHeader* getFrameByIndex(unsigned short frameNumber);
    bool isVisible() const { return mRootGroup.isVisible(); }
    void setVisible(bool visible) { mRootGroup.mAttr.mVisible = visible != 0; }
    cUIEngine* getEngine() { return mpState->getEngine(); }
    cUIState* getParentState() { return mpState; }
    cUIGroup* getRootGroup() { return &mRootGroup; } // PSP name
    void parseObjectAnim(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseEventTrigger(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    cUIThread* getPrimaryThread();
    void playFrameByThread(cUIThread* thread);
    void update();
    virtual bool onInput(const cUIInput* input); // slot 4 (retail vtable 0x494670)
    bool hasFocus() const { return mAttrScreen.mFocused; }
    unsigned int getHashName() const { return mpScreenHeader->mHashID; } // PSP inline (not in its map)
    cUIThing* getObjectByHashName(unsigned int hashname);
    // Creates the object with this hash name from the object block, or returns 0.
    cUIThing* createObjectByHashName(unsigned int hashname);
    cUIThread* playFrame(unsigned short frame, cUIThread::tType type);
    void parseKeyframeSpawn(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void jumpToFrame(unsigned short frame);
    void parseKeyframeJump(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseKeyframePause(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseScreenFocusGain(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseScreenFocusLose(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseObjectSetPos(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseScreenEnd(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseObjectVisible(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseEventAudio(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);
    void parseScreenStart(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread);

    /* 0x0C */ char* mpBuffer;
    /* 0x10 */ tUIScreenHeader* mpScreenHeader;
    /* 0x14 */ tAttrScreen mAttrScreen;
    /* 0x18 */ cList mThreads;
    /* 0x34 */ tUIKeyframeBlock* mpKeyframeBlock;
    /* 0x38 */ tUIObjectBlock* mpObjectBlock;
    /* 0x3C */ cUIThing** mppObjectList;
    /* 0x40 */ cUIGroup mRootGroup;
    /* 0xD0 */ cUIState* mpState; // 0xE0 in the PSP build
};

// Not an inline (retail calls it), but its code sits among these copies.
// A new screen starts focused, with no unpacked buffer of its own.
inline tAttrScreen::tAttrScreen()
{
    mFocused = true;
    mBufferAlloc = false;
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UISCREEN_H */
