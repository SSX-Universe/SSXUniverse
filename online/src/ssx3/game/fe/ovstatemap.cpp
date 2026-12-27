// Copied from SSX 3 (the decomp's src/fe/ovstatemap.cpp, and cPDATemplate from src/fe/ovstates.cpp). Changed by hand: the
// map is only there to travel by, so the goals of each peak, the events, what was won and what is locked are left out, and a
// peak leads straight to its freeride locations. Pictures are at hand (HUDWorld->Map) rather than read in the background,
// and where the player wants to go is left there too. Things of a screen may be missing, as the file may be damaged.
#include "fe/ovstatemap.h"
#include "fe/ovstatemapclass.h"

#include "bx/hashname.h"
#include "ui/uiicon.h"
#include "ui/uiinput.h"
#include "ui/uimenu.h"
#include "ui/uiscreen.h"
#include "ui/uisound.h"
#include "ui/uitext.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

// The text colours of the map screens (fe/all_in_one_fe2.cpp).
static const tARGB kMAPCOLOR_HIGHLIGHTED(1.0f, 1.0f, 1.0f, 1.0f);
static const tARGB kMAPCOLOR_REGULAR(1.0f, 0.0f, 0.0f, 0.0f);

static cUIThing* thingOf(cUIScreen* screen, const char* name, char type)
{
    cUIThing* thing = screen ? screen->getObjectByHashName(GetHashValue32(name)) : 0;
    return thing && thing->getType() == type ? thing : 0;
}
static cUIText* textOf(cUIScreen* screen, const char* name) { return static_cast<cUIText*>(thingOf(screen, name, 0x17)); }
static cUIMenu* menuOf(cUIScreen* screen, const char* name) { return static_cast<cUIMenu*>(thingOf(screen, name, 0x13)); }
static cUIIcon* iconOf(cUIScreen* screen, const char* name) { return static_cast<cUIIcon*>(thingOf(screen, name, 0x11)); }

static void setString(cUIScreen* screen, const char* name, const char* id)
{
    if (cUIText* text = textOf(screen, name)) {
        text->setUnicodeStringByID(GetHashValue32(id));
    }
}

static int peakOf(int location)
{
    for (const tBELocationDB& l : cBELibrary::locationDB) {
        if (l.locationID == location) {
            return l.segmentID;
        }
    }
    return 0;
}

static const char* nameOf(int location)
{
    for (const tBELocationDB& l : cBELibrary::locationDB) {
        if (l.locationID == location) {
            return l.locationName;
        }
    }
    return "";
}

static void playSound(cUIEngine* engine, int sound)
{
    if (engine->mpSound) {
        engine->mpSound->playSound(sound);
    }
}

// The highlighted answer of a confirm popup has its art shown.
static void showAnswer(cUIState* state, bool yes)
{
    for (const char* part : { "x", "a", "na" }) {
        char name[32];
        snprintf(name, sizeof(name), "ConfirmMenu_%s_%s", yes ? "Yes" : "No", part);
        state->showObjSafe(name);
        snprintf(name, sizeof(name), "ConfirmMenu_%s_%s", yes ? "No" : "Yes", part);
        state->hideObjSafe(name);
    }
}

static void setupAnswers(cUIScreen* screen)
{
    int data = 0;
    for (const char* name : { "ConfirmMenu_Yes", "ConfirmMenu_No" }) {
        if (cUIText* text = textOf(screen, name)) {
            text->setMiscData(data);
            text->setColour(kMAPCOLOR_REGULAR);
        }
        data++;
    }
}

void cPDATemplate::onCreateScreen()
{
    setHashName(0x29);
    mpScreen = getEngine()->addScreenByHashName(this, GetHashValue32("PDATemplate"), 0);
    if (mpScreen) {
        mpScreen->playFrame(0, cUIThread::kTHREAD_PRIMARY);
    }
    cUIScreen* background = getEngine()->addScreenByHashName(this, GetHashValue32("bganim1"), 0);
    if (background) {
        background->playFrame(0, cUIThread::kTHREAD_NORMAL);
    }
    if (cUIText* text = textOf(mpScreen, "temperature")) {
        // ONLINE: always the first of the made-up temperatures, which the game has fall a degree each minute.
        text->setAsciiString("-10\xB0" "C");
    }
}

void cUITemplate_MAP::init()
{
    mPeak = peakOf(HUDWorld->Map->Location);
}

void cUITemplate_MAP::onCreateScreen(cUIScreen* screen, cUIState* pState)
{
    mpState = pState;
    mpScreen = screen;
    mMapState = kMAPSTATE_SELECTPEAK;
    mTransportPopupActive = false;
    mSelectedLocation = HUDWorld->Map->FreerideLocations[0][0];
    mMapPicType = 0;
    mMapTexture = -1;
    mMapTextureSet = false;
    mMapPicAlpha = 0.0f;
    mpMap = iconOf(mpScreen, "MapPic");
    if (mpMap) {
        mpMap->setVisible(false);
    }
    mScreenExiting = false;
    setupLayout();
    setupMapPic();
    setupPopup();
    setupPeakInfo();
    mpState->hideObjSafe("feart");
    mpState->showObjSafe("title_title");
    if (HUDWorld->Map->Style == kMAPSTYLE_EOE_TRANSPORT) {
        mpState->hideObjSafe("pdabtext2");
        mpState->hideObjSafe("pdaps2tri");
        mpState->hideObjSafe("pdaxbb");
        mpState->hideObjSafe("pdangcb");
    }
    mpState->hideObjSafe("PEAKno");
    mpState->hideObjSafe("pdaPEAKno back");
    mpState->hideObjSafe("fePEAKno back");
    mpState->hideObjSafe("SP_GameInfo");
    mpState->hideObjSafe("HelpText");
    mpState->hideObjSafe("peak1outline");
    mpState->hideObjSafe("peak2outline");
    mpState->hideObjSafe("peak3outline   ");
    mpState->hideObjSafe("P1you are here");
    mpState->hideObjSafe("P2you are here");
    mpState->hideObjSafe("P3you are here");
    mpState->hideObjSafe("SP_InfoDataTitle");
}

// The peak list runs from the last peak to the first and starts on the current location's peak.
void cUITemplate_MAP::onWidgetCreate(cUIThing* pWidget)
{
    if (pWidget && pWidget->getHashName() == GetHashValue32("SP_PeakList") && pWidget->getType() == 0x13) {
        static_cast<cUIMenu*>(pWidget)->setSelectedByIndex(2 - mPeak);
    }
}

bool cUITemplate_MAP::onGainTransition(bool bFirstTime)
{
    if (bFirstTime) {
        setupMenuFocus(mMapState);
        setupMenus();
        setupLocationInfo();
    }
    return false;
}

void cUITemplate_MAP::onGainFocus()
{
    setupMenuFocus(mMapState);
}

// Tags the peak and location menu items with their indices, filling in the location items' labels.
void cUITemplate_MAP::setupMenus()
{
    char name[32];
    for (int peak = 0; peak < 3; peak++) {
        snprintf(name, sizeof(name), "Peak%d", peak + 1);
        if (cUIText* text = textOf(mpScreen, name)) {
            text->setMiscData(peak);
            setWidgetUnHiliteColor(text);
        }
        for (int index = 0; index < 8; index++) {
            const tMapLocation& location = HUDWorld->Map->FreerideLocations[peak][index];
            snprintf(name, sizeof(name), "Peak%dFreerideLoc%d", peak + 1, index);
            cUIText* text = textOf(mpScreen, name);
            if (!text) {
                continue;
            }
            if (location.location == kMAX_LOCATIONS) { // an empty slot
                text->setStatic(true);
                continue;
            }
            setWidgetUnHiliteColor(text);
            text->setAsciiString(location.labelName[0] ? location.labelName : nameOf(location.location));
            text->setMiscData(index);
        }
    }
    setupAnswers(mpScreen);
}

void cUITemplate_MAP::setupScreenExit()
{
    mScreenExiting = true;
    mMapTextureSet = false;
    if (mpMap) {
        mpMap->setVisible(false);
    }
}

// Widget events: 5 selects, 6 goes back, 1 and 2 highlight and unhighlight.
int cUITemplate_MAP::onWidgetEvent(cUIThing* pWidget, unsigned int Event)
{
    if (!pWidget) {
        return 0;
    }
    cUIEngine* engine = mpState->getEngine();
    cUIText* text = pWidget->getType() == 0x17 ? static_cast<cUIText*>(pWidget) : 0;
    switch (Event) {
    case cUIState::kONNEXT:
        playSound(engine, 6);
        if (mTransportPopupActive) {
            if (pWidget->getMiscData() == 0) {
                HUDWorld->Map->NextLocation = mSelectedLocation.location;
                HUDWorld->Map->NextSession = 1; // cGFUserSelectState: the top of the run
                setupScreenExit();
            } else {
                mTransportPopupActive = false;
                setupMenuFocus(mMapState);
                setupLayout();
                setupPopup();
            }
        } else if (mMapState == kMAPSTATE_SELECTPEAK) {
            if (pWidget->getMiscData() >= 0 && pWidget->getMiscData() < 3) {
                mPeak = pWidget->getMiscData();
                setupMenuFocus(kMAPSTATE_SELECTLOCATION); // ONLINE: rather than its goals
                setupLayout();
                setupMapPic();
            }
        } else if (pWidget->getMiscData() >= 0 && pWidget->getMiscData() < 8) {
            mTransportPopupActive = true;
            mSelectedLocation = HUDWorld->Map->FreerideLocations[mPeak][pWidget->getMiscData()];
            setupMenuFocus(mMapState);
            setupLayout();
            setupPopup();
        }
        break;
    case cUIState::kONPREV:
        if (mTransportPopupActive) {
            mTransportPopupActive = false;
            setupMenuFocus(mMapState);
            setupLayout();
            setupPopup();
            break;
        }
        if (mMapState == kMAPSTATE_SELECTLOCATION) {
            setupMenuFocus(kMAPSTATE_SELECTPEAK);
            setupLayout();
            setupMapPic();
            break;
        }
        if (HUDWorld->Map->Style == kMAPSTYLE_EOE_TRANSPORT) {
            break;
        }
        setupScreenExit();
        return 1;
    case cUIState::kONGAINFOCUS:
        setWidgetHiliteColor(text);
        if (mTransportPopupActive) {
            showAnswer(mpState, pWidget->getMiscData() == 0);
        } else if (mMapState == kMAPSTATE_SELECTLOCATION) {
            // Moves the highlight bar level with the widget.
            if (cUIThing* bar = mpScreen->getObjectByHashName(GetHashValue32("ehl"))) {
                t3Vector pos;
                t3Vector barPos;
                pWidget->getPosition(pos);
                bar->getPosition(barPos);
                barPos.y = pos.y + 100.0f;
                bar->setPosition(barPos);
            }
        }
        break;
    case cUIState::kONLOSEFOCUS:
        setWidgetUnHiliteColor(text);
        break;
    }
    return 0;
}

int cUITemplate_MAP::onWidgetMenu(cUIMenu* pMenu, unsigned int Event, unsigned int index)
{
    if (Event == cUIMenu::kONNEXT || Event == cUIMenu::kONMISC || Event == cUIMenu::kONOPTION) {
        return cUIThing::kDONOTHING;
    }
    return cUIThing::kDODEFAULT;
}

// Up or down redraws whichever page of the map is showing.
void cUITemplate_MAP::onInputAlways(cUIInput* pInput)
{
    if (pInput->isUp() || pInput->isDown()) {
        if (mMapState == kMAPSTATE_SELECTPEAK) {
            setupPeakInfo();
            setupLayout();
        } else {
            setupLocationInfo();
        }
    }
}

// Fades the map picture in with the peak outlines, and shows the "you are here" marker of the current peak.
void cUITemplate_MAP::onUpdate()
{
    static const char* const kOutlines[] = { "peak1outline", "peak2outline", "peak3outline   " };
    if (mMapTextureSet) {
        if (mMapPicAlpha < 1.0f) {
            mMapPicAlpha += 0.1f;
        }
        if (mpMap) {
            tARGB colour = mpMap->mColour;
            colour.A = mMapPicAlpha;
            mpMap->setColour(colour);
            mpMap->setVisible(true);
        }
        if (mMapState == kMAPSTATE_SELECTPEAK) {
            for (const char* name : kOutlines) {
                mpState->showObjSafe(name);
            }
        } else {
            mpState->showObjSafe("Indicators");
        }
    } else {
        mMapPicAlpha = 0.0f;
        if (mpMap) {
            mpMap->setVisible(false);
        }
        if (mMapState == kMAPSTATE_SELECTPEAK) {
            for (const char* name : kOutlines) {
                mpState->hideObjSafe(name);
            }
        } else {
            mpState->hideObjSafe("Indicators");
        }
    }

    if (!mScreenExiting) {
        const int here = peakOf(HUDWorld->Map->Location);
        for (int i = 0; i < 3; i++) {
            char name[32];
            snprintf(name, sizeof(name), "P%dyou are here", i + 1);
            if (mMapTextureSet && mMapState == kMAPSTATE_SELECTPEAK && i == here) {
                mpState->showObjSafe(name);
            } else {
                mpState->hideObjSafe(name);
            }
        }
        if (mMapTexture >= 0 && !mMapTextureSet && mpMap) {
            mpMap->setTexture(mMapTexture);
            mMapTextureSet = true;
            mMapPicAlpha = 0.0f;
        }
    }
}

// Shows the pieces of the page for the map state: the peak list or a peak's locations, with their subtitle and
// peak indicators.
void cUITemplate_MAP::setupLayout()
{
    mpState->hideObjSafe("SP_Info");
    mpState->hideObjSafe("SelectPeakGoal");
    mpState->hideObjSafe("SE_Info");
    mpState->hideObjSafe("Locks");
    // ONLINE: there is no more to say about a place.
    mpState->hideObjSafe("maptab");
    mpState->hideObjSafe("pdamaptab back");
    if (mMapState == kMAPSTATE_SELECTPEAK) {
        setString(mpScreen, "SubTitle", "kT_240SelectPeak");
        mpState->showObjSafe("SelectPeak");
        mpState->hideObjSafe("SelectEvent");
        mpState->hideObjSafe("Indicators");
        return;
    }
    setString(mpScreen, "SubTitle", "kT_FESelFREvent");
    mpState->hideObjSafe("SelectPeak");
    mpState->showObjSafe("SelectEvent");
    mpState->showObjSafe("Indicators");
    setupLocationInfo();
    for (int peak = 0; peak < 3; peak++) {
        char name[32];
        snprintf(name, sizeof(name), "peak%dindicators", peak);
        if (peak == mPeak) {
            mpState->showObjSafe(name);
        } else {
            mpState->hideObjSafe(name);
        }
    }
}

// Hides every menu of the map and gives the focus to the one for the new state (the transport popup's
// confirm menu while it is up).
void cUITemplate_MAP::setupMenuFocus(eMapState menu)
{
    mMapState = menu;
    const auto close = [&](const char* name) {
        if (cUIMenu* m = menuOf(mpScreen, name)) {
            m->setFocus(false);
            m->setVisible(false);
        }
    };
    const auto open = [&](const char* name) {
        if (cUIMenu* m = menuOf(mpScreen, name)) {
            m->setOrientation(cUIThing::kORIENTATION_VERTICAL);
            m->setFocus(true);
            m->setVisible(true);
        }
    };
    close("SP_PeakList");
    char name[32];
    for (int peak = 1; peak <= 3; peak++) {
        snprintf(name, sizeof(name), "SPG_Peak%dGoals", peak);
        close(name);
        for (const char* event : { "Race", "Freestyle", "Freeride" }) {
            snprintf(name, sizeof(name), "Peak%d%sLocations", peak, event);
            close(name);
        }
    }
    close("ConfirmMenu");
    if (mTransportPopupActive) {
        open("ConfirmMenu");
    } else if (mMapState == kMAPSTATE_SELECTPEAK) {
        setupPeakInfo();
        open("SP_PeakList");
    } else {
        snprintf(name, sizeof(name), "Peak%dFreerideLocations", mPeak + 1);
        open(name);
    }
}

// Has the picture the map state needs come up, if it isn't the one that is there.
void cUITemplate_MAP::setupMapPic()
{
    const int type = mMapState == kMAPSTATE_SELECTPEAK ? 1 : mPeak + 2;
    if (mMapPicType != type) {
        mMapPicType = type;
        mMapTexture = type == 1 ? HUDWorld->Map->PeaksTexture : HUDWorld->Map->PeakTextures[mPeak];
        mMapTextureSet = false;
    }
}

// Shows or hides the confirm popup for moving to another area.
void cUITemplate_MAP::setupPopup()
{
    if (!mTransportPopupActive) {
        mpState->hideObjSafe("ConfirmPopup");
        return;
    }
    mpState->showObjSafe("ConfirmPopup");
    if (cUIMenu* menu = menuOf(mpScreen, "ConfirmMenu")) {
        menu->setSelectedByIndex(0);
    }
    mpState->hideObjSafe("Popup1");
    mpState->showObjSafe("Popup2");
    setString(mpScreen, "P2_TransportNow", "kT_MAPTransArea");
    mpState->hideObjSafe("ConfirmMenu_No_x");
    setString(mpScreen, "ConfirmMenu_Yes", "kT_CMNYes");
    mpState->showObjSafe("ConfirmMenu_No");
}

// The peak list's art. ONLINE: with nothing won, locked or left to do, so without its boxes, checks and locks.
void cUITemplate_MAP::setupPeakInfo()
{
    if (mTransportPopupActive) {
        mpState->hideObjSafe("SP_PeakList Art");
        mpState->hideObjSafe("phl");
    } else {
        mpState->showObjSafe("SP_PeakList Art");
        mpState->showObjSafe("phl");
    }
    mpState->hideObjSafe("Locks");
    mpState->hideObjSafe("peaklistcheck0");
    for (int peak = 0; peak < 4; peak++) {
        char name[32];
        for (const char* part : { "peaklist check%d", "peaklist emptybox%d", "lock%d" }) {
            snprintf(name, sizeof(name), part, peak);
            mpState->hideObjSafe(name);
        }
    }
    if (cUIThing* mountain = mpScreen ? mpScreen->getObjectByHashName(GetHashValue32("Mountain")) : 0) {
        mountain->setStatic(true);
        mountain->setVisible(false);
    }
    mpState->hideObjSafe("PEAKno");
    mpState->hideObjSafe("pdaPEAKno back");
    mpState->hideObjSafe("fePEAKno back");
    // ONLINE: its line of help is about goals.
    mpState->hideObjSafe("HelpText");
}

void cUITemplate_MAP::showEventPath(const char* pathName)
{
    const tARGB col0(1.0f, 0.8901961445808411f, 0.16470588743686676f, 0.03529411926865578f);
    const tARGB col1(1.0f, 0.8705883026123047f, 0.5176470875740051f, 0.13333334028720856f);
    for (const tMapLocation& location : HUDWorld->Map->FreerideLocations[mPeak]) {
        if (!location.pathName[0]) {
            continue;
        }
        if (cUIThing* obj = mpScreen->getObjectByHashName(GetHashValue32(location.pathName))) {
            obj->setColour(strcmp(location.pathName, pathName) == 0 ? col0 : col1);
        }
    }
}

// Fills the location panel for the selected location: what it is, the help line and its path.
void cUITemplate_MAP::setupLocationInfo()
{
    if (mTransportPopupActive) {
        mpState->hideObjSafe("Peak Locations Art");
        mpState->hideObjSafe("ehl");
    } else {
        mpState->showObjSafe("Peak Locations Art");
        mpState->showObjSafe("ehl");
    }
    for (int i = 0; i < 8; i++) {
        char box[32];
        snprintf(box, sizeof(box), "SE_check%d", i);
        mpState->hideObjSafe(box);
        snprintf(box, sizeof(box), "SE_box%d", i);
        mpState->hideObjSafe(box);
    }
    if (mMapState != kMAPSTATE_SELECTLOCATION) {
        return;
    }
    mpState->showObjSafe("PEAKno");
    mpState->showObjSafe("pdaPEAKno back");
    mpState->showObjSafe("HelpText");
    char name[32];
    snprintf(name, sizeof(name), "Peak%dFreerideLocations", mPeak + 1);
    const cUIMenu* menu = menuOf(mpScreen, name);
    const int index = menu && menu->getScrollIndex() < 8 ? menu->getScrollIndex() : 0;
    const tMapLocation& location = HUDWorld->Map->FreerideLocations[mPeak][index];
    const char* kind = "kT_CMNStateFreeRide";
    if (location.location >= kLOCATION_HUB_A && location.location <= kLOCATION_HUB_E) {
        setString(mpScreen, "HelpText", "kT_CMNHELPStations");
    } else {
        setString(mpScreen, "HelpText", location.eventDescriptionStr);
        // cBENewRaceInterface::getLocationPeakSlot: what is held there.
        if (location.location <= kLOCATION_ERA5) {
            kind = "kT_cmnRaceCaps";
        } else if (location.location <= kLOCATION_ESS3) {
            kind = "kT_cmnSlopeCaps";
        } else if (location.location <= kLOCATION_EBA3) {
            kind = "kT_cmnBigAirCaps";
        } else if (location.location <= kLOCATION_EHP3) {
            kind = "kT_cmnPipeCaps";
        }
    }
    setString(mpScreen, "PEAKno", kind);
    showEventPath(location.pathName);
}

void cUITemplate_MAP::setWidgetHiliteColor(cUIText* pText)
{
    if (pText) {
        pText->setColour(kMAPCOLOR_HIGHLIGHTED);
    }
}

void cUITemplate_MAP::setWidgetUnHiliteColor(cUIText* pText)
{
    if (pText) {
        pText->setColour(kMAPCOLOR_REGULAR);
    }
}

void cOVState_TRANSPORT::onCreateScreen()
{
    mpScreen = getEngine()->addScreenByHashName(this, GetHashValue32("Map"), 0);
    if (mpScreen) {
        mpScreen->playFrame(0, cUIThread::kTHREAD_PRIMARY);
    }
    mMap.onCreateScreen(mpScreen, this);
}

// ONLINE: called while the screen is being made too, before the map has it.
void cOVState_TRANSPORT::onWidgetCreate(cUIThing* pWidget)
{
    mMap.onWidgetCreate(pWidget);
}

bool cOVState_TRANSPORT::onGainTransition(bool bFirstTime)
{
    return mMap.onGainTransition(bFirstTime);
}

void cOVState_TRANSPORT::onGainFocus(cUIState* pPrevState)
{
    cUIState::onGainFocus(pPrevState);
    mMap.onGainFocus();
}

void cOVState_TRANSPORT::onWidgetEvent(cUIThing* pWidget, unsigned int Event)
{
    if (mMap.onWidgetEvent(pWidget, Event) == 1) {
        HUDWorld->Map->Left = true;
    }
}

int cOVState_TRANSPORT::onWidgetMenu(cUIMenu* pMenu, unsigned int Event, unsigned int index)
{
    return mMap.onWidgetMenu(pMenu, Event, index) ? cUIThing::kDEFAULTFRAMEJUMP | cUIThing::kDEFAULTSOUND : 0;
}

void cOVState_TRANSPORT::onInputAlways(cUIInput* pInput)
{
    mMap.onInputAlways(pInput);
}

void cOVState_TRANSPORT::onUpdate()
{
    cOVState::onUpdate();
    mMap.onUpdate();
}

// Creates the session map screen and sets up its pieces.
void cOVState_MAP::onCreateScreen()
{
    mpScreen = getEngine()->addScreenByHashName(this, GetHashValue32("38session"), 0);
    if (mpScreen != 0) {
        mpScreen->playFrame(0, cUIThread::kTHREAD_PRIMARY);
    }
    mScreenExiting = false;
    mSessionPopupActive = false;
    mSelectedSessionPoint = 1;
    mIndicatorSize = 1.0f;
    mIndicatorSizeDiff = 0.16f;
    mMapPicAlpha = 0.0f;
    mpMap = iconOf(mpScreen, "MapPic");
    if (mpMap != 0) {
        mpMap->setVisible(false);
    }
    mSessionPointsOnPic = 0;
    mpPlayerIcon = 0;
    for (int i = 0; i < tHUDMap::kMostSessions; i++) {
        mpSessionIcons[i] = 0;
        mpSessionHighlights[i] = 0;
    }
    setupMapPic();
    setupPopup();
    setupPlayerIndicator();
    setupLocalSessionList();
}

// Labels the track's session points (the first is the top of the run, the last the bottom unless there are
// only two), hides the unused ones, highlights the point nearest the player and sets up the confirm menu.
bool cOVState_MAP::onGainTransition(bool bFirstTime)
{
    if (bFirstTime) {
        const tHUDMap& map = *HUDWorld->Map;
        const int numSessions = map.NumSessions[map.Location];
        for (int i = 0; i < tHUDMap::kMostSessions; i++) {
            char name[32];
            snprintf(name, sizeof(name), "SessionPoint%d", i);
            cUIText* text = textOf(mpScreen, name);
            if (text == 0) {
                continue;
            }
            if (i < numSessions) {
                if (i == 0) {
                    text->setUnicodeStringByID(GetHashValue32("kT_CMNTopOfRun"));
                } else if (i == numSessions - 1 && numSessions != 2) {
                    text->setUnicodeStringByID(GetHashValue32("kT_CMNBottomOfRun"));
                } else if (const unsigned short* format = getEngine()->getLocaleInterface()->getStringByHash(GetHashValue32("kT_MAPSessionPt"))) {
                    unsigned short label[40];
                    int n = 0;
                    while (format[n] && n < 36) {
                        label[n] = format[n];
                        n++;
                    }
                    label[n++] = ' ';
                    label[n++] = static_cast<unsigned short>('1' + i);
                    label[n] = 0;
                    text->setUnicodeString(label);
                }
                text->setMiscData(i + 1);
            } else {
                text->setVisible(false);
                text->setStatic(true);
            }
        }
        if (cUIMenu* menu = menuOf(mpScreen, "SessionViewPoints")) {
            int nearest = 0; // cPathSys::getNearestSessionPoint
            float least = 1.0e30f;
            for (int i = 0; i < numSessions; i++) {
                const t3Vector to = map.Sessions[map.Location][i] - map.Player;
                const float distance = to.x * to.x + to.y * to.y + to.z * to.z;
                if (map.HasSession[map.Location][i] && distance < least) {
                    least = distance;
                    nearest = i;
                }
            }
            menu->setSelectedByIndex(static_cast<unsigned char>(nearest));
        }
        showIndicators();
        setupAnswers(mpScreen);
    }
    return false;
}

void cOVState_MAP::onGainFocus(cUIState* pPrevState)
{
    cUIState::onGainFocus(pPrevState);
    if (cUIMenu* pMenu = menuOf(mpScreen, "ConfirmMenu")) {
        pMenu->setFocus(false);
        pMenu->setVisible(false);
    }
}

void cOVState_MAP::onDestroyScreen()
{
    cleanupIndicators();
    cOVState::onDestroyScreen();
}

// Hides the map and the player marker as the screen starts to leave.
void cOVState_MAP::setupScreenExit()
{
    mMapTextureSet = false;
    mScreenExiting = true;
    if (mpMap) {
        mpMap->setVisible(false);
    }
    if (mpPlayerIcon) {
        mpPlayerIcon->setVisible(false);
    }
}

// Picking a session point asks for confirmation; "yes" moves there, and backing out leaves the map.
void cOVState_MAP::onWidgetEvent(cUIThing* pWidget, unsigned int Event)
{
    if (pWidget == 0) {
        return;
    }
    cUIText* text = pWidget->getType() == 0x17 ? static_cast<cUIText*>(pWidget) : 0;
    switch (Event) {
    case cUIState::kONNEXT:
        if (mSessionPopupActive) {
            if (pWidget->getMiscData() == 0) {
                HUDWorld->Map->NextLocation = HUDWorld->Map->Location;
                HUDWorld->Map->NextSession = mSelectedSessionPoint;
                cleanupIndicators();
                setupScreenExit();
            } else {
                mSessionPopupActive = false;
                setupPopup();
            }
        } else {
            mSessionPopupActive = true;
            mSelectedSessionPoint = pWidget->getMiscData();
            setupPopup();
            if (cUIText* no = textOf(mpScreen, "ConfirmMenu_No")) {
                no->setColour(kMAPCOLOR_REGULAR);
            }
        }
        break;
    case cUIState::kONPREV:
        if (mSessionPopupActive) {
            mSessionPopupActive = false;
            setupPopup();
        } else {
            cleanupIndicators();
            setupScreenExit();
            HUDWorld->Map->Left = true;
        }
        break;
    case cUIState::kONGAINFOCUS:
        if (mSessionPopupActive) {
            setWidgetHiliteColor(text);
            showAnswer(this, pWidget->getMiscData() == 0);
        }
        break;
    case cUIState::kONLOSEFOCUS:
        if (mSessionPopupActive) {
            setWidgetUnHiliteColor(text);
        }
        break;
    }
}

int cOVState_MAP::onWidgetMenu(cUIMenu* pMenu, unsigned int Event, unsigned int index)
{
    return (Event == cUIMenu::kONOPTION || Event == cUIMenu::kONMISC) ? 0 : cUIThing::kDEFAULTFRAMEJUMP | cUIThing::kDEFAULTSOUND;
}

// Has the picture of the location the player is on come up.
void cOVState_MAP::setupMapPic()
{
    mMapTexture = HUDWorld->Map->LocationTextures[HUDWorld->Map->Location];
    mMapTextureSet = false;
}

// Shows the confirm popup for the highlighted session point, or hides it and gives the focus back to the session
// list. ONLINE: it costs nothing.
void cOVState_MAP::setupPopup()
{
    cUIMenu* confirmMenu = menuOf(mpScreen, "ConfirmMenu");
    cUIMenu* sessionMenu = menuOf(mpScreen, "SessionViewPoints");
    if (mSessionPopupActive) {
        showObjSafe("ConfirmPopup");
        if (confirmMenu) {
            confirmMenu->setSelectedByIndex(0);
        }
        showObjSafe("Popup1");
        hideObjSafe("Popup2");
        if (sessionMenu) {
            sessionMenu->setFocus(false);
        }
        if (confirmMenu) {
            confirmMenu->setFocus(true);
            confirmMenu->setVisible(true);
        }
        hideObjSafe("ConfirmMenu_No_x");
        setString(mpScreen, "ConfirmMenu_Yes", "kT_CMNYes");
        showObjSafe("ConfirmMenu_No");
    } else {
        hideObjSafe("ConfirmPopup");
        if (sessionMenu) {
            sessionMenu->setFocus(true);
        }
        if (confirmMenu) {
            confirmMenu->setFocus(false);
        }
    }
}

void cOVState_MAP::onInputAlways(cUIInput* pInput)
{
    if ((pInput->isUp() || pInput->isDown()) && !mScreenExiting) {
        showIndicators();
    }
}

// Fades the map picture in, and pulses the session highlights.
void cOVState_MAP::onUpdate()
{
    cOVState::onUpdate();
    if (mScreenExiting) {
        return;
    }
    if (mpMap) {
        if (mMapTextureSet) {
            if (mMapPicAlpha < 1.0f) {
                mMapPicAlpha += 0.1f;
            }
            tARGB colour = mpMap->mColour;
            colour.A = mMapPicAlpha;
            mpMap->setColour(colour);
            mpMap->setVisible(true);
        } else {
            mMapPicAlpha = 0.0f;
            mpMap->setVisible(false);
        }
        if (mMapTexture >= 0 && !mMapTextureSet) {
            mpMap->setTexture(mMapTexture);
            mMapTextureSet = true;
            mMapPicAlpha = 0.0f;
        }
    }
    if (mIndicatorSizeDiff > 0.0f) {
        if (mIndicatorSize > 21.5f) {
            mIndicatorSizeDiff = -0.16f;
        }
    } else if (mIndicatorSize < 18.0f) {
        mIndicatorSizeDiff = 0.16f;
    }
    mIndicatorSize += mIndicatorSizeDiff;
    for (int i = 0; i < tHUDMap::kMostSessions; i++) {
        if (mpSessionHighlights[i]) {
            const float offset = (mIndicatorSize - 18.0f) * 0.5f;
            t3Vector pos = mHighlightOriginalPos[i];
            pos.x -= offset;
            pos.y -= offset;
            mpSessionHighlights[i]->setPosition(pos);
            mpSessionHighlights[i]->setSize(t3Vector(mIndicatorSize, mIndicatorSize, 0.0f));
        }
    }
}

void cOVState_MAP::setWidgetHiliteColor(cUIText* pText)
{
    if (pText) {
        pText->setColour(kMAPCOLOR_HIGHLIGHTED);
    }
}

void cOVState_MAP::setWidgetUnHiliteColor(cUIText* pText)
{
    if (pText) {
        pText->setColour(kMAPCOLOR_REGULAR);
    }
}

// Where a place in the world is on the map picture, which is 356 x 266 and sits at (252, 97) on the screen. ONLINE: in one
// function for the player and the session points, and never beside the picture.
static t3Vector onPicture(const t3Vector& at, float z)
{
    const tBEPictureDB* picture = HUDWorld->Map->Picture(HUDWorld->Map->Location);
    float u = 0.0f;
    float v = 0.0f;
    if (picture) {
        u = fabsf((at.x - picture->world_topleft_x) / (picture->world_bottomright_x - picture->world_topleft_x));
        v = fabsf((at.y - picture->world_topleft_y) / (picture->world_bottomright_y - picture->world_topleft_y));
    }
    u = u <= 1.0f ? u : 1.0f;
    v = v <= 1.0f ? v : 1.0f;
    return t3Vector(static_cast<float>(static_cast<int>(u * 356.0f) + 252) - 5.0f, static_cast<float>(static_cast<int>(v * 266.0f) + 97) - 5.0f, z);
}

// Puts a marker on the map picture where the player is.
void cOVState_MAP::setupPlayerIndicator()
{
    if (!mpScreen || !mpMap) {
        return;
    }
    t3Vector mapPos;
    mpMap->getPosition(mapPos);
    mpPlayerIcon = new cUIIcon(mpScreen, 0);
    mpPlayerIcon->setPosition(onPicture(HUDWorld->Map->Player, mapPos.z));
    mpPlayerIcon->setSize(t3Vector(17.0f, 17.0f, 0.0f));
    mpPlayerIcon->setTextureByHashValue(GetHashValue32("location"));
    mpPlayerIcon->setVisible(false);
    mpPlayerIcon->setDrawLayer(13);
    mpScreen->rootGroupPushBack(mpPlayerIcon);
}

// Puts a dot and a (hidden) highlight on the map picture for each of the track's session start points; the highlights'
// first positions are kept for the pulse.
void cOVState_MAP::setupLocalSessionList()
{
    const tHUDMap& map = *HUDWorld->Map;
    if (!mpScreen || !mpMap) {
        return;
    }
    mSessionPointsOnPic = map.NumSessions[map.Location];
    t3Vector mapPos;
    mpMap->getPosition(mapPos);
    for (int i = 0; i < mSessionPointsOnPic; i++) {
        if (map.HasSession[map.Location][i]) {
            const t3Vector at = onPicture(map.Sessions[map.Location][i], mapPos.z);
            mpSessionIcons[i] = new cUIIcon(mpScreen, 0);
            mpSessionIcons[i]->setPosition(at);
            mpSessionIcons[i]->setSize(t3Vector(18.0f, 18.0f, 0.0f));
            mpSessionIcons[i]->setTextureByHashValue(GetHashValue32("dot_visited"));
            mpSessionIcons[i]->setVisible(false);
            mpSessionIcons[i]->setDrawLayer(11);
            mpScreen->rootGroupPushBack(mpSessionIcons[i]);
            mpSessionHighlights[i] = new cUIIcon(mpScreen, 0);
            mHighlightOriginalPos[i] = at;
            mpSessionHighlights[i]->setPosition(at);
            mpSessionHighlights[i]->setSize(t3Vector(18.0f, 18.0f, 0.0f));
            mpSessionHighlights[i]->setTextureByHashValue(GetHashValue32("indicator"));
            mpSessionHighlights[i]->setVisible(false);
            mpSessionHighlights[i]->setDrawLayer(12);
            mpScreen->rootGroupPushBack(mpSessionHighlights[i]);
        }
    }
}

// Shows the player marker and the session points; the point picked in the menu shows its highlight instead
// of its icon.
void cOVState_MAP::showIndicators()
{
    if (mpPlayerIcon) {
        mpPlayerIcon->setVisible(true);
    }
    const cUIMenu* menu = menuOf(mpScreen, "SessionViewPoints");
    int selected = 1;
    if (menu && menu->getSelected()) {
        selected = menu->getSelected()->getMiscData();
    }
    for (int i = 0; i < mSessionPointsOnPic; i++) {
        if (mpSessionIcons[i]) {
            mpSessionIcons[i]->setVisible(i != selected - 1);
        }
        if (mpSessionHighlights[i]) {
            mpSessionHighlights[i]->setVisible(i == selected - 1);
        }
    }
}

// Hides and deletes the player marker and the session point icons.
void cOVState_MAP::cleanupIndicators()
{
    delete mpPlayerIcon;
    mpPlayerIcon = 0;
    for (int i = 0; i < tHUDMap::kMostSessions; i++) {
        delete mpSessionIcons[i];
        mpSessionIcons[i] = 0;
        delete mpSessionHighlights[i];
        mpSessionHighlights[i] = 0;
    }
}

} // namespace ssx::online::ssx3::game
