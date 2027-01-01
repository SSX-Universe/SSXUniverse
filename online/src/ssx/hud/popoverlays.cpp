// Copied from SSX (2000)'s decomp (ui/overlayman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "overlays.h"

namespace ssx::online::ssx1::hud {
const tPopLine kPlace1PopLines[3] = { { PICTURE_DIGIT_1, 0.0f, 1.0f, 1.0f }, { PICTURE_ST, 0.0f, 1.0f, 1.0f },
    { PICTURE_LIST_END, 0.0f, 1.0f, 1.0f } };

const tPopLine kPlace2PopLines[3] = { { PICTURE_DIGIT_2, 0.0f, 1.0f, 1.0f }, { PICTURE_ND, 0.0f, 1.0f, 1.0f },
    { PICTURE_LIST_END, 0.0f, 1.0f, 1.0f } };

const tPopLine kPlace3PopLines[3] = { { PICTURE_DIGIT_3, 0.0f, 1.0f, 1.0f }, { PICTURE_RD, 0.0f, 1.0f, 1.0f },
    { PICTURE_LIST_END, 0.0f, 1.0f, 1.0f } };

const tPopLine kPlace4PopLines[3] = { { PICTURE_DIGIT_4, 0.0f, 1.0f, 1.0f }, { PICTURE_TH, 0.0f, 1.0f, 1.0f },
    { PICTURE_LIST_END, 0.0f, 1.0f, 1.0f } };

const tPopLine kPlace5PopLines[3] = { { PICTURE_DIGIT_5, 0.0f, 1.0f, 1.0f }, { PICTURE_TH, 0.0f, 1.0f, 1.0f },
    { PICTURE_LIST_END, 0.0f, 1.0f, 1.0f } };

const tPopLine kPlace6PopLines[3] = { { PICTURE_DIGIT_6, 0.0f, 1.0f, 1.0f }, { PICTURE_TH, 0.0f, 1.0f, 1.0f },
    { PICTURE_LIST_END, 0.0f, 1.0f, 1.0f } };

const tPopLine* kPlacePopLines[6] = { kPlace1PopLines, kPlace2PopLines, kPlace3PopLines, kPlace4PopLines,
    kPlace5PopLines, kPlace6PopLines };

const tPopLine kMedalPopLines[3] = {
    { PICTURE_MEDAL_GOLD, -3.0f, 1.0f, 1.0f },
    { PICTURE_MEDAL_SILVER, -3.0f, 1.0f, 1.0f },
    { PICTURE_MEDAL_BRONZE, -3.0f, 1.0f, 1.0f },
};

const tPopLine kPlaceWordPopLines[3] = {
    { PICTURE_SPACE, 0.0f, 1.0f, 1.0f },
    { PICTURE_PLACE, 0.0f, 1.0f, 1.0f },
    { PICTURE_LIST_END, 0.0f, 1.0f, 1.0f },
};

// Shows the first number. The race's timer runs from -300 to 0 by 2 a frame, so that each of the five numbers stays
// for half a second.
void cCountdownOverlay::onShow(int arg)
{
    GoFrames = 90;
    float time = gApplication.getGame()->AI->EventTimer * (1.0f / 60.0f);
    int count = -static_cast<int>(time);
    Number = count + 1;
    Progress = 1.0f - time - count;
}

// Follows the countdown, then keeps GO! up for a second and a half and goes.
void cCountdownOverlay::updateOverlay()
{
    if (!gApplication.getGame()->OverlayMan->isGamePaused()) {
        cAI* ai = gApplication.getGame()->AI;
        if (ai->CurrentAIState == AIS_Countdown) {
            float time = ai->EventTimer * (1.0f / 60.0f);
            int count = -static_cast<int>(time);
            Number = count + 1;
            Progress = 1.0f - time - count;
        } else if (--GoFrames < 0) {
            (void)0; // ONLINE: whoever shows it looks at GoFrames
        } else {
            float left = GoFrames / 90.0f;
            Number = 0;
            Progress = 1.0f - left;
        }
    }
    ASSERT(this); // inferred: it keeps the call above from becoming a jump
}

// The number, which shrinks from twice its size to its size, or GO!, which grows and fades out in its second half.
void cCountdownOverlay::renderBack()
{
    if (!gApplication.getGame()->OverlayMan->isGamePaused()) {
        int done;
        ASSERT((unsigned int)Number < 10);
        gGraphicsMan.SetDrawLayer(9);
        if (Number == 0) {
            float alpha = 1.0f;
            if (Progress > 0.5f) {
                alpha = 2.0f - (Progress + Progress);
            }
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
            drawPicture(this, PICTURE_GO, 320.0f, 240.0f, PICTURE_CENTRED, Progress * 1.8f, Progress * 1.8f);
            ASSERT(this);
        } else {
            gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
            drawNumber(this, 1, Number, PICTURE_CENTRED, 320.0f, 240.0f, Progress, Progress, 0.0f);
            // Retail calls rather than tail-jumps: a dead local is assigned after the call.
            done = 1;
        }
    }
}

// Adds a list of pictures to a view's finishing message, over the old end mark.
void cPopFinishOverlay::addPopLines(const tPopLine* line, int view)
{
    ASSERT(line);
    int count = NumLines[view];
    tPopLine* lines = PopLines[view];
    if (count > 0) {
        count--;
    }
    while (line->Type != PICTURE_LIST_END) {
        ASSERT(count < kMostPopLines - 1);
        lines[count].Type = line->Type;
        lines[count].OffsetY = line->OffsetY;
        lines[count].ScaleX = line->ScaleX * ScaleX;
        lines[count].ScaleY = line->ScaleY * ScaleY;
        count++;
        line++;
    }
    lines[count].Type = line->Type;
    count++;
    NumLines[view] = count;
}

// Adds one picture and an end mark.
void cPopFinishOverlay::addPopLine(const tPopLine* line, int view)
{
    int count = NumLines[view];
    int* counts = NumLines;
    ASSERT(count < kMostPopLines - 1);
    tPopLine* lines = PopLines[view];
    if (count > 0) {
        count--;
    }
    lines[count].Type = line->Type;
    lines[count].OffsetY = line->OffsetY;
    lines[count].ScaleX = line->ScaleX * ScaleX;
    lines[count].ScaleY = line->ScaleY * ScaleY;
    count++;
    lines[count].Type = PICTURE_LIST_END;
    count++;
    counts[view] = count;
}

// Starts a view's message, eight frames from now.
void cPopFinishOverlay::onShow(int arg)
{
    if (arg < 0) {
        arg = 0;
    }
    int view = arg;
    ASSERT(view < kViews);
    Delay[view] = 8;
    IsWaiting[view] = kTrue;
    X = 320.0f;
    Y = 240.0f;
    ScaleX = 1.8f;
    ScaleY = 1.8f;
}

void cPopFinishOverlay::updateOverlay()
{
    if (gApplication.getGame()->OverlayMan->isGamePaused()) {
        return;
    }
    for (int i = 0; i < kViews; i++) {
        if (IsWaiting[i] && --Delay[i] == 0) {
            IsWaiting[i] = kFalse;
            ShowsLines[i] = kFalse;
            NumLines[i] = 0;
            ViewPopText[i][0] = 0;
            switch (gGameData.Roster.Mode) {
            case kGameModePracticeShowoff:
            case kGameModeCircuitShowoff: {
                cBoarder* rider = gApplication.getGame()->getView(i)->Boarder;
                const tRiderResult& stats = rider->getRaceStats();
                int score = stats.Score;
                if (!(static_cast<float>(rider->FinishTime) <= 0.0f)) {
                    usprintf(ViewPopText[i], "%d", score);
                    tRaceRoster* roster = gGameData.getRoster();
                    if (roster->NumPlayers < 2 && gGameData.MedalPoints) {
                        score = getShowoffMedal(score, gGameData.MedalPoints);
                        if (score != kMedalNone) {
                            ShowsLines[i] = kTrue;
                            addPopLine(&kMedalPopLines[score], i);
                            addPopLines(kPlacePopLines[score], i);
                            addPopLines(kPlaceWordPopLines, i);
                        }
                    } else if (roster->NumPlayers >= 2) { // ONLINE: more than the game's two go by their place
                        ShowsLines[i] = kTrue;
                        addPlace(rider->RaceRanking, i);
                    }
                }
                break;
            }
            case kGameModePracticeTimedRace: // ONLINE: ridden alone, so there is no place
                if (gApplication.getGame()->getView(i)->Boarder->FinishTime > 0) {
                    formatTime(gApplication.getGame()->getView(i)->Boarder->FinishTime, ViewPopText[i]);
                }
                break;
            case kGameModePracticeRace:
            case kGameModeDemo: {
                cBoarder* rider = gApplication.getGame()->getView(i)->Boarder;
                if (rider->FinishTime == 0) { // ONLINE: whoever ran out of time has no place, and is told so
                    break;
                }
                ShowsLines[i] = kTrue;
                addPlace(rider->RaceRanking, i);
                formatTime(rider->estimateFinishTime(), ViewPopText[i]);
                break;
            }
            }
        }
    }
}

// A view's message, not over the pause menu or the replay: its pictures if it has any, otherwise whether the rider
// finished.
void cPopFinishOverlay::renderBack()
{
    if (gApplication.getGame()->OverlayMan->isGamePaused()) {
        return;
    }
    int view = gApplication.getGame()->CurrentView;
    if (Delay[view] > 0) {
        return;
    }
    gGraphicsMan.SetPixelTest(GM_DEPTHTEST_GREATER, GM_ALPHATEST_GREATER, 0.0f);
    gGraphicsMan.SetBlendMode(GM_BLEND_ALPHA);
    gGraphicsMan.SetDrawLayer(0xD);
    if (ShowsLines[view]) {
        gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
        drawPopLines(this, PopLines[view], PICTURE_CENTRED, X, Y);
    } else {
        gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
        cGame* game = gApplication.getGame();
        cBoarder* rider = game->getCurrentView()->Boarder;
        if (rider->FinishTime <= 0) {
            drawPicture(this, PICTURE_NOT_FINISHED, X, Y, PICTURE_CENTRED, ScaleX, ScaleY);
        } else {
            drawPicture(this, PICTURE_FINISHED, X, Y, PICTURE_CENTRED, ScaleX, ScaleY);
        }
    }
}

// The text above a view's message.
void cPopFinishOverlay::renderFront()
{
    int view = gApplication.getGame()->CurrentView;
    if (Delay[view] <= 0) {
        unsigned short* text = ViewPopText[view];
        if (text[0]) {
            float y = Y + ScaleY * -40.0f;
            cFont* font = gApplication.getGame()->TitleFont;
            int width = font->textExtent(text, 0, ScaleY);
            gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 0.0f);
            font->textShadowed(ScaleY, X - width / 2, y, text);
        }
    }
    ASSERT(this); // inferred: it keeps the call above from becoming a jump
}

// ONLINE: a place and its word, of any number, as more ride than the game's six.
void cPopFinishOverlay::addPlace(int ranking, int view)
{
    if (ranking < 6) {
        addPopLines(kPlacePopLines[ranking < 0 ? 0 : ranking], view);
    } else {
        int place = ranking + 1;
        if (place >= 10) {
            const tPopLine tens = { tPopLineType(PICTURE_DIGIT_0 + place / 10 % 10), 0.0f, 1.0f, 1.0f };
            addPopLine(&tens, view);
        }
        const tPopLine ones = { tPopLineType(PICTURE_DIGIT_0 + place % 10), 0.0f, 1.0f, 1.0f };
        addPopLine(&ones, view);
        int end = place % 10 == 1 && place != 11 ? PICTURE_ST : place % 10 == 2 && place != 12 ? PICTURE_ND
            : place % 10 == 3 && place != 13 ? PICTURE_RD : PICTURE_TH;
        const tPopLine suffix = { tPopLineType(end), 0.0f, 1.0f, 1.0f };
        addPopLine(&suffix, view);
    }
    addPopLines(kPlaceWordPopLines, view);
}
} // namespace ssx::online::ssx1::hud
