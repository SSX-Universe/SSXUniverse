// Copied from SSX Tricky's decomp (ui/overlayman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "overlays.h"
#include "textblock.h"

namespace ssx::online::tricky::hud {
#define ADD_MENU_LINE(id, text)                                                                                        \
    Entries[NumEntries].Set(id, appText(text));                                                                        \
    NumEntries++

// The picture of each medal.
const int kMedalPictures[3] = {
    PICTURE_MEDAL_GOLD, PICTURE_MEDAL_SILVER, PICTURE_MEDAL_BRONZE,
};

cResultsOverlay::cResultsOverlay()
{
    BlinkOn = 0;
    BlinkTicks = 0;
    FirstColumnIsPlace = 0;
    SmallTitle = 0;
    FirstHeadingRight = 0;
    SmallThirdHeading = 0;
}

// Lays out the 17 positions of gResultsRowPositions: the first below y, each next one a step further down.
void cResultsOverlay::setRowLayout(float y, float spacing)
{
    gResultsHeadingY = y;
    float height = MenuFont->MaxCharHeight * 0.85f;
    gResultsRowPositions[0] = y + height + 12.0f;
    float step = height + spacing;
    for (int i = 1; i <= 16; i++) {
        gResultsRowPositions[i] = gResultsRowPositions[i - 1] + step;
    }
}

void cResultsOverlay::clear()
{
    MEM_fill(gResultsHeadings, 0, sizeof gResultsHeadings);
    MEM_fill(gResultsText, 0, sizeof gResultsText);
}

void cResultsOverlay::drawHeader(float y)
{
    float top = (480.0f - y) * 0.5f + getOverlayPicture(PICTURE_PANEL_CORNER)->Height;
    drawBackdrop(y, RESULTS_LAYER_PANEL);
    cAppMan::TheAppMan->GraphicsMan->SetDrawLayer(RESULTS_LAYER_TEXT);
    gShapeRenderer.setColour(tARGB(1.0f, 0.537f, 0.773f, 0.827f));
    gShapeRenderer.scaleAlpha(TextAlpha);
    top += 7.0f;
    TitleFont->textShadowed(0.78f, 116.0f, top,
        gGameData.CourseName);
}

void cResultsOverlay::updateOverlay()
{
    cBackdropOverlay::updateOverlay();
    BlinkOn = 0;
    BlinkTicks++;
    if (BlinkTicks < 36) {
        BlinkOn = 1;
    } else if (BlinkTicks >= 55) {
        BlinkTicks = 0;
    }
}

void cResultsOverlay::renderFront()
{
    float top = (480.0f - PanelHeight) * 0.5f + getOverlayPicture(PICTURE_PANEL_CORNER)->Height;
    cAppMan::TheAppMan->GraphicsMan->SetDrawLayer(RESULTS_LAYER_TEXT);
    gShapeRenderer.setColour(COLOUR_WHITE);
    gShapeRenderer.scaleAlpha(TextAlpha);
    float titleScale = 1.0f;
    if (SmallTitle) {
        titleScale = 0.8f;
    }
    float titleLeft = 116.0f;
    if (cAppMan::TheAppMan->Language == kLanguageGerman && SmallTitle) {
        titleLeft = 76.0f;
    }
    TitleFont->textShadowed(titleScale, titleLeft, top + 7.0f + 23.0f, gResultsTitle);
    // The headings of the columns.
    for (int i = 0; i < NumColumns; i++) {
        if (gResultsHeadings[i]) {
            float x = 0.0f;
            if (gResultsColumnAlign[i] == kResultsAlignRight || (i == 0 && FirstHeadingRight)) {
                x = gResultsColumnPositions[i + 1] - TitleFont->textExtent(gResultsHeadings[i], 0, 0.7f);
            } else if (gResultsColumnAlign[i] == kResultsAlignLeft) {
                x = gResultsColumnPositions[i];
            } else if (gResultsColumnAlign[i] == kResultsAlignCentre) {
                x = (gResultsColumnPositions[i + 1] + gResultsColumnPositions[i] -
                     TitleFont->textExtent(gResultsHeadings[i], 0, 0.7f)) * 0.5f;
            }
            gShapeRenderer.setColour(COLOUR_YELLOW);
            gShapeRenderer.scaleAlpha(TextAlpha);
            float shift = 0.0f;
            float scale;
            if (i == 2 && SmallThirdHeading) {
                scale = 0.6f;
                shift = 2.0f;
            } else {
                scale = 0.7f;
            }
            TitleFont->textShadowed(scale, x, gResultsHeadingY + -8.0f + shift, gResultsHeadings[i]);
        }
    }
    float scale = 0.85f * RowScale;
    // The table. Of a row's and a column's colour the higher one counts.
    for (int row = 0; row < NumRows; row++) {
        for (int column = 0; column < NumColumns; column++) {
            bool plain = false;
            gShapeRenderer.setColour(COLOUR_WHITE);
            gShapeRenderer.scaleAlpha(TextAlpha);
            if (gResultsRowColours[row] != kResultsColourNone || gResultsColumnColours[column] != kResultsColourNone) {
                tResultsColour colour = gResultsColumnColours[column];
                if (colour < gResultsRowColours[row]) {
                    colour = gResultsRowColours[row];
                }
                switch (colour) {
                case kResultsColourYellow:
                    gShapeRenderer.setColour(COLOUR_YELLOW);
                    gShapeRenderer.scaleAlpha(TextAlpha);
                    break;
                case kResultsColourOrange:
                    gShapeRenderer.setColour(1.0f, 1.0f, 0.5f, 0.0f);
                    gShapeRenderer.scaleAlpha(TextAlpha);
                    break;
                case kResultsColourWhite:
                    plain = true;
                    gShapeRenderer.setColour(COLOUR_WHITE);
                    gShapeRenderer.scaleAlpha(TextAlpha);
                    break;
                }
            }
            if (gResultsText[column][row]) {
                cFont* font = MenuFont;
                float x;
                switch (gResultsColumnAlign[column]) {
                case kResultsAlignCentre:
                    x = (gResultsColumnPositions[column + 1] + gResultsColumnPositions[column] -
                         font->textExtent(gResultsText[column][row], 0, scale)) * 0.5f;
                    break;
                case kResultsAlignRight:
                    x = gResultsColumnPositions[column + 1] - font->textExtent(gResultsText[column][row], 0, scale);
                    break;
                case kResultsAlignLeft:
                default:
                    x = gResultsColumnPositions[column];
                    break;
                }
                if (column == 0 && FirstColumnIsPlace == 1) {
                    font->textShadowed(scale, x, gResultsRowPositions[row], gResultsText[0][row]);
                } else if (plain) {
                    font->textShadowed(scale, x, gResultsRowPositions[row], gResultsText[column][row]);
                } else {
                    font->textShadowed(scale, x, gResultsRowPositions[row], gResultsText[column][row]);
                }
            }
        }
    }
    // The menu in the lower right corner.
    if (NumEntries > 0) {
        const unsigned short* texts[12];
        bool enabled[12];
        for (int i = 0; i < NumEntries; i++) {
            texts[i] = Entries[i].Text;
            enabled[i] = isEnabled(i); // ONLINE: always in the game
        }
        drawMenu(600.0f, (PanelHeight + 480.0f) * 0.5f - 40.0f, MENU_UP_TO_X | MENU_UP_TO_Y, 0, 0.73f, texts,
            NumEntries, SelectedEntry, PICTURE_X, 1, 1, enabled);
    }
}

cRaceResultsOverlay::cRaceResultsOverlay()
{
    FirstColumnIsPlace = 1;
}

void cRaceResultsOverlay::onShow(int view)
{
    clear();
    // Nothing of the last results stays.
    MEM_fill(Message, 0, sizeof(Message));
    MEM_fill(TrickName, 0, sizeof(TrickName));
    SelectedEntry = 0;
    NumEntries = 0;
    Medal = kMedalNone;
    IsShowoff = false;
    MessageLines[0] = 0;
    Chosen = -1;
    setup(); // ONLINE: again whenever somebody else has finished
    gpBXAudio->SayResultsScreen();
}

// ONLINE: the second half of onShow.
void cRaceResultsOverlay::setup()
{
    int i;
    for (i = 0; i < kMostResults; i++) {
        gResultsRowColours[i] = kResultsColourNone;
    }
    for (i = 0; i < 8; i++) {
        gResultsColumnColours[i] = kResultsColourNone;
    }
    NumEntries = 0;
    // The menu below the table.
    ADD_MENU_LINE(RESULTS_CONTINUE, kOvOptionNextEvent);
    if (OffersRestart) {
        ADD_MENU_LINE(RESULTS_RESTART, kOvOptionRestart);
    }
    ADD_MENU_LINE(RESULTS_QUIT, kOvOptionQuitToMain);
    if (SelectedEntry >= NumEntries) {
        SelectedEntry = 0;
    }
    // Each kind of event fills in its own page.
    if (gGameData.Roster.Mode != kGameModePracticeShowoff) {
        gGameData.Roster.Mode == kGameModePracticeKnockdown ? setupKnockdownResults() : setupRaceResults();
    } else if (gGameData.Roster.Count == 1) {
        setupShowoffResults();
    } else {
        setupShowoffTable();
    }
}

void cRaceResultsOverlay::setupRaceResults()
{
    tHUDRoster* roster = gGameData.getRoster();
    tHUDResults* results = gGameData.getResults();
    float top = getOverlayPicture(PICTURE_PANEL_CORNER)->Height + 10.0f;
    setRows(top + 7.0f + 23.0f + 39.0f);
    // Place, name, aggression and time.
    setColumnX(0, 81.0f);
    SmallThirdHeading = 1;
    setColumnWidth(0, 83.0f);
    setColumnWidth(1, 128.0f);
    setColumnWidth(2, 200.0f);
    setColumnWidth(3, 90.0f);
    setColumnAlign(0, kResultsAlignLeft);
    setColumnAlign(1, kResultsAlignLeft);
    setColumnAlign(2, kResultsAlignLeft);
    setColumnAlign(3, kResultsAlignRight);
    setColumnHeader(0, appText(kOvTitlePlace));
    setColumnHeader(1, appText(kOvTitleName));
    setColumnHeader(2, appText(kOvTitleAggression));
    setColumnHeader(3, appText(kOvTitleTime));
    NumColumns = 4;
    setTitle(appText(kOvSingleEventResults));
    int i;
    // The table: place, name and time. The players' rows are yellow.
    for (i = 0; i < NumRows; i++) {
        int entry = results->Order[i];
        int place = i + 1;
        int suffix;
        PICK_PLACE_SUFFIX(suffix, place, 1);
        unsigned short text[kTextSize];
        usprintf(text, "%d%s", place, appText(suffix));
        setColumnText(0, i, text);
        if (roster->Entries[entry].SlotId == -1) {
            gResultsRowColours[i] = kResultsColourNone;
        } else {
            gResultsRowColours[i] = kResultsColourYellow;
        }
        setName(1, i, roster->Entries[entry].Name);
        formatRaceTime(results->FinishTimes[entry], getColumnText(3, i));
    }
}

// ONLINE: place, name and points, for more riders than the game's page for two.
void cRaceResultsOverlay::setupShowoffTable()
{
    tHUDRoster* roster = gGameData.getRoster();
    tHUDResults* results = gGameData.getResults();
    float top = getOverlayPicture(PICTURE_PANEL_CORNER)->Height + 10.0f;
    setRows(top + 7.0f + 23.0f + 39.0f);
    setColumnX(0, 81.0f);
    setColumnWidth(0, 83.0f);
    setColumnWidth(1, 228.0f);
    setColumnWidth(2, 190.0f);
    setColumnAlign(0, kResultsAlignLeft);
    setColumnAlign(1, kResultsAlignLeft);
    setColumnAlign(2, kResultsAlignRight);
    setColumnHeader(0, appText(kOvTitlePlace));
    setColumnHeader(1, appText(kOvTitleName));
    setColumnHeader(2, appText(kResultScore));
    SmallThirdHeading = 0;
    NumColumns = 3;
    setTitle(appText(kOvShowoffResults));
    for (int i = 0; i < NumRows; i++) {
        int entry = results->Order[i];
        int place = i + 1;
        int suffix;
        PICK_PLACE_SUFFIX(suffix, place, 1);
        unsigned short text[kTextSize];
        usprintf(text, "%d%s", place, appText(suffix));
        setColumnText(0, i, text);
        gResultsRowColours[i] = roster->Entries[entry].SlotId == -1 ? kResultsColourNone : kResultsColourYellow;
        setName(1, i, roster->Entries[entry].Name);
        if (results->FinishTimes[entry] == kDidNotFinishTime) { // ONLINE: ran out of time, or left
            formatRaceTime(kDidNotFinishTime, text);
            setColumnText(2, i, text);
        } else {
            setColumnText(2, i, results->Points[entry]);
        }
    }
}

// ONLINE: place, name, hits and falls, as SSX (2000) has it. This game has no words for it.
void cRaceResultsOverlay::setupKnockdownResults()
{
    static const unsigned short kHits[] = { 'h', 'i', 't', 's', 0 }, kFalls[] = { 'f', 'a', 'l', 'l', 's', 0 };
    static const unsigned short kTitle[] = { 'K', 'n', 'o', 'c', 'k', 'd', 'o', 'w', 'n', ' ', 'R', 'e', 's', 'u', 'l', 't', 's', 0 };
    tHUDRoster* roster = gGameData.getRoster();
    tHUDResults* results = gGameData.getResults();
    float top = getOverlayPicture(PICTURE_PANEL_CORNER)->Height + 10.0f;
    setRows(top + 7.0f + 23.0f + 39.0f);
    setColumnX(0, 81.0f);
    setColumnWidth(0, 83.0f);
    setColumnWidth(1, 218.0f);
    setColumnWidth(2, 100.0f);
    setColumnWidth(3, 100.0f);
    setColumnAlign(0, kResultsAlignLeft);
    setColumnAlign(1, kResultsAlignLeft);
    setColumnAlign(2, kResultsAlignRight);
    setColumnAlign(3, kResultsAlignRight);
    setColumnHeader(0, appText(kOvTitlePlace));
    setColumnHeader(1, appText(kOvTitleName));
    setColumnHeader(2, kHits);
    setColumnHeader(3, kFalls);
    SmallThirdHeading = 0;
    NumColumns = 4;
    setTitle(kTitle);
    for (int i = 0; i < NumRows; i++) {
        int entry = results->Order[i];
        int place = i + 1;
        int suffix;
        PICK_PLACE_SUFFIX(suffix, place, 1);
        unsigned short text[kTextSize];
        usprintf(text, "%d%s", place, appText(suffix));
        setColumnText(0, i, text);
        gResultsRowColours[i] = roster->Entries[entry].SlotId == -1 ? kResultsColourNone : kResultsColourYellow;
        setName(1, i, roster->Entries[entry].Name);
        const Knocks knocks = Knocks::Of(static_cast<u32>(results->Points[entry]));
        usprintf(text, "%d", knocks.hits);
        setColumnText(2, i, text);
        if (results->FinishTimes[entry] == kDidNotFinishTime) {
            formatRaceTime(kDidNotFinishTime, text);
        } else {
            usprintf(text, "%d", knocks.falls);
        }
        setColumnText(3, i, text);
    }
}

// ONLINE: as many rows as there are riders; more than the game's six share the room of six.
void cRaceResultsOverlay::setRows(float y)
{
    int count = gGameData.Roster.Count;
    NumRows = count < kMostResults ? count : kMostResults;
    float height = MenuFont->MaxCharHeight * 0.85f;
    RowScale = 1.0f;
    float spacing = 18.0f;
    if (NumRows > 6) {
        float step = (height + spacing) * 6.0f / NumRows;
        RowScale = ps2_min(1.0f, (step - 1.0f) / height);
        spacing = step - height;
    }
    setRowLayout(y, spacing);
}

// ONLINE: a name, cut to what its column holds; people choose their own.
void cRaceResultsOverlay::setName(int column, int row, const unsigned short* name)
{
    unsigned short* text = getColumnText(column, row);
    copyText(text, name);
    float room = getColumnWidth(column) - 8.0f;
    for (int length = textLength(text); length > 1 && MenuFont->textExtent(text, 0, 0.85f * RowScale) > room;) {
        text[--length] = 0;
    }
}

int cRaceResultsOverlay::setShowoffStats()
{
    int group = 0;
    const tRiderStats* stats = &gGameData.Results.Stats;
    // The names in the rider's first column, the values in the one beside it.
    setColumnText(group, 0, appText(kResultScore));
    setColumnText(group, 1, appText(kResult180s));
    setColumnText(group, 2, appText(kResultFlips));
    setColumnText(group, 3, appText(kResultGrabs));
    setColumnText(group, 4, appText(kResultRails));
    setColumnText(group, 5, appText(kResultBiggestAir));
    group++;
    if (gGameData.Results.FinishTimes[0] == kDidNotFinishTime) { // ONLINE: says why there are none
        formatRaceTime(kDidNotFinishTime, getColumnText(group, 0));
    } else {
        setColumnText(group, 0, stats->TotalPoints);
    }
    setColumnText(group, 1, stats->SpinDegs / 180);
    setColumnText(group, 2, stats->FlipDegs / 360);
    setColumnText(group, 3, stats->NumGrabs);
    setColumnText(group, 4, stats->NumRails);
    formatRaceTime(EA::Math::floatToInt(stats->BiggestAirTime * 100.0f), getColumnText(group, 5));
    return 6;
}

void cRaceResultsOverlay::setupShowoffResults()
{
    cResultsOverlay::FirstColumnIsPlace = 0;
    IsShowoff = true;
    RowScale = 1.0f;
    SmallThirdHeading = 0;
    for (int i = 0; i < 8; i++) {
        gResultsHeadings[i][0] = 0;
    }
    NumColumns = 3;
    setTitle(appText(kOvShowoffResults));
    if (gGameData.MedalPoints) {
        Medal = getShowoffMedal(gGameData.Results.Stats.TotalPoints, gGameData.MedalPoints);
    }
    setRowLayout(140.0f, 3.0f);
    setColumnX(0, 191.0f);
    gResultsRowColours[0] = kResultsColourYellow;
    NumRows = setShowoffStats();
    setColumnWidth(0, 160.0f);
    setColumnWidth(1, 90.0f);
    setColumnWidth(2, 32.0f);
    setColumnAlign(0, kResultsAlignLeft);
    setColumnAlign(1, kResultsAlignRight);
    setColumnAlign(2, kResultsAlignRight);
}

void cRaceResultsOverlay::renderBack()
{
    if (cBackdropOverlay::MessageLines[0]) {
        drawPromptMessage();
        return;
    }
    drawHeader(460.0f);
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    if (IsShowoff) {
        // The medal won blinks.
        if (Medal != kMedalNone) {
            graphics->SetDrawLayer(RESULTS_LAYER_MEDAL);
            gShapeRenderer.setColour(COLOUR_WHITE);
            if (BlinkOn) {
                gShapeRenderer.scaleAlpha(TextAlpha);
            } else {
                gShapeRenderer.scaleAlpha(TextAlpha * 0.3f);
            }
            drawPicture(kMedalPictures[Medal], 166.0f, 112.0f, 0, 0.67f, 0.67f);
        }
    }
}

void cRaceResultsOverlay::drawBestTrick(float x, float y, float width, float height, int align)
{
    cTextBlock text;
    const unsigned short* title = appText(kResultBestTrick);
    text.setFont(MenuFont);
    text.init();
    text.setScale(0.83f, 0.83f);
    if (cAppMan::TheAppMan->Language == kLanguageGerman && SmallTitle) {
        text.setScale(0.747f, 0.747f);
    }
    // Title and name start at the left edge, or both end at the right one.
    float left = x;
    float titleLeft = x;
    if (align != TEXT_LEFT) {
        if (align != TEXT_CENTRE) {
            titleLeft = x + width - TitleFont->textExtent(title, 0, 0.66f);
            left = x;
            text.setAlign(TEXT_RIGHT);
        }
    } else {
        left = x;
        text.setAlign(TEXT_LEFT);
        titleLeft = left;
    }
    float top = y + TitleFont->MaxCharHeight * 0.66f + 6.0f;
    gShapeRenderer.setColour(COLOUR_YELLOW);
    gShapeRenderer.scaleAlpha(TextAlpha);
    if (IsShowoff && gGameData.Roster.Count == 1) {
        TitleFont->textShadowed(0.66f, titleLeft - 25.0f, y, title);
    } else {
        TitleFont->textShadowed(0.66f, titleLeft, y, title);
    }
    // The trick's name, in as many lines as it needs.
    text.setRect(left, top, width, height);
    text.addText(TrickName);
    text.wrapText(0);
    text.draw(-1, 0);
}

void cRaceResultsOverlay::renderFront()
{
    if (cBackdropOverlay::MessageLines[0]) {
        return;
    }
    cResultsOverlay::renderFront();
    tHUDResults* results = gGameData.getResults();
    tHUDRoster* roster = gGameData.getRoster();
    gShapeRenderer.setColour(COLOUR_YELLOW);
    gShapeRenderer.scaleAlpha(TextAlpha);
    // A showoff: the players' names over their columns, and their best tricks.
    if (IsShowoff) {
        TitleFont->textShadowed(0.7f, 226.0f, 122.0f, roster->Entries[0].Name);
        drawBestTrick(191.0f, 293.0f, 322.0f, 90.0f, 0);
    }
    // A race: how angry the race has made each rider of the computer, by a bar for each player.
    if (roster->Mode == kGameModePracticeRace) {
        gShapeRenderer.setColour(COLOUR_YELLOW);
        gShapeRenderer.scaleAlpha(TextAlpha);
        // The arrows beside the bars move to the side and start again.
        gResultsAnimFrame += 1.0f;
        if (gResultsAnimFrame > 30.0f) {
            gResultsAnimFrame = 0.0f;
        }
        float time = gResultsAnimFrame / 2.5f;
        for (int i = 0; i < NumRows; i++) {
            int entry = results->Order[i];
            if (roster->Entries[entry].HasAnger) { // ONLINE: every rider but the player in the game
                drawChangeBar(gResultsColumnPositions[2], gResultsRowPositions[i] + 3.0f * RowScale,
                    results->Records[entry].AngerBefore[0], results->Records[entry].AngerAfter[0], time, RowScale < 1.0f);
            }
        }
    }
    // The text below the table.
    if (Message[0]) {
        cTextBlock message;
        message.setFont(MenuFont);
        message.init();
        message.TextColour = COLOUR_YELLOW;
        message.AlphaScale = TextAlpha;
        message.setScale(0.8f, 0.8f);
        if (IsShowoff) {
            message.setRect(70.0f, 375.0f, 340.0f, 60.0f);
        } else {
            message.setRect(70.0f, 360.0f, 340.0f, 60.0f);
        }
        message.addText(Message);
        message.wrapText(0);
        message.draw(-1, 0);
    }
}

void cRaceResultsOverlay::updateOverlay()
{
    cResultsOverlay::updateOverlay();
    if (MessageLines[0] != 0) {
        int result = getMessageAnswer(-1);
        if (result == ANSWER_CANCEL) {
            SelectedEntry = 0;
        } else if (result == ANSWER_ACCEPT) {
            Chosen = RESULTS_QUIT;
        }
    } else {
        int buttons = getPressed(-1);
        if (buttons == 0 || NumEntries <= 0) {
            return;
        }
        if (buttons & PAD_X) {
            if (!isEnabled(SelectedEntry)) {
                return;
            }
            playConfirmSound();
            if (Entries[SelectedEntry].Id == RESULTS_QUIT) {
                setMessage(appText(kOVAreYouSure), 0, appText(kOVYes), 0, appText(kOVNo));
            } else {
                Chosen = Entries[SelectedEntry].Id;
            }
        } else if (buttons & PAD_UP) {
            playMoveSound();
            SelectedEntry--;
            if (SelectedEntry < 0) {
                SelectedEntry = NumEntries - 1;
            }
        } else if (buttons & PAD_DOWN) {
            playMoveSound();
            SelectedEntry = (SelectedEntry + 1) % NumEntries;
        }
    }
}

} // namespace ssx::online::tricky::hud
