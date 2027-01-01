// Copied from SSX Tricky's decomp (ui/overlayman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "hudoverlay.h"
#include "overlays.h"

namespace ssx::online::tricky::hud {
// Writes a time in hundredths of a second as text: "did not finish" for kDidNotFinishTime, "n/a" for a negative one.
void formatRaceTime(int time, unsigned short* out)
{
    if (time == kDidNotFinishTime) {
        formatText(out, appText(kOvDidNotFinish));
    } else if (time < 0) {
        formatText(out,
            appText(kOvNotApplicable));
    } else if (time > kLongestShownTime) {
        widenText(out, "59:59.99");
    } else {
        int seconds = time / 100;
        time %= 100;
        int minutes = seconds / 60;
        seconds -= minutes * 60;
        usprintf(out, "%d:%02d.%02d", minutes, seconds, time);
    }
}

// Descriptive name: writes a time in hundredths of a second as text, with a minus sign for a negative one.
void formatSignedTime(int time, unsigned short* out)
{
    if (time > kLongestShownTime) {
        widenText(out, "59:59.99");
    } else if (time >= 0) {
        int seconds = time / 100;
        time %= 100;
        int minutes = seconds / 60;
        seconds -= minutes * 60;
        usprintf(out, "%d:%02d.%02d", minutes, seconds, time);
    } else {
        time = -time;
        int seconds = time / 100;
        time %= 100;
        int minutes = seconds / 60;
        seconds -= minutes * 60;
        usprintf(out, "-%d:%02d.%02d", minutes, seconds, time);
    }
}

// Draws a text in lines of at most width, broken at the spaces and centred on x (tWrappedTextFlags).
void drawWrappedText(const char* text, float x, float y, float width, float scale, const tARGB& colour, int flags)
{
    cFont* font = cAppMan::TheAppMan->MenuFont;
    gShapeRenderer.setColour(colour);
    float textWidth = font->textExtent(text, 0, scale);
    if (textWidth <= width) {
        if (flags & WRAPPED_CENTRE_SHORT) {
            x -= textWidth * 0.5f;
        }
        font->textShadowed(scale, x, y, text);
        return;
    }
    char* ends[kTextSize]; // ONLINE: 12 in the game
    char buffer[kTextSize]; // ONLINE: 112 in the game
    strcpy(buffer, text);
    char* current = buffer;
    char* line = buffer;
    char* space = buffer;
    char** end = ends;
    float height = 0.0f;
    float lineHeight = font->MaxCharHeight * scale + 4.0f;
    // Find the space each line ends at: the last one before the line gets too wide.
    while (true) {
        if (*current == ' ' || *current == 0) {
            int lineWidth;
            if (*current == 0) {
                lineWidth = font->textExtent(line, 0, scale);
            } else {
                *current = 0;
                lineWidth = font->textExtent(line, 0, scale);
                *current = ' ';
            }
            if (lineWidth > width) {
                height += lineHeight;
                *end = space;
                line = space + 1;
                end++;
            }
            if (*current == 0) {
                *end = current;
                if (flags & WRAPPED_UP_TO_Y) {
                    y -= height;
                }
                break;
            }
            space = current;
        }
        current++;
    }
    // Draw the lines, with the text cut at each end for as long.
    line = buffer;
    end = ends;
    while (true) {
        **end = 0;
        float lineWidth = font->textExtent(line, 0, scale);
        font->textShadowed(scale, x - lineWidth * 0.5f, y, line);
        if (*end == current) {
            break;
        }
        **end = ' ';
        y += lineHeight;
        line = *end + 1;
        end++;
    }
}

// Descriptive name: a flag of drawNumber besides ePictureFlags.
enum { NUMBER_FALLING_DIGITS = 0x80 };

// Draws a number and returns its width. The flags place it like a picture (ePictureFlags). With NUMBER_FALLING_DIGITS
// the digits are drawn one by one in cells of the same width, each falling from its own height (drop 0: in place).
float drawNumber(cScreenOverlay* overlay, int value, int flags, float x, float y, float scale, float drop)
{
    float width = 0.0f;
    float height = 0.0f;
    float digitWidth = 0.0f;
    int count = 0;
    int digits[12];
    tRect extent;
    char text[kTextSize];
    char number[16];
    extent.W = 0;
    extent.H = 0;
    // The size of the number. Digits that fall are kept one by one, the last first, all as wide as the widest.
    if (flags & NUMBER_FALLING_DIGITS) {
        do {
            int digit = value % 10;
            value /= 10;
            sprintf(text, "%d", digit);
            overlay->TitleFont->textExtent(text, &extent, scale);
            if (digitWidth < extent.W) {
                digitWidth = extent.W;
            }
            if (height < extent.H) {
                height = extent.H;
            }
            digits[count] = digit;
            count++;
        } while (value > 0);
        width = count * digitWidth;
    } else {
        sprintf(number, "%d", value);
        overlay->TitleFont->textExtent(number, &extent, scale);
        width = extent.W;
        height = extent.H;
    }
    // Where it stands to x and y.
    if (flags & PICTURE_CENTRED) {
        if (flags & PICTURE_CENTRED_X) {
            x -= width * 0.5f;
        }
        if (flags & PICTURE_CENTRED_Y) {
            y -= height * 0.5f;
        }
    } else {
        if (flags & PICTURE_FROM_RIGHT) {
            x -= width;
        }
        if (flags & PICTURE_FROM_BOTTOM) {
            y -= height;
        }
    }
    if (flags & NUMBER_FALLING_DIGITS) {
        for (int i = 0; i < count; i++) {
            int digit = digits[count - i - 1];
            // How far it falls depends on the digit and its place.
            float distance = (i ^ digit) + 2.0f;
            if (distance > 4.0f) {
                distance *= 0.5f;
            }
            float top = y + distance * 200.0f * drop;
            sprintf(text, "%d", digit);
            float textWidth = overlay->TitleFont->textExtent(text, 0, scale);
            overlay->TitleFont->textShadowed(scale, x + (digitWidth - textWidth) * 0.5f, top, text);
            x += digitWidth;
        }
    } else {
        sprintf(text, "%d", value);
        overlay->TitleFont->textShadowed(scale, x, y, text);
    }
    return width;
}

cBackdropOverlay::cBackdropOverlay()
{
    MessageLines[0] = 0;
    PanelFlags = MOVE_NONE;
    PanelX = 0.0f;
    PanelStepX = 0.0f;
    PanelStepChangeX = 0.0f;
    PanelY = 0.0f;
    PanelStepY = 0.0f;
    PanelAlpha = 0.65f;
    PanelAlphaStep = 0.0f;
    PanelFullAlpha = 0.65f;
    TextX = 0.0f;
    TextStepX = 0.0f;
    TextStepChangeX = 0.0f;
    TextAlpha = 1.0f;
    TextAlphaStep = 0.0f;
    PanelDelay = 0.0f;
    TextFlags = MOVE_NONE;
    TitleX = 0.0f;
    TitleStepX = 0.0f;
    TitleY = 0.0f;
    TitleStepY = 0.0f;
    TitleFlags = TITLE_MOVE_NONE;
}

// Starts the ways in that are asked for. The number is the full alpha with MOVE_FADE and the delay with MOVE_GROW.
void cBackdropOverlay::startPanelMove(int moves, float alphaOrDelay)
{
    PanelFlags = PanelFlags | moves;
    if (PanelFlags & MOVE_FADE) {
        PanelAlpha = 0.0f;
        PanelAlphaStep = 0.034f;
        PanelFullAlpha = alphaOrDelay;
    }
    if (PanelFlags & MOVE_FROM_LEFT) {
        PanelX = -640.0f;
        PanelStepX = 90.0f;
        PanelStepChangeX = -5.0f;
        PanelLastStepX = 10.0f;
    } else if (PanelFlags & MOVE_FROM_RIGHT) {
        PanelX = 640.0f;
        PanelStepX = -90.0f;
        PanelStepChangeX = 5.0f;
        PanelLastStepX = -10.0f;
    }
    if (PanelFlags & MOVE_FROM_TOP) {
        PanelY = -480.0f;
        PanelStepY = 20.0f;
    } else if (PanelFlags & MOVE_FROM_BOTTOM) {
        PanelY = 480.0f;
        PanelStepY = -20.0f;
    }
    if (PanelFlags & MOVE_GROW) {
        PanelHeight = 60.0f;
        PanelHeightStep = 13.0f;
        PanelFullHeight = 500.0f;
        PanelDelay = alphaOrDelay;
    }
}

void cBackdropOverlay::startTextMove(int moves, float delay)
{
    TextDelay = delay;
    TextFlags = TextFlags | moves;
    if (TextFlags & MOVE_FADE) {
        TextAlpha = 0.0f;
        TextAlphaStep = 0.034f;
    }
    int flags = TextFlags;
    if (flags & MOVE_FROM_LEFT) {
        TextX = -640.0f;
        TextStepX = 10.0f;
        TextStepChangeX = 0.0f;
    } else if (flags & MOVE_FROM_RIGHT) {
        TextX = 640.0f;
        TextStepX = -90.0f;
        TextStepChangeX = 5.0f;
    }
}

void cBackdropOverlay::updateOverlay()
{
    if (PanelFlags != MOVE_NONE) {
        updatePanelMove();
    }
    if (TextFlags != MOVE_NONE) {
        updateTextMove();
    }
    if (TitleFlags != TITLE_MOVE_NONE) {
        updateTitleMove();
    }
}

void cBackdropOverlay::updatePanelMove()
{
    if (PanelFlags & MOVE_FADE) {
        PanelAlpha += PanelAlphaStep;
        if (PanelAlpha < 0.0f) {
            PanelAlpha = 0.0f;
            PanelAlphaStep = 0.0f;
        }
        if (PanelAlpha > PanelFullAlpha) {
            PanelAlpha = PanelFullAlpha;
            PanelAlphaStep = 0.0f;
        }
    }
    // From the sides the panel slows down as it comes in.
    PanelX += PanelStepX;
    PanelStepX += PanelStepChangeX;
    if (PanelFlags & MOVE_FROM_LEFT) {
        if (PanelX > 0.0f) {
            PanelX = 0.0f;
            PanelStepX = 0.0f;
            PanelStepChangeX = 0.0f;
        }
        if (PanelStepX < PanelLastStepX) {
            PanelStepX = PanelLastStepX;
        }
    } else if (PanelFlags & MOVE_FROM_RIGHT) {
        if (PanelX < 0.0f) {
            PanelX = 0.0f;
            PanelStepX = 0.0f;
            PanelStepChangeX = 0.0f;
        }
        if (PanelStepX > PanelLastStepX) {
            PanelStepX = PanelLastStepX;
        }
    }
    if (PanelFlags & MOVE_FROM_TOP) {
        PanelY += PanelStepY;
        if (PanelY > 0.0f) {
            PanelY = 0.0f;
            PanelStepY = 0.0f;
        }
    } else if (PanelFlags & MOVE_FROM_BOTTOM) {
        PanelY += PanelStepY;
        if (PanelY < 0.0f) {
            PanelY = 0.0f;
            PanelStepY = 0.0f;
        }
    }
    // It grows only after its delay.
    if (PanelDelay > 0.0f) {
        PanelDelay -= 1.0f;
        return;
    }
    if (PanelFlags & MOVE_GROW) {
        PanelHeight += PanelHeightStep;
        if (PanelHeight > PanelFullHeight) {
            PanelHeight = PanelFullHeight;
        }
    }
}

void cBackdropOverlay::updateTextMove()
{
    if (TextDelay > 0.0f) {
        TextAlpha = 0.0f;
        TextDelay -= 1.0f;
    } else {
        int flags = TextFlags;
        if (flags & MOVE_FADE) {
            TextAlpha += TextAlphaStep;
            if (TextAlpha < 0.0f) {
                TextAlpha = 0.0f;
                TextAlphaStep = 0.0f;
            }
            if (TextAlpha > 1.0f) {
                TextAlpha = 1.0f;
                TextAlphaStep = 0.0f;
            }
        }
        // It slides in until it is at its place.
        TextX += TextStepX;
        TextStepX += TextStepChangeX;
        if ((flags & MOVE_FROM_LEFT) && TextX > 0.0f) {
            TextX = 0.0f;
            TextStepX = 0.0f;
            TextStepChangeX = 0.0f;
        } else if ((flags & MOVE_FROM_RIGHT) && TextX < 0.0f) {
            TextX = 0.0f;
            TextStepX = 0.0f;
            TextStepChangeX = 0.0f;
        }
    }
    // Both fonts draw everything moved by it.
    MenuFont->ShiftX = TextX;
    TitleFont->ShiftX = TextX;
}

void cBackdropOverlay::updateTitleMove()
{
    int flags = TitleFlags;
    if (flags & TITLE_MOVE_FROM_LEFT) {
        TitleX += TitleStepX;
        if (TitleX > 0.0f) {
            TitleX = 0.0f;
            TitleStepX = 0.0f;
        }
    }
    if (flags & TITLE_MOVE_FROM_TOP) {
        TitleY += TitleStepY;
        if (TitleY > 0.0f) {
            TitleY = 0.0f;
            TitleStepY = 0.0f;
        }
    }
}

// Draws a percentage bar for a change from one value to another, with the new value and a word for it.
void cBackdropOverlay::drawChangeBar(float x, float y, float from, float to, float time, bool isTight)
{
    float difference = to - from;
    tARGB base(1.0f, 0.0f, 0.0f, 0.8f);
    tARGB more(1.0f, 0.7f, 0.1f, 0.1f);
    tARGB less(1.0f, 0.1f, 0.7f, 0.1f);
    int layer = cAppMan::TheAppMan->GraphicsMan->GetDrawLayer();
    cAppMan::TheAppMan->GraphicsMan->SetTexture(-1, 0);
    gShapeRenderer.setColour(COLOUR_BLACK);
    cAppMan::TheAppMan->GraphicsMan->SetDrawLayer(RESULTS_LAYER_CHANGE_BAR_BACK);
    gShapeRenderer.drawRect(x, y, 70.0f, 13.0f);
    gShapeRenderer.setColour(base);
    // The part both values have, then the difference: red for more, green for less.
    float width;
    if (difference >= 0.0f) {
        width = from * 70.0f / 100.0f;
    } else {
        width = to * 70.0f / 100.0f;
    }
    cAppMan::TheAppMan->GraphicsMan->SetDrawLayer(RESULTS_LAYER_CHANGE_BAR);
    gShapeRenderer.drawRect(x, y, width, 13.0f);
    if (difference >= 0.0f) {
        gShapeRenderer.setColour(more);
    } else {
        gShapeRenderer.setColour(less);
    }
    gShapeRenderer.drawRect(x + width, y, difference * 70.0f / 100.0f, 13.0f);
    {
        gShapeRenderer.setColour(COLOUR_WHITE);
        char text[kTextSize];
        if (difference > 0.0f) {
            sprintf(text, "+%2.f", difference);
        } else if (difference < 0.0f) {
            sprintf(text, "-%2.f", difference);
        } else {
            text[0] = 0;
        }
        strcat(text, " =");
        MenuFont->textRight(0.65f, x + 70.0f + 80.0f, y, text);
    }
    gShapeRenderer.setColour(COLOUR_WHITE);
    char text[kTextSize];
    sprintf(text, "%2.f", to);
    strcat(text, "%"); // ONLINE: "%%", as the game formats what it draws
    MenuFont->textShadowed(0.65f, x + 70.0f + 85.0f, y, text);
    // The word for the new value.
    if (isTight) {
    } else if (to <= 20.0f) {
        gShapeRenderer.setColour(tARGB(1.0f, 0.1f, 1.0f, 0.1f));
        MenuFont->textCentred(0.65f, x + 35.0f, y - 13.0f, appText(kAggression_Level2_c));
    } else if (to <= 60.0f) {
        gShapeRenderer.setColour(COLOUR_WHITE);
        MenuFont->textCentred(0.65f, x + 35.0f, y - 13.0f, appText(kOvAggressionNeutral));
    } else if (to <= 80.0f) {
        gShapeRenderer.setColour(tARGB(1.0f, 1.0f, 0.471f, 0.039f));
        MenuFont->textCentred(0.65f, x + 35.0f, y - 13.0f, appText(kOvAggressionNeutral));
    } else {
        gShapeRenderer.setColour(tARGB(1.0f, 0.9f, 0.1f, 0.1f));
        MenuFont->textCentred(0.65f, x + 35.0f, y - 13.0f, appText(kAggression_Level4_c));
    }
    {
        // An arrow to the side it changes to.
        if (difference < 0.0f) {
            gShapeRenderer.setColour(COLOUR_GREEN);
            drawPicture(PICTURE_ARROW_LEFT, x - 20.0f - time, y, 0, 0.6f, 0.6f);
        } else if (difference > 0.0f) {
            gShapeRenderer.setColour(COLOUR_RED);
            drawPicture(PICTURE_ARROW_RIGHT, x + 70.0f + 6.0f + time, y, 0, 0.6f, 0.6f);
        }
    }
    cAppMan::TheAppMan->GraphicsMan->SetDrawLayer(layer);
}

void cBackdropOverlay::drawBackdrop(float height, int layer)
{
    if (PanelFlags & MOVE_GROW) {
        PanelFullHeight = height;
    } else {
        PanelHeight = height;
    }
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    gShapeRenderer.Depth = 0.15f;
    graphics->SetDepthMask(1);
    graphics->SetPixelTest(GM_DEPTHTEST_ALWAYS, GM_ALPHATEST_GREATER, 0.08f);
    graphics->SetBlendMode(GM_BLEND_ALPHA);
    graphics->SetTextureClamp(GM_CLAMP_EDGE, 0);
    // A corner's picture is half as wide as the panel, so that the four meet in the middle.
    float width = getOverlayPicture(PICTURE_PANEL_CORNER)->Width;
    float corner = getOverlayPicture(PICTURE_PANEL_CORNER)->Height;
    float scale = 340.0f / width;
    float scaledWidth = scale * width;
    float half = PanelHeight * 0.5f;
    float left = PanelX - 20.0f;
    float middle = PanelX + 320.0f;
    float top = 240.0f - half;
    float bottom = half + 240.0f - corner;
    float edgeY = corner * 0.21f;
    float insetY = corner * 0.26f;
    float edgeX = scaledWidth * 0.455f;
    gShapeRenderer.setColour(tARGB(PanelAlpha, 0.1f, 0.1f, 0.1f));
    gShapeRenderer.Colour.A = PanelAlpha;
    graphics->SetDrawLayer(layer);
    // The dark filling: the middle, and a narrower strip above and below it, between the round corners.
    cAppMan::TheAppMan->GraphicsMan->SetTexture(-1, 0);
    gShapeRenderer.drawRect(left, PanelY + top + corner - edgeY, 680.0f,
        PanelHeight - corner - corner + edgeY + edgeY);
    float innerX = left + edgeX;
    float innerWidth = (scaledWidth - edgeX) * 2.0f;
    float innerHeight = corner - edgeY - insetY;
    gShapeRenderer.drawRect(innerX, PanelY + top + insetY, innerWidth, innerHeight);
    gShapeRenderer.drawRect(innerX, PanelY + bottom + edgeY, innerWidth, innerHeight);
    // The four corners above it, all from one picture.
    gShapeRenderer.setColour(COLOUR_WHITE);
    graphics->SetDrawLayer(layer + 1);
    drawPicture(PICTURE_PANEL_CORNER, left, PanelY + top, PICTURE_UPSIDE_DOWN, scale, 1.0f);
    drawPicture(PICTURE_PANEL_CORNER, middle, PanelY + top, PICTURE_MIRRORED | PICTURE_UPSIDE_DOWN, scale, 1.0f);
    drawPicture(PICTURE_PANEL_CORNER, left, PanelY + bottom, 0, scale, 1.0f);
    drawPicture(PICTURE_PANEL_CORNER, middle, PanelY + bottom, PICTURE_MIRRORED, scale, 1.0f);
}

// Opens the dialogue and measures it.
void cBackdropOverlay::setMessage(const unsigned short* line0, const unsigned short* line1,
                                  const unsigned short* prompt0, const unsigned short* prompt1,
                                  const unsigned short* prompt2)
{
    MessageLines[0] = line0;
    MessageLines[1] = line1;
    AcceptPrompt = prompt0;
    CancelPrompt = prompt2;
    RefusePrompt = prompt1;
    int width0 = line0 != 0 ? MenuFont->textExtent(line0, 0, 1.0f) : 0;
    int width1 = line1 != 0 ? MenuFont->textExtent(line1, 0, 1.0f) : 0;
    int prompts = prompt0 != 0 ? MenuFont->textExtent(prompt0, 0, 1.0f) + 40 : 0;
    prompts += prompt1 != 0 ? MenuFont->textExtent(prompt1, 0, 1.0f) + 40 : 0;
    int total = prompts + (prompt2 != 0 ? MenuFont->textExtent(prompt2, 0, 1.0f) + 40 : 0);
    int width = width1 < width0 ? width0 : width1;
    if (total >= width) {
        width = total;
    }
    MessageWidth = width + 0.0f + 0.0f;
    MessageHeight = 70.0f;
    if (line0 != 0) {
        MessageHeight = 100.0f;
    }
    if (line1 != 0) {
        MessageHeight += 30.0f;
    }
    PromptsLeft = (MessageWidth - total) * 0.5f;
}

void cBackdropOverlay::drawPromptMessage()
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetBlendMode(GM_BLEND_ALPHA);
    graphics->SetTextureClamp(GM_CLAMP_EDGE, 0);
    int layer = graphics->GetDrawLayer();
    graphics->SetDrawLayer(0x12); // nothing is drawn in it: drawBackdrop sets its own
    float left = 320.0f - MessageWidth * 0.5f;
    float top = 240.0f - MessageHeight * 0.5f;
    drawBackdrop(165.0f, PROMPT_LAYER_PANEL);
    graphics->SetDrawLayer(DRAW_LAYER_TOP);
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    // The message's lines.
    float y = top + 20.0f;
    for (int i = 0; i < 2; i++) {
        if (!MessageLines[i]) {
            break;
        }
        float width = MenuFont->textExtent(MessageLines[i], 0, 1.0f);
        MenuFont->textShadowed(1.0f, left + (MessageWidth - width) * 0.5f, y, MessageLines[i]);
        y += 30.0f;
    }
    // The answers side by side, each behind its button.
    float x = left + PromptsLeft;
    if (AcceptPrompt) {
        drawPicture(PICTURE_X, x, y, 0, 1.0f, 1.0f);
        x += 23.0f;
        MenuFont->textShadowed(1.0f, x, y + 2.0f, AcceptPrompt);
        x += MenuFont->textExtent(AcceptPrompt, 0, 1.0f) + 40.0f - 23.0f;
    }
    if (RefusePrompt) {
        drawPicture(PICTURE_CIRCLE, x, y, 0, 1.0f, 1.0f);
        x += 23.0f;
        MenuFont->textShadowed(1.0f, x, y + 2.0f, RefusePrompt);
        x += MenuFont->textExtent(RefusePrompt, 0, 1.0f) + 40.0f - 23.0f;
    }
    if (CancelPrompt) {
        drawPicture(PICTURE_TRIANGLE, x, y, 0, 1.0f, 1.0f);
        MenuFont->textShadowed(1.0f, x + 23.0f, y + 2.0f, CancelPrompt);
        MenuFont->textExtent(CancelPrompt, 0, 1.0f);
    }
    graphics->SetDrawLayer(layer);
}

void cBackdropOverlay::drawMenu(float x, float y, int align, const unsigned short* title, float scale,
                                const unsigned short** texts, int count, int selected, int picture, int unused,
                                int animate, bool* enabled)
{
    float left = x;
    float top = y;
    // The selected text grows and shrinks a little with each frame.
    if (animate && selected >= 0 && selected < count && enabled[selected]) {
        if (SelectedTextScale > 1.1f || SelectedTextScale < 0.99f) {
            SelectedTextScaleStep = -SelectedTextScaleStep;
        }
        SelectedTextScale += SelectedTextScaleStep;
    }
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetBlendMode(GM_BLEND_ALPHA);
    graphics->SetTextureClamp(GM_CLAMP_EDGE, 0);
    float lineHeight = MenuFont->MaxCharHeight * scale + 4.0f;
    // Where the menu stands to x and y.
    if (align & (MENU_UP_TO_Y | MENU_CENTRED_Y)) {
        float total = count * lineHeight;
        if (title) {
            total += lineHeight * 1.2f + 9.0f;
        }
        if (align & MENU_UP_TO_Y) {
            top = y - total;
        } else {
            top = y - total * 0.5f;
        }
    }
    float width = 0.0f;
    if (title || (align & (MENU_UP_TO_X | MENU_CENTRED_X))) {
        for (int i = 0; i < count; i++) {
            float textWidth = MenuFont->textExtent(texts[i], 0, scale);
            if (width < textWidth) {
                width = textWidth;
            }
        }
        if (align & MENU_UP_TO_X) {
            left = x - width;
        } else if (align & MENU_CENTRED_X) {
            left = x - width * 0.5f;
        }
    }
    // The title above the lines, the button's picture beside the selected one.
    if (title) {
        float titleX = left + width * 0.5f;
        titleX -= MenuFont->textExtent(title, 0, 1.2f) * 0.5f;
        gShapeRenderer.setColour(COLOUR_WHITE);
        gShapeRenderer.scaleAlpha(TextAlpha);
        MenuFont->textShadowed(1.2f, titleX, top, title);
        top += MenuFont->MaxCharHeight * 1.2f + 9.0f;
    }
    if (picture >= 0) {
        gShapeRenderer.setColour(COLOUR_WHITE);
        gShapeRenderer.scaleAlpha(TextAlpha);
        float pictureY;
        if (selected >= 0) {
            pictureY = top + lineHeight * selected + MenuFont->MaxCharHeight * scale * 0.5f;
        } else {
            pictureY = top + MenuFont->MaxCharHeight * scale * 0.5f;
        }
        drawPictureScaled(getOverlayPicture(picture), left + -16.0f, pictureY, PICTURE_CENTRED, 0.9f, 0.9f);
    }
    // The lines: the selected one yellow, those that can't be chosen grey.
    for (int i = 0; i < count; i++) {
        if (i == selected) {
            gShapeRenderer.setColour(COLOUR_YELLOW);
            float height = MenuFont->MaxCharHeight * scale;
            float offset = (height * SelectedTextScale - height) * 0.5f;
            if (!enabled[i]) {
                gShapeRenderer.setColour(tARGB(1.0f, 0.4f, 0.4f, 0.4f));
            }
            gShapeRenderer.scaleAlpha(TextAlpha);
            MenuFont->textShadowed(scale * SelectedTextScale, left, top - offset, texts[i]);
        } else {
            gShapeRenderer.setColour(COLOUR_WHITE);
            if (!enabled[i]) {
                gShapeRenderer.setColour(tARGB(1.0f, 0.4f, 0.4f, 0.4f));
            }
            gShapeRenderer.scaleAlpha(TextAlpha);
            MenuFont->textShadowed(scale, left, top, texts[i]);
        }
        top += lineHeight;
    }
}

// Closes the message when one of its prompts is chosen.
int cBackdropOverlay::getMessageAnswer(int pad)
{
    int buttons = getPressed(-1);
    if (RefusePrompt != 0 && (buttons & PAD_CIRCLE)) {
        playBackSound();
        MessageLines[0] = 0;
        return ANSWER_REFUSE;
    }
    if (CancelPrompt != 0 && (buttons & (PAD_TRIANGLE | PAD_SELECT))) {
        playBackSound();
        MessageLines[0] = 0;
        return ANSWER_CANCEL;
    }
    if (AcceptPrompt != 0 && (buttons & PAD_X)) {
        playConfirmSound();
        MessageLines[0] = 0;
        return ANSWER_ACCEPT;
    }
    return ANSWER_NONE;
}

void cCountdownOverlay::onShow(int view)
{
    GoFrames = 90;
    float time = cAppMan::TheAppMan->Game->AI->EventTimer * (1.0f / 60.0f);
    int count = -static_cast<int>(time);
    Number = count + 1;
    Progress = 1.0f - time - count;
}

void cCountdownOverlay::updateOverlay()
{
    if (cAppMan::TheAppMan->Game->OverlayMan->isGamePaused()) {
        return;
    }
    cAI* ai = cAppMan::TheAppMan->Game->AI;
    if (ai->CurrentAIState == AIS_Countdown) {
        float time = ai->EventTimer * (1.0f / 60.0f);
        int count = -static_cast<int>(time);
        Number = count + 1;
        Progress = 1.0f - time - count;
    } else {
        GoFrames--;
        if (GoFrames < 0) {
            GoFrames = -1; // ONLINE: nothing shows it any more
        } else {
            Number = 0;
            Progress = 1.0f - GoFrames / 90.0f;
        }
    }
}

void cCountdownOverlay::renderBack()
{
    if (cAppMan::TheAppMan->Game->OverlayMan->isGamePaused()) {
        return;
    }
    if (getHUDDetail(cAppMan::TheAppMan->Game) == HUD_DETAIL_LOW) {
        return;
    }
    cAppMan::TheAppMan->GraphicsMan->SetDrawLayer(DRAW_LAYER_TOP);
    if (Number == 0) {
        float alpha = 1.0f;
        if (Progress > 0.5f) {
            alpha = 2.0f - (Progress + Progress);
        }
        gShapeRenderer.setColour(alpha, 0.2f, 1.0f, 0.2f);
        float y = 215.0f - (Progress - 1.0f) * 13.0f;
        float scale = Progress * 3.5f;
        TitleFont->textCentred(scale, 320.0f, y, appText(kGO));
    } else {
        gShapeRenderer.setColour(1.0f, 0.2f, 1.0f, 0.2f);
        drawNumber(this, Number, PICTURE_CENTRED, 320.0f, 215.0f, Progress, 0.0f);
    }
}

void cPopFinishOverlay::onShow(int view)
{
    if (view < 0) {
        view = 0;
    }
    Entries[view].Delay = 8;
    Entries[view].IsWaiting = true;
    Entries[view].Alpha = 0.0f;
}

void cPopFinishOverlay::updateOverlay()
{
    if (cAppMan::TheAppMan->Game->OverlayMan->isGamePaused()) {
        return;
    }
    for (int i = 0; i < 1; i++) {
        if (Entries[i].IsWaiting) {
            // When the wait is over, fill in what this view shows.
            Entries[i].Delay--;
            if (Entries[i].Delay == 0) {
                Entries[i].IsWaiting = false;
                Entries[i].ShowsPlace = false;
                Entries[i].ShowsTime = false;
                Entries[i].ResultText[0] = 0;
                switch (gGameData.Roster.Mode) {
                case kGameModePracticeShowoff: {
                    cBoarder* boarder = cAppMan::TheAppMan->Game->getView(i)->Boarder;
                    // One player alone gets a medal for the points. The place in the text is that of the medal.
                    int score = boarder->RiderMetrix.Totals.TotalPoints;
                    if (!(static_cast<float>(boarder->FinishTime) <= 0.0f)) {
                        usprintf(Entries[i].ResultText, "%d", score);
                        const tHUDRoster* roster = gGameData.getRoster();
                        if (roster->Count < 2 && gGameData.MedalPoints) { // ONLINE: only courses of the game have medals
                            switch (getShowoffMedal(score, gGameData.MedalPoints)) {
                            case kMedalGold:
                                Entries[i].Place = 1;
                                Entries[i].MedalPicture = PICTURE_MEDAL_GOLD;
                                Entries[i].ShowsPlace = true;
                                break;
                            case kMedalSilver:
                                Entries[i].Place = 2;
                                Entries[i].MedalPicture = PICTURE_MEDAL_SILVER;
                                Entries[i].ShowsPlace = true;
                                break;
                            case kMedalBronze:
                                Entries[i].Place = 3;
                                Entries[i].MedalPicture = PICTURE_MEDAL_BRONZE;
                                Entries[i].ShowsPlace = true;
                                break;
                            default:
                                Entries[i].Place = 0;
                                Entries[i].MedalPicture = -1;
                                break;
                            }
                        }
                    }
                    break;
                }
                case kGameModePracticeTimedRace: {
                    int time = cAppMan::TheAppMan->Game->getView(i)->Boarder->FinishTime;
                    Entries[i].MedalPicture = -1;
                    Entries[i].ShowsTime = time > 0 && gGameData.Roster.TimeToBeat > 0; // ONLINE: there may be no time yet
                    if (time > 0 && !Entries[i].ShowsTime) {
                        formatRaceTime(time, Entries[i].ResultText);
                    }
                    break;
                }
                default: {
                    cBoarder* boarder = cAppMan::TheAppMan->Game->getView(i)->Boarder;
                    if (boarder->FinishTime == 0) { // ONLINE: whoever ran out of time has no place, and is told so
                        break;
                    }
                    Entries[i].ShowsPlace = true;
                    int place = boarder->RaceRanking;
                    int medal = getRaceMedal(place);
                    Entries[i].Place = place + 1;
                    switch (medal) {
                    case kMedalGold:
                        Entries[i].MedalPicture = PICTURE_MEDAL_GOLD;
                        break;
                    case kMedalSilver:
                        Entries[i].MedalPicture = PICTURE_MEDAL_SILVER;
                        break;
                    case kMedalBronze:
                        Entries[i].MedalPicture = PICTURE_MEDAL_BRONZE;
                        break;
                    default:
                        Entries[i].MedalPicture = -1;
                        break;
                    }
                    formatRaceTime(boarder->estimateFinishTime(), Entries[i].ResultText);
                    break;
                }
                }
            }
        }
    }
}

void cPopFinishOverlay::renderBack()
{
    if (cAppMan::TheAppMan->Game->OverlayMan->isGamePaused()) {
        return;
    }
    int view = cAppMan::TheAppMan->Game->CurrentView;
    if (Entries[view].Delay > 0) {
        return;
    }
    Entries[view].Alpha += 0.05f;
    if (Entries[view].Alpha > 1.0f) {
        Entries[view].Alpha = 1.0f;
    }
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetPixelTest(GM_DEPTHTEST_GREATER, GM_ALPHATEST_GREATER, 0.0f);
    graphics->SetBlendMode(GM_BLEND_ALPHA);
    graphics->SetDrawLayer(FINISH_LAYER_MEDAL);
    if (Entries[view].ShowsPlace) {
        gShapeRenderer.setColour(COLOUR_WHITE);
        gShapeRenderer.scaleAlpha(Entries[view].Alpha);
        if (Entries[view].MedalPicture != -1) {
            float y = 217.0f;
            if (gGameData.Options.Settings.Language == kLanguageFrench) {
                y = 211.0f;
            }
            drawPicture(Entries[view].MedalPicture, 72.0f, y, 0, 1.3f, 1.3f);
        }
    }
}

void cPopFinishOverlay::renderFront()
{
    int view = cAppMan::TheAppMan->Game->CurrentView;
    if (Entries[view].Delay > 0) {
        return;
    }
    // A timed race: the time, and how far it is from the one to beat.
    if (gGameData.Roster.Mode == kGameModePracticeTimedRace && Entries[view].ShowsTime) {
        gShapeRenderer.setColour(COLOUR_YELLOW);
        gShapeRenderer.scaleAlpha(Entries[view].Alpha);
        TitleFont->textCentred(2.1f, 320.0f, 158.0f, appText(kOvFinish));
        int time = cAppMan::TheAppMan->Game->getCurrentView()->Boarder->FinishTime;
        unsigned short score[kTextSize];
        formatSignedTime(time, score);
        gShapeRenderer.setColour(COLOUR_WHITE);
        gShapeRenderer.scaleAlpha(Entries[view].Alpha);
        TitleFont->textRight(1.05f, 305.0f, 220.0f, score);
        int difference = time - gGameData.Roster.TimeToBeat;
        unsigned short text[kTextSize];
        formatSignedTime(difference, text);
        if (difference >= 0) {
            gShapeRenderer.setColour(COLOUR_RED);
            unsigned short plus[kTextSize];
            plus[0] = '+';
            std::copy(text, text + kTextSize - 1, plus + 1);
            gShapeRenderer.scaleAlpha(Entries[view].Alpha);
            TitleFont->textShadowed(0.90000004f, 335.0f, 223.0f, plus);
        } else {
            gShapeRenderer.setColour(COLOUR_GREEN);
            gShapeRenderer.scaleAlpha(Entries[view].Alpha);
            TitleFont->textShadowed(0.90000004f, 335.0f, 223.0f, text);
        }
        return;
    }
    // Else the place, or that the race is over or its time is up.
    if (!Entries[view].ShowsPlace) {
        gShapeRenderer.setColour(COLOUR_YELLOW);
        gShapeRenderer.scaleAlpha(Entries[view].Alpha);
        cBoarder* boarder = cAppMan::TheAppMan->Game->getCurrentView()->Boarder;
        if (boarder->FinishTime <= 0) {
            TitleFont->textCentred(2.1f, 320.0f, 225.0f, appText(kOvTimeUp));
        } else {
            TitleFont->textCentred(2.1f, 320.0f, 225.0f, appText(kOvFinish));
        }
    } else if (Entries[view].Place) {
        unsigned short text[kTextSize];
        gShapeRenderer.setColour(COLOUR_YELLOW);
        gShapeRenderer.scaleAlpha(Entries[view].Alpha);
        int suffix;
        PICK_PLACE_SUFFIX(suffix, Entries[view].Place, 1);
        usprintf(text, "%d%s %s", Entries[view].Place, appText(suffix), appText(kOvPlace));
        float scale = 2.0f;
        if (gGameData.Options.Settings.Language == kLanguageFrench) {
            scale = 1.76f;
        }
        TitleFont->textShadowed(scale, 175.0f, 225.0f, text);
    }
    // The time or the points.
    if (Entries[view].ResultText[0]) {
        gShapeRenderer.setColour(COLOUR_YELLOW);
        gShapeRenderer.scaleAlpha(Entries[view].Alpha);
        TitleFont->textCentred(1.0f, 320.0f, 185.0f, Entries[view].ResultText);
    }
}

} // namespace ssx::online::tricky::hud
