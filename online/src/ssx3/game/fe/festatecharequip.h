// Copied from SSX 3 (the decomp's src/fe/festatecharequip.h, and cFEStateBackground from src/fe/festatebackground.h).
// Changed by hand, see the .cpp.
#ifndef FE_FESTATECHAREQUIP_H
#define FE_FESTATECHAREQUIP_H

#include "fe/hudworld.h"

#include <string>
#include <vector>

namespace ssx::online::ssx3::game {

class cUIText;
class cUIIcon;

// What is behind every screen of the front end, with the snowflakes.
class cFEStateBackground : public cUIState {
public:
    cFEStateBackground(cUIEngine* engine) : cUIState(engine) {}
    virtual void onCreateScreen();
};

// A piece of equipment in the list. ONLINE: as the player's wardrobe has it.
struct tEquipItem {
    std::u16string mName;
    bool mFolder = false, mEquipped = false;
    bool mFits = true;     // can be put on, or taken off, as things are
    int mTextureID = -1;   // its picture
    bool operator==(const tEquipItem&) const = default;
};

// The character equipment screen. ONLINE: only equipping is left of it, not the store; what is in the lists and which of
// it is chosen come from outside, and where the rider and the board are is ../../wardrobe.cpp's.
class cFEStateCharEquip : public cUIState {
public:
    cFEStateCharEquip(cUIEngine* pEngine);
    virtual void onCreateScreen();
    virtual void onGainFocus(cUIState* previous);
    virtual void onUpdate();
    virtual void onWidgetCreate(cUIThing* widget);
    virtual void onWidgetEvent(cUIThing* widget, unsigned int event);
    virtual int onWidgetMenu(cUIMenu* menu, unsigned int event, unsigned int item);

    // ONLINE: whether the screen has all that the rest of this needs, as the file may be damaged.
    bool isComplete();
    // ONLINE: opens a list, by the name over it (empty for the first one's own), and has other things in the open one.
    void openList(const std::u16string& heading, const std::vector<tEquipItem>& items);
    void changeItems(const std::vector<tEquipItem>& items);
    void select(int index);

    void updateHelpText();
    void updateItemInfo(); // descriptive name
    void updateEquipInfo(); // descriptive name
    int drawEquipRows();          // fills the visible rows
    void refreshMenu(int unknown1, int unknown2); // descriptive name
    void drawEquipRow(int row); // descriptive name
    void updateHeading();

    // PSP names.
    cUIText* mpTitleText = 0;
    cUIText* mpHelpText = 0;
    cUIText* mpHeading = 0;
    cUIMenu* mpMenu = 0;
    cUIThing* mpPointsGroup = 0;
    cUIThing* mpSmallIconPreviewGroup = 0;
    cUIIcon* mpSmallBoltIcon = 0;
    cUIText* mpBoltNameWidgets[6] = {};
    cUIIcon* mpBoltCheckWidgets[6] = {};
    cUIText* mpSelectText = 0; // ONLINE: what the buttons do, to be pressed there
    cUIText* mpPreviousText = 0;
    std::u16string mHeading;
    std::vector<tEquipItem> mItems;
    int mNumItems = 0;
    bool mLoading = false; // ONLINE: whether the rider isn't shown yet as they are dressed
    const cTextureElement* mpCheckMarkElem; // PSP name: "checkbox"
    const cTextureElement* mpEmptyBoxElem; // PSP name: "empty box"
};

} // namespace ssx::online::ssx3::game

#endif /* FE_FESTATECHAREQUIP_H */
