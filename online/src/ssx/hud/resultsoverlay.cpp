// Copied from SSX (2000)'s decomp (ui/overlayman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "overlays.h"
#include "textblock.h"

#include "ssx/online/options.h"

namespace ssx::online::ssx1::hud {
// Where a place of the 640 wide screen goes in a wider picture, over all of which the results are spread (PORT), and how far
// that goes on past each side.
static float wideX(float x)
{
    return 320.0f + (x - 320.0f) * (320.0f + port_ui_margin()) / 320.0f;
}
#define WIDE_MARGIN port_ui_margin()
#define wideColumn(i) wideX(gResultsColumnPositions[i])
#define ADD_PROMPT(type, label) (Prompts[NumPrompts].set(type, label), NumPrompts++)

void animateBackdropPanel(cBackdropOverlay* overlay, int index);

const int gCoursePictures[11] = {
    PICTURE_SNOWDREAM,      PICTURE_MESABLANCA,   PICTURE_NO_COURSE,     PICTURE_PIPEDREAM,
    PICTURE_TOKYO_MEGAPLEX, PICTURE_ELYSIUM_ALPS, PICTURE_ALOHA_ICE_JAM, PICTURE_NO_COURSE,
    PICTURE_MERQURY_CITY,   PICTURE_NO_COURSE,    PICTURE_NO_COURSE,
};

const int kMedalPictures[3] = { PICTURE_MEDAL_GOLD, PICTURE_MEDAL_SILVER, PICTURE_MEDAL_BRONZE };

// Fills the screen with the box, starts the snow flakes and the lines, and looks up the messages' texts.
cBackdropOverlay::cBackdropOverlay()
{
    BoxTop = 0.0f;
    BoxLeft = 0.0f;
    BoxWidth = 640.0f;
    BoxHeight = 480.0f;
    for (int i = 0; i < 5; i++) {
        Panels[i].TimeLeft = 0.0f;
        animateBackdropPanel(this, i);
    }
    for (int j = 0; j < 3; j++) {
        Lines[j].Speed = 0.0f;
        updateBackdropLine(j);
    }
}

// Covers the whole screen, with a rounded corner at the top right and one at the bottom left.
void cBackdropOverlay::drawBackdrop()
{
    gGraphicsMan.SetDepthMask(0);
    gGraphicsMan.SetBlendMode(GM_BLEND_ALPHA);
    gGraphicsMan.SetTextureClamp(GM_CLAMP_EDGE);
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    tOverlayPicture* corner = getOverlayPicture(this, PICTURE_PANEL_CORNER);
    drawPicture(this, PICTURE_PANEL_CORNER, 660.0f + WIDE_MARGIN, -20.0f, PICTURE_FROM_RIGHT, 1.0f, 1.0f);
    drawPicture(this, PICTURE_PANEL_CORNER, -20.0f - WIDE_MARGIN, 500.0f, PICTURE_MIRRORED | PICTURE_UPSIDE_DOWN |
                PICTURE_FROM_BOTTOM, 1.0f, 1.0f);
    float height = corner->Height;
    float width = corner->Width;
    drawPicture(this, PICTURE_PLAIN, -20.0f - WIDE_MARGIN, -20.0f, 0, 680.0f + WIDE_MARGIN * 2.0f - width, 520.0f - height);
    drawPicture(this, PICTURE_PLAIN, 660.0f + WIDE_MARGIN - width, height + -20.0f, 0, width, 520.0f - height);
    drawPicture(this, PICTURE_PLAIN, width + -20.0f - WIDE_MARGIN, 500.0f - height, 0,
        680.0f + WIDE_MARGIN * 2.0f - (width + width), height);
    drawPanels();
    gGraphicsMan.SetDepthMask(1);
}

// The moving part of the backdrop: five snow flakes and three lines.
void cBackdropOverlay::drawPanels()
{
    gGraphicsMan.SetDrawLayer(4);
    gGraphicsMan.SetBlendMode(GM_BLEND_ALPHA);
    gShapeRenderer.setColour(0.3f, 1.0f, 1.0f, 1.0f);
    for (int i = 0; i < 5; i++) {
        drawPicture(this, PICTURE_LOADING, Panels[i].X, Panels[i].Y, PICTURE_CENTRED, Panels[i].Size,
            Panels[i].Size);
    }
    gGraphicsMan.SetTexture(-1, 1);
    for (int j = 0; j < 3; j++) {
        gShapeRenderer.drawLine(Lines[j].Left, Lines[j].Y, Lines[j].Right,
                                 Lines[j].Y);
    }
}

// Moves the snow flakes and the lines by one frame.
void cBackdropOverlay::animateBackdrop()
{
    tBackdropPanel* panel = Panels;
    for (int i = 0; i < 5; i++, panel++) {
        panel->TimeLeft -= 1.0f / 60.0f;
        animateBackdropPanel(this, i);
    }
    int j = 0;
    tBackdropLine* line = Lines;
    for (; j < 3; j++, line++) {
        line->X -= line->Speed * (1.0f / 60.0f);
        updateBackdropLine(j);
    }
}

// Turns up one of the backdrop's five snow flakes and lets it go by its size; a new one is placed inside the dialogue when it has faded or
// left it (retail tests the lower edge with x).
void animateBackdropPanel(cBackdropOverlay* overlay, int index)
{
    tBackdropPanel* panel = &overlay->Panels[index];
    if (panel->TimeLeft <= 0.0f || panel->X < overlay->BoxLeft + 35.0f
        || overlay->BoxLeft + overlay->BoxWidth - 35.0f < panel->X
        || panel->Y < overlay->BoxTop + 35.0f
        || overlay->BoxTop + overlay->BoxHeight - 35.0f < panel->X) {
        float life = 2.0f - static_cast<float>(BXrand() % 100) * 0.01f;
        panel->Life = life;
        panel->TimeLeft = life;
        panel->X = overlay->BoxLeft + 35.0f
            + static_cast<float>(BXrand() % static_cast<int>(overlay->BoxWidth - 70.0f));
        panel->Y = overlay->BoxTop + 35.0f
            + static_cast<float>(BXrand() % static_cast<int>(overlay->BoxHeight - 70.0f));
    }
    float life = panel->Life;
    if (panel->TimeLeft < life * 0.5f) {
        panel->Size = panel->TimeLeft;
    } else {
        panel->Size = life - panel->TimeLeft;
    }
}

// Cuts a line off at the box's edges; one that has left the box starts again at the right with another speed.
void cBackdropOverlay::updateBackdropLine(int index)
{
    tBackdropLine* line = &Lines[index];
    if (line->Speed <= 0.0f || line->X + BoxWidth * 0.8f < BoxLeft || line->Y < BoxTop ||
        BoxTop + BoxHeight < line->Y) {
        line->X = BoxLeft + BoxWidth;
        unsigned int chance = BXrand() % 100u;
        line->Speed = (1.0f - chance * 0.002f) * 200.0f;
        line->Y = BoxTop + BoxHeight * (0.9f - index * 0.04f);
    }
    line->Left = line->X;
    line->Right = line->X + BoxWidth * 0.8f;
    if (line->Left < BoxLeft) {
        line->Left = BoxLeft;
    }
    if (BoxLeft + BoxWidth < line->Right) {
        line->Right = BoxLeft + BoxWidth;
    }
}

// Lays out the rows from y down: the headings' line, then the places of 17 rows.
void cResultsOverlay::setRows(float y)
{
    float width = gApplication.getGame()->MenuFont->MaxCharHeight;
    float height = gApplication.getGame()->TitleFont->MaxCharHeight;
    gResultsHeadingY = y;
    gResultsRowPositions[0] = y + width + 4.0f;
    float step = height + 2.0f;
    for (int i = 1; i <= 16; i++) {
        gResultsRowPositions[i] = gResultsRowPositions[i - 1] + step;
    }
}

// Empties the table's headings and cells. Every column is back in the title font.
void cResultsOverlay::clear()
{
    MEM_fill(gResultsHeadings, 0, sizeof gResultsHeadings);
    MEM_fill(gResultsCells, 0, sizeof gResultsCells);
    MEM_fill(gResultsColumnUsesMenuFont, 0, sizeof gResultsColumnUsesMenuFont);
}

// Draws what every result screen has: the course's picture, the rule under the heading, and the lines offered with a
// bar and the X button on the one chosen.
void cResultsOverlay::drawResultsBackground()
{
    drawBackdrop();
    gGraphicsMan.SetDrawLayer(5);
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 0);
    int track = gGameData.Roster.Track;
    int course = track >= 0 && track < 11 ? gCoursePictures[track] : PICTURE_NO_COURSE;
    if (course != PICTURE_NO_COURSE) {
        drawPicture(this, course, wideX(40.0f), 70.0f, PICTURE_FROM_BOTTOM, 1.0f, 1.0f);
    } else { // ONLINE: another game's course, or one that the game has no picture for
        cFont* title = gApplication.getGame()->TitleFont;
        title->textShadowed(1.6f, wideX(40.0f), 70.0f - title->MaxCharHeight * 1.6f, gGameData.CourseName);
    }
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    gGraphicsMan.SetTexture(-1, 1);
    gGraphicsMan.SetBlendMode(GM_BLEND_ALPHA);
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    gShapeRenderer.drawRect(wideX(100.0f), 78.5f, wideX(600.0f) - wideX(100.0f), 3.0f);
    drawPicture(this, PICTURE_DISC, wideX(100.0f), 80.0f, PICTURE_CENTRED, 0.5f, 0.5f);
    cFont* font = gApplication.getGame()->MenuFont;
    gGraphicsMan.SetDrawLayer(6);
    float line = font->MaxCharHeight;
    float spacing = line + 4.0f;
    if (NumPrompts > 0 && Selected >= 0) {
        int widest = 0;
        for (int i = 0; i < NumPrompts; i++) {
            int width = font->textExtent(Prompts[i].Text, 0, 1.0f);
            if (widest < width) {
                widest = width;
            }
        }
        float left = 615.0f + WIDE_MARGIN - widest - 20.0f;
        float top = 450.0f - spacing * (NumPrompts - Selected - 1);
        float width = 640.0f + WIDE_MARGIN - left;
        float one = 1.0f;
        gGraphicsMan.SetTexture(-1, 1);
        gShapeRenderer.setColour(0.7f, 0.15686275f, 0.29411766f, 0.78431374f);
        ASSERT(one == 1.0f); // compiled out; it keeps the 1.0f in a register, as retail has it
        gShapeRenderer.drawRect(left + 14.0f, top + -2.0f, width, line);
        gShapeRenderer.setColour(one, one, one, one);
        drawPicture(this, PICTURE_X, left, top + line * 0.35f, PICTURE_CENTRED, one, one);
    }
}

// Moves the backdrop and blinks the cursor: 36 frames on, 19 off.
void cResultsOverlay::updateOverlay()
{
    if (BoxWidth >= 640.0f) { // PORT: the backdrop's flakes and lines go over the whole of a wide picture
        BoxLeft = -port_ui_margin();
        BoxWidth = 640.0f + port_ui_margin() * 2.0f;
    }
    animateBackdrop();
    BlinkOn = 0;
    BlinkTicks++;
    if (BlinkTicks < 36) {
        BlinkOn = 1;
    } else if (BlinkTicks >= 55) {
        BlinkTicks = 0;
    }
}

// Draws a results screen: the title, the column headings, the table and the prompts at the bottom right.
void cResultsOverlay::renderFront()
{
    ASSERT(NumRows < 17);
    ASSERT(NumPrompts < 6);
    cFont* title = gApplication.getGame()->TitleFont;
    cFont* menu = gApplication.getGame()->MenuFont;
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    menu->text(wideX(110.0f), 85.0f, gResultsTitle, 1.2f);

    for (int i = 0; i < NumColumns; i++) {
        if (gResultsHeadings[i]) {
            float x;
            switch (gResultsColumnAlign[i]) {
            case kResultsAlignLeft:
                x = wideColumn(i);
                break;
            case kResultsAlignCentre:
                x = (wideColumn(i + 1) + wideColumn(i) - menu->textExtent(gResultsHeadings[i], 0, 1.0f)) * 0.5f;
                break;
            case kResultsAlignRight:
                x = wideColumn(i + 1) - menu->textExtent(gResultsHeadings[i], 0, 1.0f);
                break;
            default:
                ASSERT(0);
                x = wideColumn(i);
                break;
            }
            tResultsColour colour = gResultsColumnColours[i];
            gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
            switch (colour) {
            case kResultsColourYellow:
                gShapeRenderer.setColour(1.0f, 1.0f, 0.8235294f, 0.0f);
                break;
            case kResultsColourOrange:
                gShapeRenderer.setColour(1.0f, 1.0f, 0.3f, 0.3f);
                break;
            }
            menu->textShadowed(x, gResultsHeadingY, gResultsHeadings[i]);
        }
    }

    for (int row = 0; row < NumRows; row++) {
        for (int column = 0; column < NumColumns; column++) {
            gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
            if (gResultsRowColours[row] != kResultsColourNone || gResultsColumnColours[column] != kResultsColourNone) {
                tResultsColour colour = gResultsColumnColours[column];
                if (colour < gResultsRowColours[row]) {
                    colour = gResultsRowColours[row];
                }
                switch (colour) {
                case kResultsColourYellow:
                    gShapeRenderer.setColour(1.0f, 1.0f, 0.8235294f, 0.0f);
                    break;
                case kResultsColourOrange:
                    gShapeRenderer.setColour(1.0f, 1.0f, 0.5f, 0.0f);
                    break;
                }
            }
            if (gResultsCells[column][row]) {
                cFont* font = gResultsColumnUsesMenuFont[column] ? menu : title;
                float x;
                switch (gResultsColumnAlign[column]) {
                case kResultsAlignLeft:
                    x = wideColumn(column);
                    break;
                case kResultsAlignCentre:
                    x = (wideColumn(column + 1) + wideColumn(column) - font->textExtent(gResultsCells[column][row], 0, 1.0f)) * 0.5f;
                    break;
                case kResultsAlignRight:
                    x = wideColumn(column + 1) - font->textExtent(gResultsCells[column][row], 0, 1.0f);
                    break;
                default:
                    ASSERT(0);
                    x = wideColumn(column);
                    break;
                }
                font->textShadowed(x, gResultsRowPositions[row], gResultsCells[column][row]);
            }
        }
    }

    if (NumPrompts > 0) {
        int widest = 0;
        for (int i = 0; i < NumPrompts; i++) {
            int width = menu->textExtent(Prompts[i].Text, 0, 1.0f);
            if (widest < width) {
                widest = width;
            }
        }
        float line = menu->MaxCharHeight + 4.0f;
        float y = 450.0f;
        float x = 615.0f + WIDE_MARGIN - widest;
        for (int i = NumPrompts - 1; i >= 0; i--) {
            gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
            if (!isEnabled(i)) { // ONLINE: always in the game
                gShapeRenderer.setColour(0.5f, 1.0f, 1.0f, 1.0f);
            }
            if (i == Selected) {
                gShapeRenderer.setColour(1.0f, 1.0f, 0.8235294f, 0.0f);
            }
            menu->textShadowed(x, y, Prompts[i].Text);
            y -= line;
        }
    }
}

// Empties the table and fills it for the race's mode.
void cRaceResultsOverlay::onShow(int arg)
{
    cResultsOverlay::clear();
    MEM_fill(Message, 0, sizeof Message);
    MEM_fill(TrickName, 0, sizeof TrickName);
    Selected = 0;
    Chosen = -1;
    setup(); // ONLINE: again whenever somebody else has finished
    gpBXAudio->SayResultsScreen();
}

// ONLINE: the second half of onShow.
void cRaceResultsOverlay::setup()
{
    int i;
    NumPrompts = 0;
    Medal = kMedalNone;
    MessageY = 224.0f;
    ShowsBestTricks = 0;
    MedalX = 320.0f;
    MessageX = 320.0f;
    for (i = 0; i < 16; i++) {
        gResultsRowColours[i] = kResultsColourNone;
    }
    for (i = 0; i < 8; i++) {
        gResultsColumnColours[i] = kResultsColourNone;
        gResultsColumnUsesMenuFont[i] = kFalse;
    }
    ADD_PROMPT(RESULTS_CONTINUE, appText(kOvOptionContinue));
    if (OffersRestart) {
        ADD_PROMPT(RESULTS_RESTART, appText(kOvOptionRestart));
    }
    ADD_PROMPT(RESULTS_QUIT, appText(kOvOptionQuit));
    if (Selected >= NumPrompts) {
        Selected = 0;
    }
    if (gGameData.Roster.Mode == kGameModePracticeKnockdown) {
        setupKnockdownResults();
    } else if (gGameData.Roster.Mode != kGameModePracticeShowoff || gGameData.Roster.NumPlayers > 1) {
        setupRaceStandings();
    } else {
        setupShowoffResults();
    }
}

// Sets up a race's final standings: the headings, the prompts for the game's mode and a line per rider.
void cRaceResultsOverlay::setupRaceStandings()
{
    tRaceRoster* roster = gGameData.getRoster();
    tRaceResults* results = gGameData.getResults();

    setRows(125.0f);
    setColumnX(0, 110.0f);
    setColumnWidth(0, 70.0f);
    setColumnWidth(1, 300.0f); // ONLINE: with the room of the riders' column, as people choose their own names
    setColumnWidth(2, 0.0f);
    setColumnWidth(3, 90.0f);
    setColumnAlign(0, kResultsAlignLeft);
    setColumnAlign(1, kResultsAlignLeft);
    setColumnAlign(2, kResultsAlignCentre);
    setColumnAlign(3, kResultsAlignRight);
    copyText(gResultsHeadings[0], appText(kOvTitleRank));
    copyText(gResultsHeadings[1], appText(kOvTitleName));
    copyText(gResultsHeadings[3], appText(kOvTitleTime));
    cResultsOverlay::NumColumns = 4;
    cResultsOverlay::NumRows = roster->NumPlayers < kMostResults ? roster->NumPlayers : kMostResults;
    MessageY = 345.0f;
    MessageX = 320.0f;

    bool showoff = roster->Mode == kGameModePracticeShowoff; // ONLINE: more than two in a showoff have this table too, with their points
    if (showoff) {
        copyText(gResultsHeadings[3], appText(kOvTitlePoints));
    }
    copyText(gResultsTitle, appText(showoff ? kOvShowoffResults : kOvSingleEventResults));

    for (int i = 0; i < cResultsOverlay::NumRows; i++) {
        int rider = results->Places[i];
        usprintf(gResultsCells[0][i], "%d", results->Ranks[i]);
        setName(1, i, roster->Players[rider].Name);
        if (showoff && results->Times[rider] != kDidNotFinishTime) {
            usprintf(gResultsCells[3][i], "%d", results->Points[rider]);
        } else {
            formatTime(results->Times[rider], gResultsCells[3][i]);
        }
        int player = roster->Players[rider].Rider;
        gResultsRowColours[i] = player == -1 ? kResultsColourNone : kResultsColourYellow;
    }
}

// Sets the result screen up: the columns, the headings and each rider's cells.
void cRaceResultsOverlay::setupKnockdownResults()
{
    tRaceRoster* roster = gGameData.getRoster();
    tRaceResults* results = gGameData.getResults();
    setRows(125.0f);
    setColumnX(0, 110.0f);
    setColumnAlign(1, kResultsAlignCentre);
    setColumnWidth(0, 70.0f);
    setColumnWidth(1, 180.0f);
    setColumnAlign(2, kResultsAlignCentre);
    setColumnWidth(2, 90.0f);
    setColumnAlign(0, kResultsAlignLeft);
    setColumnWidth(3, 90.0f);
    setColumnAlign(3, kResultsAlignRight);
    MessageY = 345.0f;
    MessageX = 320.0f;
    copyText(gResultsTitle, appText(kOvKnockdownResults));
    copyText(gResultsHeadings[0], appText(kOvTitleRank));
    copyText(gResultsHeadings[1], appText(kOvTitleName));
    copyText(gResultsHeadings[2], appText(kOvTitleHits));
    copyText(gResultsHeadings[3], appText(kOvTitleFalls));
    cResultsOverlay::NumColumns = 4;
    cResultsOverlay::NumRows = roster->NumPlayers < kMostResults ? roster->NumPlayers : kMostResults;
    for (int i = 0; i < cResultsOverlay::NumRows; i++) {
        int rider = results->Places[i];
        const Knocks knocks = Knocks::Of(static_cast<u32>(results->Points[rider])); // ONLINE: of riders on other machines as well
        usprintf(gResultsCells[0][i], "%d", results->Ranks[i]);
        setName(1, i, roster->Players[rider].Name);
        usprintf(gResultsCells[2][i], "%d", knocks.hits);
        if (results->Times[rider] == kDidNotFinishTime) { // ONLINE
            formatTime(kDidNotFinishTime, gResultsCells[3][i]);
        } else {
            usprintf(gResultsCells[3][i], "%d", knocks.falls);
        }
        gResultsRowColours[i] = roster->Players[rider].Rider != -1 ? kResultsColourYellow : kResultsColourNone;
    }
}

// ONLINE: a name, cut to what its column holds.
void cRaceResultsOverlay::setName(int column, int row, const unsigned short* name)
{
    unsigned short* text = copyText(gResultsCells[column][row], name);
    float room = gResultsColumnPositions[column + 1] - gResultsColumnPositions[column] - 8.0f;
    for (int length = textLength(text); length > 1 && gApplication.getGame()->TitleFont->textExtent(text, 0, 1.0f) > room;) {
        text[--length] = 0;
    }
}

// Writes a rider's statistics into two columns of the table, from the row given; gives the next free row. The first
// heading says whether the rider is among those of gNewRecords.
int cRaceResultsOverlay::addShowoffStats(int column, int row)
{
    int first = row;
    const tRiderResult* stats = &gGameData.getResults()->Stats;
    bool found = gGameData.IsNewRecord;
    if (!found) {
        copyText(gResultsCells[column][row], appText(kResultsStylePoints));
    } else {
        copyText(gResultsCells[column][row], appText(kOvNewRecord));
    }
    row++;
    widenText(gResultsCells[column][row], "");
    row++;
    copyText(gResultsCells[column][row], appText(kResult180s));
    row++;
    copyText(gResultsCells[column][row], appText(kResultFlips));
    row++;
    copyText(gResultsCells[column][row], appText(kResultGrabs));
    row++;
    copyText(gResultsCells[column][row], appText(kResultRails));
    row++;
    copyText(gResultsCells[column][row], appText(kResultBiggestAir));
    row = first;
    column += 2;
    if (gGameData.getResults()->Times[0] == kDidNotFinishTime) { // ONLINE: says why there are none
        formatTime(kDidNotFinishTime, gResultsCells[column][row]);
    } else {
        usprintf(gResultsCells[column][row], "%d", stats->Score);
    }
    row++;
    widenText(gResultsCells[column][row], "");
    row++;
    usprintf(gResultsCells[column][row], "%d", stats->SpinDegrees / 180);
    row++;
    usprintf(gResultsCells[column][row], "%d", stats->FlipDegrees / 360);
    row++;
    usprintf(gResultsCells[column][row], "%d", stats->NumGrabs);
    row++;
    usprintf(gResultsCells[column][row], "%d", stats->NumRails);
    row++;
    formatTime(EA::Math::floatToInt(stats->LongestAir * 100.0f), gResultsCells[column][row]);
    return row + 1;
}

// Sets up a showoff's results: the prompts, a column of statistics for each rider, the winners and the medal.
void cRaceResultsOverlay::setupShowoffResults()
{
    int i;
    tRaceRoster* roster = gGameData.getRoster();
    tRaceResults* results = gGameData.getResults();

    MessageY = 400.0f;
    MessageX = 325.0f;
    ShowsBestTricks = 1;
    for (i = 0; i < 16; i++) {
        gResultsRowColours[i] = kResultsColourNone;
    }
    for (i = 0; i < 8; i++) {
        gResultsColumnColours[i] = kResultsColourNone;
    }

    cResultsOverlay::NumColumns = roster->NumPlayers * 4;
    copyText(gResultsTitle, appText(kOvShowoffResults));

    if (gGameData.MedalPoints) {
        Medal = getShowoffMedal(results->Stats.Score, gGameData.MedalPoints);
    }
    setRows(95.0f);
    setColumnX(0, 160.0f);
    copyText(gResultsCells[2][0], roster->Players[0].Name);

    gResultsRowColours[0] = kResultsColourYellow;
    gResultsRowColours[2] = kResultsColourOrange;
    cResultsOverlay::NumRows = addShowoffStats(1, 2);

    setColumnWidth(0, 10.0f);
    setColumnWidth(1, 160.0f);
    setColumnWidth(2, 10.0f);
    setColumnWidth(3, 90.0f);
    setColumnWidth(4, 160.0f);
    setColumnWidth(5, 10.0f);
    setColumnWidth(6, 90.0f);
    setColumnWidth(7, 10.0f);
    setColumnAlign(0, kResultsAlignLeft);
    setColumnAlign(1, kResultsAlignRight);
    setColumnAlign(2, kResultsAlignCentre);
    setColumnAlign(3, kResultsAlignLeft);
    setColumnAlign(4, kResultsAlignRight);
    setColumnAlign(5, kResultsAlignCentre);
    setColumnAlign(6, kResultsAlignLeft);
    setColumnAlign(7, kResultsAlignRight);
    gResultsColumnUsesMenuFont[1] = kTrue;
    gResultsColumnUsesMenuFont[3] = kTrue;
    gResultsColumnUsesMenuFont[4] = kTrue;
    gResultsColumnUsesMenuFont[6] = kTrue;

    if (Medal != kMedalNone) {
        int width = gApplication.getGame()->MenuFont->textExtent(gResultsCells[2][0], 0, 1.0f);
        MedalX = (gResultsColumnPositions[3] + gResultsColumnPositions[2]) * 0.5f - width / 2 - 5.0f;
    }
}

// Draws the results' background, with the medal beside a showoff's name.
void cRaceResultsOverlay::renderBack()
{
    drawResultsBackground();
    if (ShowsBestTricks && Medal != kMedalNone && cResultsOverlay::BlinkOn) {
        drawPicture(this, kMedalPictures[Medal],
            MedalX + (wideColumn(3) + wideColumn(2) - gResultsColumnPositions[3] - gResultsColumnPositions[2]) * 0.5f, 117.0f, PICTURE_FROM_RIGHT, 0.5f, 0.5f);
    }
}

// Draws the name of a rider's best trick under a heading, in a box. align: tResultsAlign (centred: on x).
void cRaceResultsOverlay::drawBestTrick(float x, float y, float width, float height, int align)
{
    cTextBlock text;
    const unsigned short* title = appText(kResultBestTrick);
    cFont* font = gApplication.getGame()->MenuFont;
    text.setFont(font);
    text.init();
    text.setScale(1.0f, 1.0f);
    float left;
    float titleX;
    switch (align) {
    default: {
        int titleWidth = font->textExtent(title, 0, 1.2f);
        text.RightAligned = 1;
        text.Centred = 0;
        titleX = x + width - titleWidth;
        left = x;
        break;
    }
    case kResultsAlignLeft:
        left = x;
        text.Centred = 0;
        titleX = left;
        text.RightAligned = 0;
        break;
    case kResultsAlignCentre: {
        int titleWidth = font->textExtent(title, 0, 1.2f);
        text.Centred = align;
        text.RightAligned = 0;
        left = x - width * 0.5f;
        titleX = x - titleWidth / 2;
        break;
    }
    }
    float line = font->MaxCharHeight * 1.2f + -3.0f;
    height -= line;
    float top = y + line;
    ASSERT(height > 0.0f);
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 0.0f);
    font->textShadowed(1.2f, titleX, y, title);
    text.setRect(left, top, width, height);
    text.addText(TrickName);
    text.wrapText();
    text.draw();
}

// Draws the memory card's dialogue, or the results' texts: the table, the best tricks and the medal's message.
void cRaceResultsOverlay::renderFront()
{
    cResultsOverlay::renderFront();
    cFont* font = gApplication.getGame()->MenuFont;
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    if (ShowsBestTricks) {
        drawBestTrick(320.0f, 320.0f, 400.0f, 90.0f, kResultsAlignCentre);
    }
    if (Message[0]) {
        cTextBlock text;
        text.setFont(font);
        text.init();
        text.TextColour = tARGB(1.0f, 1.0f, 1.0f, 0.0f);
        text.setScale(1.3f, 1.3f);
        text.Centred = 1;
        text.RightAligned = 0;
        text.setRect(wideX(MessageX) - 150.0f,
                           MessageY, 300.0f, 60.0f);
        text.addText(Message);
        text.wrapText();
        text.draw();
    }
}

// The choice of a line.
void cRaceResultsOverlay::updateOverlay()
{
    cResultsOverlay::updateOverlay();
    int buttons = getPressed(-1);
    if (!buttons || cResultsOverlay::NumPrompts <= 0) {
        return;
    }
    if (buttons & PAD_X) {
        if (isEnabled(Selected)) { // ONLINE: always in the game
            playConfirmSound();
            Chosen = Prompts[cResultsOverlay::Selected].Type; // ONLINE: for whoever shows it
        }
    } else if (buttons & PAD_UP) {
        playMoveSound();
        cResultsOverlay::Selected--;
        if (cResultsOverlay::Selected < 0) {
            cResultsOverlay::Selected = cResultsOverlay::NumPrompts - 1;
        }
    } else if (buttons & PAD_DOWN) {
        playMoveSound();
        cResultsOverlay::Selected = (cResultsOverlay::Selected + 1) % cResultsOverlay::NumPrompts;
    }
}
} // namespace ssx::online::ssx1::hud
