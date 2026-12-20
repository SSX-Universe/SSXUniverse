// Copied from SSX 3 (the decomp's src/ui/uimenu.h).
#ifndef UI_UIMENU_H
#define UI_UIMENU_H

#include "fe/hudgraphics.h"
#include "ui/uithing.h"

namespace ssx::online::ssx3::game {

class cUIScrollBar;

// A linked list of UI things. Size 0x1C.
class cList {
public:
    cList();
    virtual ~cList() { destroyList(); }

    int size();
    cListNode* first();
    cListNode* last(); // the last node, or 0 when empty (PSP name, by method order)
    cListNode* getByID(int id); // always 0, no callers. PSP name by method order; the PSP emits no body, so the int parameter is inferred from getByIndex
    void* traverseFlat(cListOperator* op);
    void* traverseRecurse(cListOperator* op);
    void clear();
    void destroyList();
    cListNode* getByIndex(int index);
    void addToFront(cListNode* node);
    void addToEnd(cListNode* node);

    /* 0x00 */ cListNode mStart;
    /* 0x0C */ cListNode mEnd;
    // vtable pointer at 0x18
};

// A UI thing holding a list of child things. The PS2 cUIThing is 0xC smaller than the PSP one, so mList is at
// 0x74 (PSP 0x80).
class cUIGroup : public cUIThing {
public:
    cUIGroup() : cUIThing(0, 0) {}
    cUIGroup(cUIScreen* screen, cUIThing* parent) : cUIThing(screen, parent) {} // PSP name
    virtual ~cUIGroup() {}
    virtual cUIThing* getObjectByHashName(unsigned int hashName);
    virtual void* traverseFlat(cListOperator* op) { return op->onListNode(this); }
    virtual void* traverseRecurse(cListOperator* op)
    {
        if (op->onListNode(this)) {
            return this;
        }
        return mList.traverseRecurse(op);
    }
    virtual void updateLocale();
    virtual void render2D(float x, float y);
    virtual void update(unsigned short frame);
    virtual void render3D(cUIRenderContext* context);
    virtual bool onInput(const cUIInput* input);
    virtual void setFocus(bool focus);
    virtual void setUIData(tUIBaseObject* data); // PSP name
    virtual char getType() { return 0x10; } // PSP name

    // Forwarders to mList. getByIndex and addToEnd are PSP names; first, last and addToFront are descriptive
    // (after the cList methods they call).
    cListNode* first() { return mList.first(); }
    cListNode* last() { return mList.last(); }
    cListNode* getByIndex(int index) { return mList.getByIndex(index); }
    void addToFront(cListNode* node) { mList.addToFront(node); }
    void addToEnd(cListNode* node) { mList.addToEnd(node); }

    /* 0x74 */ cList mList;
};

// A menu: a group whose children are selectable items. Only the members used by decompiled code are declared.
class cUIMenu : public cUIGroup {
public:
    // Menu events passed to onWidgetMenu (PSP names).
    enum tUIMenuEvent {
        kISSELECTABLE = 0,
        kISHIGHLIGHTABLE = 1,
        kSCROLLUP = 2,
        kSCROLLDOWN = 3,
        kSCROLLUPDATE = 4,
        kSCROLLCHANGE = 5,
        kONNEXT = 6,
        kONPREVIOUS = 7,
        kONOPTION = 8,
        kONMISC = 9,
    };

    cUIMenu(cUIScreen* screen, cUIThing* parent) : cUIGroup(screen, parent)
    {
        mCreateThread = 0;
        mFlipInput = 0;
        mScrollMenu = 0;
        mDisableDirSound = 0;
        mScrollItemCurrent = 0;
        mScrollItemNum = 0;
        mScrollItemNumVisible = 0;
        mScrollItemOffset = 0;
        mpScrollBar = 0;
        mpSelected = 0;
        mStoredIndex = 0xFF;
    }
    virtual ~cUIMenu() {}
    virtual char getType() { return 0x13; }
    virtual void setFocus(bool focus);
    // PSP names; the PS2 emits these as out-of-line copies in inline/uimenu_3A52A0.
    bool isFlipInput() const { return mFlipInput; }
    void setFlipInput(bool flip) { mFlipInput = flip != 0; }
    bool isDisableDirSound() const { return mDisableDirSound; }
    void setDisableDirSound(bool disable) { mDisableDirSound = disable != 0; }
    bool isCreateThead() const { return mCreateThread; }
    void setCreateThread(bool create) { mCreateThread = create != 0; }
    unsigned char getScrollIndex() const { return mScrollItemCurrent; }
    unsigned char getScrollOffset() const { return mScrollItemOffset; }
    unsigned char getScrollNum() const { return mScrollItemNum; }
    void setScrollIndex(unsigned char index) { mScrollItemCurrent = index; }
    void setScrollNum(unsigned char num) { mScrollItemNum = num; }
    void setScrollOffset(unsigned char offset) { mScrollItemOffset = offset; }
    void setUIData(tUIBaseObject* data);
    virtual void render2D(float x, float y);
    virtual bool onInput(const cUIInput* input);
    void setInputMap(char map);
    void setScrollableMenu(unsigned char numItems);
    void setSelectedByIndex(unsigned char index);
    // Moves the selection to thing; playAnim plays its gain-focus animation instead of jumping to it.
    void setSelected(cUIThing* thing, bool playAnim);
    bool onInputChangeItem(unsigned char index);
    char getSelectedIndex() const { return mScrollItemCurrent; }
    cUIThing* getSelected() const { return mpSelected; }
    unsigned char findFirstHighlightable(unsigned char start);
    unsigned char reverseFindFirstHighlightable(unsigned char start);
    void setScrollBar(cUIScrollBar* scrollBar);
    unsigned char getNext();
    unsigned char getPrev();

    // mAttrMenu (tAttrMenu in the PSP build); declared inline so the chars after it share its word, as on PS2.
    /* 0x90 */ unsigned int mCreateThread : 1;
    /* 0x90 */ unsigned int mFlipInput : 1;
    /* 0x90 */ unsigned int mScrollMenu : 1;
    /* 0x90 */ unsigned int mDisableDirSound : 1;
    /* 0x91 */ char mInputMap[4];
    /* 0x95 */ unsigned char mScrollItemCurrent;
    /* 0x96 */ unsigned char mScrollItemNum;
    /* 0x97 */ unsigned char mScrollItemNumVisible;
    /* 0x98 */ unsigned char mScrollItemOffset;
    /* 0x99 */ char Unknown99[0x3];
    /* 0x9C */ cUIScrollBar* mpScrollBar;
    /* 0xA0 */ cUIThing* mpSelected; // PSP 0xB0
    /* 0xA4 */ unsigned char mStoredIndex; // PSP 0xB4: kept while the menu can't take a selection
};

} // namespace ssx::online::ssx3::game

#endif /* UI_UIMENU_H */
