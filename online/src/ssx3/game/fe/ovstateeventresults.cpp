// Copied from SSX 3 (the decomp's src/fe/ovstateeventresults.cpp, and cOVState from src/fe/ovstates.cpp). Changed by
// hand: how everybody did comes from HUDWorld->Results rather than the game's back end, only races are left of the
// events, a race that others are still riding fills in as they arrive, and of the menu what means something here.
#include "fe/ovstateeventresults.h"

#include "bx/hashname.h"
#include "fe/fesound.h"
#include "ui/uiicon.h"
#include "ui/uimenu.h"
#include "ui/uiscreen.h"
#include "ui/uitext.h"

#include <stdio.h>

namespace ssx::online::ssx3::game {

// The overlay option label names (fe/ovstates.cpp).
static const char* kOverlayOptionLabelNames[] = { "kT_CMNContinue", "kT_OVRCMNextHeat", "kT_OVRCMNGoToMap", "kT_OVRCMNNextevnt", "kT_CMNContinue",
                                                  "kT_BTNRestart", "kT_BTNReplay", "kT_BTNRecords", "kT_BTNQuit" };

void cOVState::triggerTextFade(const char* pTextName, const char* pAnimName)
{
    cUIThing* pThing = mpScreen->getObjectByHashName(GetHashValue32(pTextName));
    if (pThing) {
        cUIAnimation* pAnim = getEngine()->getAnimBank()->getAnimationByHashName(GetHashValue32(pAnimName));
        if (pAnim) {
            pThing->playAnimation(pAnim, 3, 0, false);
        }
    }
}

// The text of that name on the screen. ONLINE: 0 unless there is one, as the file may be damaged.
static cUIText* textOf(cUIScreen* screen, const char* name)
{
    cUIThing* thing = screen->getObjectByHashName(GetHashValue32(name));
    return thing && thing->getType() == 0x17 ? static_cast<cUIText*>(thing) : 0;
}

void cOVState_FINAL_STANDINGS::onCreateScreen()
{
    mpScreen = getEngine()->addScreenByHashName(this, GetHashValue32("43final_standings"), 0);
    if (mpScreen) {
        mpScreen->playFrame(0, cUIThread::kTHREAD_PRIMARY);
    }

    cUIScreen* background = getEngine()->addScreenByHashName(this, GetHashValue32("OV_darkblue"), 0);
    if (background) {
        background->playFrame(0, cUIThread::kTHREAD_PRIMARY);
    }
    Unknown9C = 1;
}

// Fills the final standings the first time the screen comes up: the track and event title, the results title for
// the game path, each rider's name with their time, the help line and the overlay menu options.
static const float kKnocksColumn = 66.0f; // ONLINE: of a knockdown's hits, and of its falls

bool cOVState_FINAL_STANDINGS::onGainTransition(bool)
{
    if (Unknown9C != 0) {
        Unknown9C = 0;
        fillIn();
    }
    return false;
}

void cOVState_FINAL_STANDINGS::fillIn()
{
    const tHUDResults& results = HUDWorld->Results;
    Shown = results;
    cUILocaleInterface* locale = getEngine()->getLocaleInterface();

    cUIText* text = textOf(mpScreen, "track_event");
    if (text) {
        unsigned short title[200];
        unsigned short* at = title;
        USTR_copy(at, results.Track);
        at += USTR_length(at);
        strcpy(at, " - ");
        at += 3;
        const char* name = "kT_cmnRaceCaps";
        switch (cBENewRaceInterface::newRace.cGameMode) {
        case kGAMEMODE_SLOPESTYLE:
            name = "kT_cmnSlopeCaps";
            break;
        case kGAMEMODE_BIGAIR:
            name = "kT_cmnBigAirCaps";
            break;
        case kGAMEMODE_HALFPIPE:
            name = "kT_cmnPipeCaps";
            break;
        }
        // fe/ovstatepreevent.cpp's getPeakEventName: those down a whole peak have names of their own.
        static const char* const kPeakEvents[] = { "kT_EventPk1Race", "kT_EventPk2Race", "kT_EventAllPeakRace",
                                                   "kT_EventPk1Jam", "kT_EventPk2Jam", "kT_EventAllPeakJam" };
        const int peak = results.PeakEvent;
        if (peak >= 0 && peak < 6 && !results.Knockdown) {
            name = kPeakEvents[peak];
            at = title;
        }
        unsigned short* event = locale->getStringByHash(GetHashValue32(name));
        if (results.Knockdown) {
            strcpy(at, "KNOCKDOWN"); // the game has no word for it
        } else if (event && USTR_length(event) < 64) {
            USTR_copy(at, event);
        }
        text->setUnicodeString(title);
    }
    text = textOf(mpScreen, "title");
    if (text) {
        text->setUnicodeStringByID(GetHashValue32(results.Party ? "kT_OVRCMNMultiPlayResults" : "kT_OVRCMNQuickPlayResults"));
    }
    const bool points = results.ByPoints; // ONLINE: by the event's kind, not the game's mode (a peak race is a time challenge)
    text = textOf(mpScreen, "finalScoreTime");
    if (text) {
        if (results.Knockdown) { // ONLINE
            text->setAsciiString("Hits\tFalls");
            text->mColumnWidth = kKnocksColumn;
        } else {
            text->setUnicodeStringByID(GetHashValue32(points ? "kT_OVRCMNScore" : "kT_OVRCMNTime"));
        }
    }

    char name[0x30];
    int mine = 0;
    for (int i = 0; i < 6; i++) {
        if (i < results.NumRows) {
            const tHUDResults::tRow& row = results.Rows[i];
            sprintf(name, "rank%d", i + 1);
            showObjSafe(name);
            text = textOf(mpScreen, name);
            if (text) {
                char rank[16];
                sprintf(rank, "%d", row.Rank);
                text->setAsciiString(rank);
            }
            sprintf(name, "rider%d", i + 1);
            showObjSafe(name);
            text = textOf(mpScreen, name);
            if (text) {
                text->setUnicodeString(row.Name);
                text->narrow(205.0f); // people pick their names themselves
            }
            sprintf(name, "timePoints%d", i + 1);
            showObjSafe(name);
            text = textOf(mpScreen, name);
            if (text) {
                char time[32];
                if (results.Knockdown) {
                    text->setAsciiString(row.Here ? row.Knocks : "DNF");
                    text->mColumnWidth = row.Here ? kKnocksColumn : 0.0f;
                } else if (points) {
                    snprintf(time, sizeof(time), "%d", row.Points);
                    text->setAsciiString(row.Here ? time : "DNF");
                } else if (row.TimeMs >= 0) {
                    port_time_text(row.TimeMs, time, sizeof(time));
                    text->setAsciiString(time);
                } else {
                    text->setAsciiString(row.Here ? "- - -" : "DNF");
                }
            }
            if (row.Me) {
                mine = i + 1;
            }
        } else {
            sprintf(name, "rider%d", i + 1);
            hideObjSafe(name);
            sprintf(name, "timePoints%d", i + 1);
            hideObjSafe(name);
            sprintf(name, "rank%d", i + 1);
            hideObjSafe(name);
        }
    }
    if (MyRow != 0 && MyRow != mine) {
        for (const char* what : { "rider%d", "timePoints%d" }) {
            sprintf(name, what, MyRow);
            text = textOf(mpScreen, name);
            if (text) {
                text->deleteAnimation();
                text->setColour(RowColour);
            }
        }
        MyRow = 0;
    }
    if (MyRow == 0 && mine != 0 && getMode() == kUPDATE) {
        sprintf(name, "rider%d", mine);
        text = textOf(mpScreen, name);
        if (text) {
            text->getColour(RowColour);
        }
        triggerTextFade(name, "@TextPulseWhiteOrange");
        sprintf(name, "timePoints%d", mine);
        triggerTextFade(name, "@TextPulseWhiteOrange");
        MyRow = mine;
    }

    text = textOf(mpScreen, "helptext");
    if (text) {
        text->setVisible(true);
        if (results.Status[0]) {
            text->setUnicodeStringWrap(results.Status);
        } else if (results.Party) {
            unsigned short* format = locale->getStringByHash(GetHashValue32("kT_OVRCMNCongratP1"));
            if (format && results.NumRows > 0) {
                // the winner's name in place of its %s
                unsigned short message[200];
                int length = 0;
                for (const unsigned short* c = format; *c && length < 190; c++) {
                    if (c[0] == '%' && c[1] != 0) {
                        for (const unsigned short* n = results.Rows[0].Name; *n && length < 190; n++) {
                            message[length++] = *n;
                        }
                        c++;
                        while (c[0] == 'l' && c[1] == 's') {
                            c++;
                        }
                    } else {
                        message[length++] = *c;
                    }
                }
                message[length] = 0;
                text->setUnicodeStringWrap(message);
            } else {
                text->setVisible(false);
            }
        } else if (results.NumRows < 2) {
            if (results.NewRecord) { // "... you've got a top time", from the records' screen
                text->setUnicodeStringByID(0x0EEA5FD5);
            } else {
                text->setVisible(false); // ONLINE: nobody to win against
            }
        } else if (results.MyOut) { // ONLINE: out of time, no medal
            text->setUnicodeStringByID(GetHashValue32("kT_OVRHELPSorryLose"));
        } else if (results.MyPlace == 1) {
            text->setUnicodeStringByID(GetHashValue32("kT_OVRCongratulationsGold"));
        } else if (results.MyPlace == 2) {
            text->setUnicodeStringByID(GetHashValue32("kT_OVRCongratulationsSilver"));
        } else if (results.MyPlace == 3) {
            text->setUnicodeStringByID(GetHashValue32("kT_OVRCongratulationsBronze"));
        } else {
            text->setUnicodeStringByID(GetHashValue32("kT_OVRHELPSorryLose"));
        }
    }

    hideObjSafe("gold");
    hideObjSafe("silver");
    hideObjSafe("bronze");

    int options[5] = { 0, 0, 0, 0, 0 };
    int numOptions = 0;
    options[numOptions++] = kOVOPTION_LOBBY;
    if (results.OffersAgain) {
        options[numOptions++] = kOVOPTION_RESTART;
    }
    options[numOptions++] = kOVOPTION_QUIT;
    for (int i = 0; i < 5; i++) {
        sprintf(name, "overlayOpt%d", i);
        cUIText* option = textOf(mpScreen, name);
        if (option) {
            if (i < numOptions) {
                if (options[i] == kOVOPTION_LOBBY) {
                    option->setAsciiString("Return to lobby");
                    option->narrow(118.0f);
                } else {
                    option->setUnicodeStringByID(GetHashValue32(kOverlayOptionLabelNames[options[i]]));
                }
                option->setMiscData(options[i]);
                option->setVisible(true);
                option->setStatic(false);
            } else {
                option->setVisible(false);
                option->setStatic(true);
            }
        }
    }
}

// The overlay menu starts on its second item, as in a single event. ONLINE: if that is to restart.
void cOVState_FINAL_STANDINGS::onWidgetCreate(cUIThing* thing)
{
    if (thing->getHashName() == GetHashValue32("overlayMenu") && thing->getType() == 0x13) {
        static_cast<cUIMenu*>(thing)->setSelectedByIndex(HUDWorld->Results.OffersAgain ? 1 : 0);
    }
}

// Fades in the player's rider and time row.
void cOVState_FINAL_STANDINGS::onGainFocus(cUIState* previous)
{
    cUIState::onGainFocus(previous);
    setMode(kUPDATE);
    fillIn();
    HUDWorld->MenuSounds.push_back(keMenuSoundType_IGOverlayPopup);
}

void cOVState_FINAL_STANDINGS::onUpdate()
{
    cOVState::onUpdate();
    if (!(Shown == HUDWorld->Results)) {
        fillIn();
    }
}

int cOVState_FINAL_STANDINGS::onWidgetMenu(cUIMenu* menu, unsigned int event, unsigned int index)
{
    if (event == cUIMenu::kONNEXT) {
        cUIThing* thing = static_cast<cUIThing*>(menu->getByIndex(static_cast<int>(index)));
        if (thing && thing->getMiscData() == kOVOPTION_RESTART && !HUDWorld->Results.CanAgain) {
            return cUIThing::kERRORSOUND; // ONLINE: not yet, as the help line says
        }
        return cUIThing::kDOONLYSOUND;
    }
    return cUIThing::kDONOTHING;
}

// Choosing an item hands its misc data to the overlay manager and moves on.
void cOVState_FINAL_STANDINGS::onWidgetEvent(cUIThing* thing, unsigned int event)
{
    if (thing && event == cUIState::kONNEXT) {
        if (thing->getMiscData() != kOVOPTION_RESTART || HUDWorld->Results.CanAgain) {
            HUDWorld->Chosen = thing->getMiscData();
        }
    }
}

// The results screen after a heat: the time, the place (1-6), the medal and the new record flag.
void cOVState_RACE_FINISHOV::onCreateScreen()
{
    const tHUDResults& results = HUDWorld->Results;
    cUIScreen* screen = getEngine()->addScreenByHashName(this, GetHashValue32("finishov"), 0);
    mpScreen = screen;
    Unknown9C = 0;
    if (!screen) {
        Done = true;
        return;
    }
    screen->playFrame(0, cUIThread::kTHREAD_PRIMARY);

    cUIThing* menu = mpScreen->getObjectByHashName(GetHashValue32("Menu0000"));
    if (menu && menu->getType() == 0x13) {
        static_cast<cUIMenu*>(menu)->mDisableDirSound = true;
    }
    hideObjSafe("firstrun");
    hideObjSafe("secondrun");
    hideObjSafe("thirdrun");
    hideObjSafe("finalrun");

    cUIText* points = textOf(mpScreen, "pointstotal");
    if (points) {
        char time[32];
        if (results.MyOut) { // ONLINE: ran out of time
            snprintf(time, sizeof(time), "DNF");
        } else if (results.Knockdown) {
            snprintf(time, sizeof(time), "%s", HUDWorld->Race.Knocks);
        } else if (!results.ByPoints) { // ONLINE: by the event's kind
            port_time_text(results.MyTimeMs, time, sizeof(time));
        } else { // ONLINE: by points, as the game's own events of tricks
            snprintf(time, sizeof(time), "%d", results.MyPoints);
        }
        points->setAsciiString(time);
    }
    char name[0x20];
    for (int place = 1; place < 7; place++) {
        sprintf(name, "place%d", place);
        hideObjSafe(name);
        if (place == results.MyPlace) {
            showObjSafe(name);
        }
    }
    // ONLINE: medals are for the last heat of a competition.
    hideObjSafe("platinum");
    hideObjSafe("gold");
    hideObjSafe("silver");
    hideObjSafe("bronze");
    if (results.NewRecord) {
        showObjSafe("new_record");
    } else {
        hideObjSafe("new_record");
    }
    HUDWorld->MenuSounds.push_back(keMenuSoundType_IGOverlayPopup);
}

// Waits 3 seconds before moving on.
void cOVState_RACE_FINISHOV::onUpdate()
{
    float delay = 3.0f;
    cOVState::onUpdate();
    Unknown9C += 1.0f / 60.0f;
    if (Unknown9C >= delay) {
        Done = true;
    }
}

void cOVState_RACE_FINISHOV::onWidgetEvent(cUIThing* thing, unsigned int event)
{
    if (thing && event == cUIState::kONNEXT) {
        Done = true;
    }
}

int cOVState_RACE_FINISHOV::onWidgetMenu(cUIMenu*, unsigned int event, unsigned int)
{
    if (event == cUIMenu::kONNEXT) {
        return cUIThing::kDODEFAULT;
    }
    return cUIThing::kDONOTHING;
}

} // namespace ssx::online::ssx3::game
