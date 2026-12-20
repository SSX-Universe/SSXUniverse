// Copied from SSX 3 (the decomp's src/ui/uithing.h).
#ifndef UI_UITHING_H
#define UI_UITHING_H

#include "fe/hudgraphics.h"

namespace ssx::online::ssx3::game {

// Inline methods have out-of-line copies in inline/uithing_* (#pragma implementation).

class cUIScreen;
class cUIEngine;

class cUIAnimation;
class cUIRenderContext;

// The data a cUIThing is built from. Size 0x20.
struct tUIBaseObject {
    /* 0x00 */ unsigned short mTag;
    /* 0x02 */ unsigned short mByteSize;
    /* 0x04 */ unsigned int mHashID;
    /* 0x08 */ int mBaseFlags;
    /* 0x0C */ unsigned short mEventAnims[10];
};
class cUIInput;
class cListNode;

// Visits list nodes (cListOpOnInput, cListOpSetFocus...). Virtual order from the PSP build.
class cListOperator {
public:
    virtual ~cListOperator() {}
    virtual void* onListNode(cListNode* pNode) = 0;
};

// A list node. A list's mStart and mEnd are sentinels; mEnd links to itself. Size 0xC.
class cListNode {
public:
    static void* operator new(size_t size) { return cZeroed::operator new(size); }
    static void operator delete(void* p) { cZeroed::operator delete(p); }
    cListNode()
    {
        mpNext = this;
        mpPrev = this;
    }
    cListNode* next() { return mpNext; }
    cListNode* prev() { return mpPrev; }
    void setNext(cListNode* node) { mpNext = node; }
    void setPrev(cListNode* node) { mpPrev = node; }
    void removeFromList();
    bool isSentinel();

    // The destructor comes first so its call to destroyListNode stays a call, as in retail.
    virtual ~cListNode() { destroyListNode(); }
    void destroyListNode() { removeFromList(); }
    virtual void* traverseFlat(cListOperator* op);
    virtual void* traverseRecurse(cListOperator* op);

    /* 0x0 */ cListNode* mpPrev;
    /* 0x4 */ cListNode* mpNext;
    // vtable pointer at 0x8
};

// Passes the input to a node until one handles it.
class cListOpOnInput : public cListOperator {
public:
    cListOpOnInput(const cUIInput* input) : mpInput(input) {}
    virtual void* onListNode(cListNode* pNode);

    /* 0x4 */ const cUIInput* mpInput; // after cListOperator's vtable pointer at 0x0
};

// Gives or takes the focus on every node it visits.
class cListOpSetFocus : public cListOperator {
public:
    cListOpSetFocus(bool focus) : mFocus(focus) {}
    virtual void* onListNode(cListNode* pNode);

    /* 0x4 */ bool mFocus; // after cListOperator's vtable pointer at 0x0
};

// A UI element. The virtual order is the retail cUIText vtable's (_vt$7cUIText).
class cUIThing : public cListNode {
public:
    // Sound slots for setSound/getSound (PSP names).
    enum tSound {
        kSOUNDERROR = 0,
        kSOUNDSELECT = 1,
        kSOUNDNUM = 2,
    };

    // What a widget handler returns: flags for the default sound and the default keyframer jump (PSP names).
    enum tUIThingResult {
        kDONOTHING = 0,
        kNOFRAMEJUMP = 0,
        kNOSOUND = 0,
        kDEFAULTSOUND = 1,
        kDOONLYSOUND = 1,
        kERRORSOUND = 0x10,
        kDEFAULTFRAMEJUMP = 0x100,
        kDOONLYFRAMEJUMP = 0x100,
        kDODEFAULT = 0x101,
    };

    cUIThing(cUIScreen* screen, cUIThing* parent);

protected:
    // For the derived classes whose constructors aren't declared yet.
    cUIThing() {}

public:
    virtual ~cUIThing();
    virtual void setActive(bool active) { mAttr.mActive = active != 0; }
    virtual void setCached(bool cached) { mAttr.mCached = cached != 0; }
    virtual void setEnabled(bool enabled) { mAttr.mEnabled = enabled != 0; }
    // Inline: cUIMenu::setFocus expands it, and retail keeps an out-of-line copy with the other inlines.
    virtual void setFocus(bool focus) { mAttr.mFocused = focus != 0; }
    virtual void setStatic(bool isStatic) { mAttr.mStatic = isStatic != 0; }
    virtual void setVisible(bool visible) { mAttr.mVisible = visible != 0; }
    virtual void setUIData(tUIBaseObject* data);
    virtual void setColour(const tARGB& colour) { mColour = colour; }
    virtual void setChannelData(unsigned short channel, float value);
    virtual void setChannelDataKCP(unsigned int channel, short* data);
    virtual cUIThing* getObjectByHashName(unsigned int hashName);
    virtual bool onInput(const cUIInput* input) { return false; }
    virtual void updateLocale() {}
    virtual void render2D(float, float) {}
    virtual void render3D(cUIRenderContext *) {}
    virtual void update(unsigned short FrameNum);
    virtual void getSize(t3Vector& size) { size = mSize; }
    virtual void setSize(const t3Vector& size) { mSize = size; }
    // The last slot: pure here (the retail cUIThing vtable has __pure_virtual), each kind returns its own number.
    virtual char getType() = 0;

    // PSP name: the position with every parent's added.
    void getAbsPosition(t3Vector& pos) const;
    void getScale(t3Vector& scale) const { scale = mScale; }
    unsigned short getKeyframerEvent(char event);
    bool playKeyframerEvent(char event);
    void setFrameByPercent(float percent);
    bool isLastAnimFrame();
    cUIEngine* getEngine();
    bool isFocused() const { return mAttr.mFocused; }
    bool isActive() const { return mAttr.mActive; }
    bool isHorizontal() const { return !mAttr.mOrientation; } // orientation 0
    bool isVertical() const { return mAttr.mOrientation; }     // PSP name
    bool isVisible() const { return mAttr.mVisible; }
    bool isStatic() const { return mAttr.mStatic; }
    // Inline: cUIText::getTextExtent expands it, and retail keeps an out-of-line copy with the other inlines.
    bool isCached() const { return mAttr.mCached; }
    bool isWrap() const { return mAttr.mWrap; }
    bool isEnabled() const { return mAttr.mEnabled; }
    cUIScreen* getScreen() { return mpScreen; }
    void setSound(char index, int soundId);
    int getSound(char index) const;
    unsigned int getHashName() const { return mHashName; }
    void setHashName(unsigned int hashName) { mHashName = hashName; }
    void setDrawLayer(unsigned char layer) { mAttr.mLayer = layer; }
    unsigned char getDrawLayer() const { return mAttr.mLayer; }
    // PSP names.
    enum tOrientation {
        kORIENTATION_HORIZONTAL = 0,
        kORIENTATION_VERTICAL = 1,
    };
    void setOrientation(tOrientation orientation) { mAttr.mOrientation = orientation; }
    void setWrap(bool wrap) { mAttr.mWrap = wrap; }
    unsigned char getPivot() const { return mAttr.mPivot; }
    void setPivot(unsigned char pivot) { mAttr.mPivot = pivot; }
    void setScale(const t3Vector& scale) { mScale = scale; }
    void getColour(tARGB& colour) { colour = mColour; }
    // PSP names.
    const tARGB& getColour() const { return mColour; }
    void setRadAngle(float angle) { mAngle.z = angle; }
    float getRadAngle() const { return mAngle.z; }
    void setParent(cUIThing* parent) { mpParent = parent; }
    cUIThing* getParent() { return mpParent; }
    cUIAnimation* getAnimation() { return mpAnim; }
    void setMiscData(int data) { mMiscData = data; }
    int getMiscData() const { return mMiscData; }
    void deleteAnimation();
    bool isPlayingAnimation() { return mpAnim != 0; } // no PSP name: July 17 retail symbol
    void playAnimation(cUIAnimation* anim, unsigned char status, unsigned short frame, bool loop);
    void applyPivot(t3Vector* pos, const t3Vector& size);
    void setPosition(const t3Vector& pos) { mPosition = pos; }
    void getPosition(t3Vector& pos) const { pos = mPosition; }

    // The PSP build has mHashName at 0x3C.
    // Size 4.
    struct tAttrThing {
        // The default attributes: visible, active and enabled, pivot 9 (PSP statement order).
        tAttrThing()
        {
            mOrientation = 1;
            mWrap = 0;
            mCached = mFocused = mStatic = mLayer = 0;
            mEnabled = 1;
            mActive = mVisible = 1;
            mPivot = 9;
            mAnchor = 0;
        }

        unsigned int mOrientation : 1;
        unsigned int mActive : 1;
        unsigned int mCached : 1;
        unsigned int mEnabled : 1;
        unsigned int mFocused : 1;
        unsigned int mStatic : 1;
        unsigned int mVisible : 1;
        unsigned int mWrap : 1;
        unsigned int mLayer : 5;
        unsigned int mPivot : 6;
        unsigned int mAnchor : 3; // PORT: ePortUIAnchor (ps2/ui.h)
    };

    /* 0x0C */ cUIAnimation* mpAnim;
    /* 0x10 */ unsigned char mAnimPlaybackStatus;
    /* 0x14 */ tAttrThing mAttr;
    /* 0x18 */ int mMiscData;
    /* 0x1C */ tARGB mColour;
    /* 0x2C */ t3Vector mAngle;
    /* 0x38 */ unsigned int mHashName;
    /* 0x3C */ unsigned short* mpEvents;
    /* 0x40 */ cUIThing* mpParent;
    /* 0x44 */ t3Vector mPosition;
    /* 0x50 */ t3Vector mScale;
    /* 0x5C */ cUIScreen* mpScreen;
    /* 0x60 */ t3Vector mSize;
    /* 0x6C */ int mSound[2];
};

// Out of class because they need cUIThing.
inline void* cListOpOnInput::onListNode(cListNode* pNode)
{
    if (static_cast<cUIThing*>(pNode)->onInput(mpInput)) {
        return pNode;
    }
    return 0;
}

inline void* cListOpSetFocus::onListNode(cListNode* pNode)
{
    static_cast<cUIThing*>(pNode)->setFocus(mFocus);
    return 0;
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UITHING_H */
