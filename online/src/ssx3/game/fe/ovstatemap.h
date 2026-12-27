// Copied from SSX 3 (the decomp's src/fe/ovstatemap.h and cPDATemplate from src/fe/ovstates.h). Changed by hand, see the .cpp.
#ifndef FE_OVSTATEMAP_H
#define FE_OVSTATEMAP_H

#include "fe/hudworld.h"
#include "fe/ovstateeventresults.h"

namespace ssx::online::ssx3::game {

class cUIIcon;
class cUIText;

enum eMapState {
    kMAPSTATE_SELECTPEAK = 0,
    kMAPSTATE_SELECTLOCATION = 2, // ONLINE: there are no goals to choose between
};

// Where the map is shown from (PSP values).
enum eMapStyle {
    kMAPSTYLE_TRANSPORT = 3,
    kMAPSTYLE_EOE_TRANSPORT = 4, // at the bottom of the mountain, from where there is only the way up
};

// One event on the world map (PSP names; as it is in the game's program).
struct tMapLocation {
    /* 0x00 */ int location; // eBELocationID
    /* 0x04 */ int gameMode; // eBEGameMode
    /* 0x08 */ int gameEvent; // eBEGameEvent
    /* 0x0C */ int disableInSingleEvent;
    /* 0x10 */ int useLocationAsLabel;
    /* 0x14 */ char labelName[30];
    /* 0x32 */ char eventDescriptionStr[35];
    /* 0x55 */ char pathName[20];
};
static_assert(sizeof(tMapLocation) == 0x6C);

// Which part of the world a location's picture shows (be/belibrary.h; as it is in the game's program).
struct tBEPictureDB {
    /* 0x00 */ int iLocationID;
    /* 0x04 */ char strFileName[20];
    /* 0x18 */ int numSessionPoints;
    /* 0x1C */ float world_topleft_x;
    /* 0x20 */ float world_topleft_y;
    /* 0x24 */ float world_bottomright_x;
    /* 0x28 */ float world_bottomright_y;
};
static_assert(sizeof(tBEPictureDB) == 0x2C);

// ONLINE: what the map screens ask of the rest of the game, which ../../maps.cpp fills in, and what comes of them.
struct tHUDMap {
    static constexpr int kMostSessions = 8, kNumPictures = 22;
    tMapLocation FreerideLocations[3][8] = {}; // by peak
    tBEPictureDB Pictures[kNumPictures] = {};
    int PeaksTexture = -1, PeakTextures[3] = { -1, -1, -1 };
    int LocationTextures[kMAX_LOCATIONS] = {};
    int NumSessions[kMAX_LOCATIONS] = {};
    t3Vector Sessions[kMAX_LOCATIONS][kMostSessions];
    bool HasSession[kMAX_LOCATIONS][kMostSessions] = {};

    int Location = 0; // where the player is
    t3Vector Player;
    eMapStyle Style = kMAPSTYLE_TRANSPORT;

    int NextLocation = -1, NextSession = 1; // what was chosen
    bool Left = false;                      // without choosing

    const tBEPictureDB* Picture(int location) const
    {
        for (const tBEPictureDB& p : Pictures) {
            if (p.iLocationID == location) {
                return &p;
            }
        }
        return 0;
    }
};

// The frame around the game's menus, over a course.
class cPDATemplate : public cUIState {
public:
    cPDATemplate(cUIEngine* pEngine) : cUIState(pEngine) {}
    virtual void onCreateScreen();
};

class cUITemplate_MAP {
public:
    void onCreateScreen(cUIScreen* screen, cUIState* pState);
    void onUpdate();
    void onGainFocus();
    // 1 when the screen should close.
    int onWidgetEvent(cUIThing* pWidget, unsigned int Event);
    // Hides the map as the screen starts to leave (PSP name).
    void setupScreenExit();
    void init();
    void setWidgetHiliteColor(cUIText* pText);
    void onInputAlways(cUIInput* pInput);
    void onWidgetCreate(cUIThing* pWidget);
    void setupPeakInfo();
    // Colours the map's event paths: the one named by `name` with the highlight colour, the rest with the dim one.
    void showEventPath(const char* pathName);
    void setupPopup();
    void setupLayout();
    int onWidgetMenu(cUIMenu* pMenu, unsigned int Event, unsigned int index);
    bool onGainTransition(bool bFirstTime);
    void setupMenus();
    void setupMenuFocus(eMapState menu);
    void setupLocationInfo();
    void setupMapPic();
    void setWidgetUnHiliteColor(cUIText* pText);

    eMapState mMapState;
    int mPeak;
    tMapLocation mSelectedLocation;
    bool mTransportPopupActive;
    int mMapPicType; // 1: the three peaks; peak + 2: one peak
    int mMapTexture; // ONLINE: the one that is to come up, in place of a file on its way
    bool mMapTextureSet;
    float mMapPicAlpha;
    cUIIcon* mpMap;
    cUIScreen* mpScreen;
    cUIState* mpState;
    bool mScreenExiting;
};

// The overlay that shows the world map to travel (PSP name; it holds the map template as its first member).
class cOVState_TRANSPORT : public cOVState {
public:
    cOVState_TRANSPORT(cUIEngine* pEngine) : cOVState(pEngine) { mMap.init(); }
    virtual void onCreateScreen();
    virtual void onGainFocus(cUIState* pPrevState);
    virtual bool onGainTransition(bool bFirstTime);
    virtual void onInputAlways(cUIInput* pInput);
    virtual void onUpdate();
    virtual void onWidgetCreate(cUIThing* pWidget);
    virtual void onWidgetEvent(cUIThing* pWidget, unsigned int Event);
    virtual int onWidgetMenu(cUIMenu* pMenu, unsigned int Event, unsigned int index);
    virtual void onMenuGainFocus(cUIGroup* pRootGroup) {} // empty in retail

    cUITemplate_MAP mMap;
};

} // namespace ssx::online::ssx3::game

#endif /* FE_OVSTATEMAP_H */
