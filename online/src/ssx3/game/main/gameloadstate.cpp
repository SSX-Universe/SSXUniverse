// Copied from SSX 3 (the decomp's src/main/gameloadstate.h, whose functions are inline there). Changed by hand (gameloadstate.h).
#include "main/gameloadstate.h"

#include "bx/hashname.h"
#include "ui/uiicon.h"
#include "ui/uiscreen.h"
#include "ui/uitext.h"

#include <stdio.h>

namespace ssx::online::ssx3::game {

void cGameLoadState::onCreateScreen()
{
    mpScreen = getEngine()->addScreenByHashName(this, GetHashValue32("99QPEvent"), 0);
    if (mpScreen) {
        mpScreen->playFrame(0, cUIThread::kTHREAD_PRIMARY);
    }
}

void cGameLoadState::showLoading(bool shown)
{
    cUIThing* thing = mpScreen ? mpScreen->getObjectByHashName(0xEFD5AF4) : 0; // its name isn't known
    if (thing) {
        thing->setVisible(shown);
    }
}

// Shows the load progress as a percentage.
void cGameLoadState::showPercent()
{
    cUIThing* thing = mpScreen ? mpScreen->getObjectByHashName(GetHashValue32("%")) : 0;
    if (thing && thing->getType() == 0x17) {
        char percent[16];
        snprintf(percent, sizeof(percent), "%3d%%", HUDWorld->Load->Percent);
        static_cast<cUIText*>(thing)->setAsciiString(percent);
    }
}

// The quick-play event screen: the location text ("<peak name>-<location name>"), the titles of the event's game
// mode and difficulty, the course's vertical drop and length, the rider's name and the map picture.
void cGameLoadState::widgetCreateQP(cUIThing* widget)
{
    const tHUDLoad& load = *HUDWorld->Load;
    const bool text = widget->getType() == 0x17; // ONLINE: retail trusts its file

    if (widget->getHashName() == GetHashValue32("Location")) {
        if (text) {
            static_cast<cUIText*>(widget)->setUnicodeString(load.Location);
        }
        return;
    }

    // ONLINE: the headings of what there is nothing to say about. Their names aren't known.
    const unsigned int hash = widget->getHashName();
    if (hash == 0xD9A8D67 /* rider ranking: nobody has one here */ || (hash == 0xCF81C39 /* difficulty */ && load.Difficulty < 0) ||
        (hash == 0x96640E0 /* vertical drop */ && !load.Drop[0]) || (hash == 0x3F57DE8 /* course length */ && !load.Length[0])) {
        widget->setVisible(false);
        return;
    }

    const char* title = "Title Quick Race";
    const char* kind = 0;
    switch (load.Mode) {
    case kGAMEMODE_RACE:
        kind = "et_race";
        break;
    case kGAMEMODE_SLOPESTYLE:
        title = "Title Quick SS";
        kind = "et_SS";
        break;
    case kGAMEMODE_BIGAIR:
        title = "Title Quick BA";
        kind = "et_BA";
        break;
    case kGAMEMODE_HALFPIPE:
        title = "Title Quick SP";
        kind = "et_SP";
        break;
    case kGAMEMODE_TIMECHALLENGE:
        kind = "et_TChal"; // under a race's title: the game's own is for its backcountry
        break;
    default:
        break;
    }
    if (widget->getHashName() == GetHashValue32(title) || (kind && widget->getHashName() == GetHashValue32(kind))) {
        widget->setVisible(true);
        return;
    }

    static const char* const kDifficulties[] = { "ec_beg", "ec_inter", "ec_expert" };
    if (load.Difficulty >= 0 && load.Difficulty < 3 && widget->getHashName() == GetHashValue32(kDifficulties[load.Difficulty])) {
        widget->setVisible(true);
        return;
    }

    if (widget->getHashName() == GetHashValue32("map box")) {
        if (load.Picture >= 0 && widget->getType() == 0x11) {
            static_cast<cUIIcon*>(widget)->setTexture(load.Picture);
        }
    } else if (!text) {
        return;
    } else if (widget->getHashName() == GetHashValue32("vert drop percent")) {
        static_cast<cUIText*>(widget)->setUnicodeString(load.Drop);
    } else if (widget->getHashName() == GetHashValue32("cou leng percent")) {
        static_cast<cUIText*>(widget)->setUnicodeString(load.Length);
    } else if (widget->getHashName() == GetHashValue32("rider name")) {
        static_cast<cUIText*>(widget)->setUnicodeString(load.Rider);
    } else if (widget->getHashName() == GetHashValue32("player rank num")) {
        static const unsigned short kNone[] = { 0 };
        static_cast<cUIText*>(widget)->setUnicodeString(kNone); // ONLINE: nobody has levels here
    }
}

} // namespace ssx::online::ssx3::game
