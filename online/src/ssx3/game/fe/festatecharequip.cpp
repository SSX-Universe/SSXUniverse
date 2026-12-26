// Copied from SSX 3 (the decomp's src/fe/festatecharequip.cpp, and cFEStateBackground from src/fe/festatetitle.cpp).
// Changed by hand: without the store and the points that limit an outfit, which SSX Online has neither of, and with what
// there is to wear from outside (the header says how).
#include "fe/festatecharequip.h"

#include "bx/hashname.h"
#include "ui/uiicon.h"
#include "ui/uimenu.h"
#include "ui/uiscreen.h"
#include "ui/uitext.h"

namespace ssx::online::ssx3::game {

static const char* kEquipCheckWidgetNames[6] = { "1", "2", "3", "4", "5", "6" };
static const char* kEquipCheckIconNames[6] = { "check1", "check2", "check3", "check4", "check5", "check6" };
// (fe/all_in_one_fe.cpp)
static const tARGB kColourEnabled(1.0f, 1.0f, 1.0f, 1.0f);

// ONLINE: these help texts of the game's belong here, but it has the same one for both, about the bars that aren't here:
// "This item is equipped." and "This item is available to equip." Their names aren't known.
static const unsigned int kHelpEquipped = 0x5AE1A82, kHelpAvailable = 0xAE0875C;

void cFEStateBackground::onCreateScreen()
{
    cUIScreen* screen = getEngine()->addScreenByHashName(this, GetHashValue32("snowanim"), 0);
    if (screen) {
        screen->playFrame(0, cUIThread::kTHREAD_PRIMARY);
    }
}

cFEStateCharEquip::cFEStateCharEquip(cUIEngine* pEngine) : cUIState(pEngine)
{
    setHashName(0xE);
    mpCheckMarkElem = getEngine()->getElement(GetHashValue32("checkbox"));
    mpEmptyBoxElem = getEngine()->getElement(GetHashValue32("empty box"));
}

void cFEStateCharEquip::onCreateScreen()
{
    cUIEngine* engine = mpEngine;
    cUIScreen* screen = engine->addScreenByHashName(this, GetHashValue32("12equ_char"), 0);
    if (screen)
        screen->playFrame(0, cUIThread::kTHREAD_PRIMARY);
}

bool cFEStateCharEquip::isComplete()
{
    for (int i = 0; i < 6; i++) {
        if (!mpBoltNameWidgets[i] || !mpBoltCheckWidgets[i])
            return false;
        if (!mpMenu || mpBoltNameWidgets[i]->getParent() != mpMenu)
            return false;
    }
    return mpMenu->mScrollItemNumVisible == 6 && mpHeading && mpHelpText;
}

void cFEStateCharEquip::onGainFocus(cUIState* previous)
{
    if (mpSmallIconPreviewGroup) // initInventoryPreview
        mpSmallIconPreviewGroup->setVisible(true);
    refreshMenu(1, 1);
    cUIState::onGainFocus(previous);
}

// ONLINE: every widget is asked what it is before it is taken for that.
void cFEStateCharEquip::onWidgetCreate(cUIThing* widget)
{
    unsigned int hashName = widget->getHashName();
    cUIText* text = widget->getType() == 0x17 ? static_cast<cUIText*>(widget) : 0;
    cUIIcon* icon = widget->getType() == 0x11 ? static_cast<cUIIcon*>(widget) : 0;
    // ONLINE: the launcher goes back with circle, where the game has triangle.
    if (icon && icon->getElement() && icon->getElement() == getEngine()->getElement(GetHashValue32("triangle NML"))
        && getEngine()->getElement(GetHashValue32("circle NML")))
        icon->setTextureByHashValue(GetHashValue32("circle NML"));
    if (hashName == GetHashValue32("title equip character")) {
        mpTitleText = text;
        if (text)
            mpTitleText->setUnicodeStringByID(GetHashValue32("kT_CMNEquipGear"));
    } else if (hashName == GetHashValue32("helptext")) {
        mpHelpText = text;
        widget->setVisible(false);
    } else if (hashName == GetHashValue32("btext3")) {
        mpSelectText = text;
    } else if (hashName == GetHashValue32("btext4")) {
        mpPreviousText = text;
    } else if (hashName == GetHashValue32("btext5") || hashName == GetHashValue32("ps2sq") || hashName == GetHashValue32("xby")
               || hashName == GetHashValue32("ngcy")) {
        widget->setVisible(false); // to the store
    } else if (hashName == GetHashValue32("heading")) {
        mpHeading = text;
        updateHeading();
    } else if (hashName == GetHashValue32("MnuGroups")) {
        if (widget->getType() == 0x13) {
            mpMenu = static_cast<cUIMenu*>(widget);
            mpMenu->setScrollableMenu(mNumItems);
        }
    } else if (hashName == GetHashValue32("buytotals")) {
        widget->setVisible(false);
    } else if (hashName == GetHashValue32("bolt01")) {
        mpSmallBoltIcon = icon;
    } else if (hashName == GetHashValue32("barandpoints")) {
        mpPointsGroup = widget;
        widget->setVisible(false);
    } else if (hashName == GetHashValue32("equip btm left")) {
        mpSmallIconPreviewGroup = widget;
        widget->setVisible(false);
    } else if (hashName == GetHashValue32("points")) {
        widget->setVisible(false);
    } else if (hashName == GetHashValue32("largeshape")) {
        widget->setVisible(false);
    } else {
        for (int i = 0; i < 6; i++) {
            if (hashName == GetHashValue32(kEquipCheckWidgetNames[i]) && text) {
                mpBoltNameWidgets[i] = text;
                widget->setMiscData(i);
                if (i < mNumItems) {
                    drawEquipRow(i);
                } else {
                    mpBoltNameWidgets[i]->setVisible(false);
                }
                return;
            }
            if (hashName == GetHashValue32(kEquipCheckIconNames[i]) && icon) {
                mpBoltCheckWidgets[i] = icon;
                if (i < mNumItems) {
                    drawEquipRow(i);
                } else {
                    widget->setVisible(false);
                }
                return;
            }
        }
    }
}

void cFEStateCharEquip::onUpdate()
{
    cUIState::onUpdate();
    cUIScreen* screen = static_cast<cUIScreen*>(mScreens.first());
    if (!screen)
        return;
    cUIThing* loadingText = screen->getObjectByHashName(GetHashValue32("loading text"));
    if (loadingText)
        loadingText->setVisible(mLoading);
}

void cFEStateCharEquip::onWidgetEvent(cUIThing* widget, unsigned int event)
{
    if (!widget)
        return;
    if (event == cUIState::kONGAINFOCUS)
        updateItemInfo();
}

int cFEStateCharEquip::onWidgetMenu(cUIMenu* menu, unsigned int event, unsigned int item)
{
    int index = item;
    switch (event) {
    case cUIMenu::kSCROLLUP:
    case cUIMenu::kSCROLLDOWN:
        refreshMenu(0, 0);
        return cUIThing::kDEFAULTSOUND;
    case cUIMenu::kISSELECTABLE:
        return index < mNumItems && !mItems[index].mFolder;
    case cUIMenu::kISHIGHLIGHTABLE:
        if (index == 0 || mNumItems == 0 || index < mNumItems)
            return cUIThing::kDEFAULTSOUND;
        return cUIThing::kDONOTHING;
    }
    return cUIThing::kDEFAULTFRAMEJUMP;
}

void cFEStateCharEquip::openList(const std::u16string& heading, const std::vector<tEquipItem>& items)
{
    mHeading = heading;
    updateHeading();
    mItems = items;
    mNumItems = static_cast<int>(mItems.size() < 255 ? mItems.size() : 255); // the menu counts them in a byte
    refreshMenu(1, 1);
}

void cFEStateCharEquip::changeItems(const std::vector<tEquipItem>& items)
{
    if (items.size() != mItems.size()) {
        openList(std::u16string(mHeading), items);
        return;
    }
    mItems = items;
    refreshMenu(0, 1);
}

void cFEStateCharEquip::select(int index)
{
    if (mpMenu && mpMenu->isFocused() && index >= 0 && index < mNumItems && index != static_cast<unsigned char>(mpMenu->getSelectedIndex()))
        mpMenu->setSelectedByIndex(static_cast<unsigned char>(index));
}

void cFEStateCharEquip::updateHelpText()
{
    if (mpHelpText) {
        mpHelpText->setVisible(true);
        int index = static_cast<unsigned char>(mpMenu->getSelectedIndex());
        if (index >= mNumItems) {
            mpHelpText->setAsciiString("");
        } else if (mItems[index].mFolder) {
            mpHelpText->setUnicodeStringByID(GetHashValue32("kT_FEHELPChooseCatContinue"));
        } else if (mItems[index].mEquipped) {
            mpHelpText->setUnicodeStringByID(kHelpEquipped);
        } else if (mItems[index].mFits) {
            mpHelpText->setUnicodeStringByID(kHelpAvailable);
        } else {
            mpHelpText->setUnicodeStringByID(GetHashValue32("kT_FEHELPRemoveItems"));
        }
    }
}

void cFEStateCharEquip::updateItemInfo()
{
    updateEquipInfo();
    updateHelpText();
}

void cFEStateCharEquip::updateEquipInfo()
{
    if (mpMenu && mpSmallBoltIcon) {
        mpSmallBoltIcon->setVisible(false);
        int index = static_cast<unsigned char>(mpMenu->getSelectedIndex());
        if (index < mNumItems && !mItems[index].mFolder && mItems[index].mTextureID > 0) {
            mpSmallBoltIcon->setVisible(true);
            mpSmallBoltIcon->setTexture(mItems[index].mTextureID);
        }
    }
}

int cFEStateCharEquip::drawEquipRows()
{
    int rows = 0;
    for (int i = mpMenu->mScrollItemOffset; rows < 6 && i < mNumItems; i++, rows++)
        drawEquipRow(rows);
    return rows;
}

void cFEStateCharEquip::refreshMenu(int reset, int select)
{
    if (mpMenu) {
        for (int i = 0; i < 6; i++) {
            if (!mpBoltNameWidgets[i] || !mpBoltCheckWidgets[i])
                return; // ONLINE
            mpBoltNameWidgets[i]->setVisible(false);
            mpBoltCheckWidgets[i]->setVisible(false);
        }
        if (reset) {
            if (mNumItems == 0)
                mpMenu->setScrollableMenu(1);
            else
                mpMenu->setScrollableMenu(mNumItems);
        }
        int rows = drawEquipRows();
        int row;
        if (rows == 0) {
            mpBoltNameWidgets[0]->setVisible(true);
            mpBoltNameWidgets[0]->setColour(kColourEnabled);
            mpBoltNameWidgets[0]->setUnicodeStringByID(GetHashValue32("kT_FEEmpty"));
            mpMenu->mScrollItemNum = 1;
            mpMenu->mScrollItemOffset = 0;
            row = 0;
            rows = 1;
        } else {
            row = mpMenu->mScrollItemCurrent - mpMenu->mScrollItemOffset;
        }
        if (!(row < rows))
            row = rows - 1;
        if (!(row > -1))
            row = 0;
        if (reset)
            row = 0;
        if (select)
            mpMenu->setSelectedByIndex(mpMenu->mScrollItemOffset + row);
    }
}

void cFEStateCharEquip::drawEquipRow(int row)
{
    int offset = mpMenu ? mpMenu->mScrollItemOffset : 0;
    if (offset + row >= mNumItems)
        return; // ONLINE
    const tEquipItem& item = mItems[offset + row];
    cUIText* text = mpBoltNameWidgets[row];
    cUIIcon* icon = mpBoltCheckWidgets[row];
    const cTextureElement* element = 0;
    if (!item.mFolder && (item.mFits || item.mEquipped))
        element = item.mEquipped ? mpCheckMarkElem : mpEmptyBoxElem;
    if (text) {
        text->setUnicodeString(reinterpret_cast<const unsigned short*>(item.mName.c_str()));
        text->narrow(300.0f); // ONLINE: for names longer than the game's
        text->setVisible(true);
    }
    if (icon) {
        if (element) {
            icon->setVisible(true);
            icon->setElement(element);
        } else {
            icon->setVisible(false);
        }
    }
}

void cFEStateCharEquip::updateHeading()
{
    if (mpHeading) {
        if (mHeading.empty()) {
            mpHeading->setUnicodeStringByID(GetHashValue32("kT_FECategories"));
        } else {
            mpHeading->setUnicodeString(reinterpret_cast<const unsigned short*>(mHeading.c_str()));
        }
    }
}

} // namespace ssx::online::ssx3::game
