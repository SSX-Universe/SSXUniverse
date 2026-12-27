// Copied from SSX (2000)'s decomp (ui/overlayman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "overlays.h"

namespace ssx::online::ssx1::hud {
// Writes a time in hundredths of a second as text: with a text of its own for a rider who didn't finish and another for
// a negative time.
void formatTime(int time, unsigned short* out)
{
    if (time == kDidNotFinishTime) {
        formatText(out, appText(kOvDidNotFinish));
    } else if (time < 0) {
        formatText(out, appText(kOvNotApplicable));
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

// Draws a text in lines of at most width, broken at the spaces and centred on x, in the title font.
// flags: tWrappedTextFlags.
void drawWrappedText(const char* text, float x, float y, float width, float scale, const tARGB& colour, int flags)
{
    cFont* font;
    if (flags & WRAPPED_MENU_FONT) {
        font = gApplication.getGame()->MenuFont;
    } else {
        font = gApplication.getGame()->TitleFont;
    }
    gShapeRenderer.setColour(colour);
    float textWidth = font->textExtent(text, 0, scale);
    if (textWidth <= width) {
        if (flags & WRAPPED_CENTRE_SHORT) {
            x -= textWidth * 0.5f;
        }
        font->textShadowed(scale, x, y, text);
        return;
    }
    char* ends[12];
    char buffer[112];
    std::snprintf(buffer, sizeof(buffer), "%s", text);
    char* current = buffer;
    char* line = buffer;
    char* space = buffer;
    char** end = ends;
    float height = 0.0f;
    float lineHeight = font->MaxCharHeight + 4.0f;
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
                ASSERT(*space);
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

// Draws a number out of pictures: font picks one of the two sets of digits, flags are ePictureFlags, and drop lets
// each digit fall from its own height.
void drawNumber(cScreenOverlay* overlay, int font, int value, int flags, float x, float y, float width,
                              float height, float drop)
{
    float total = 0.0f;
    float maxHeight = 0.0f;
    float maxWidth = 0.0f;
    const tDigitShape* shapes = font ? cAppMan::TheAppMan->Digits : cAppMan::TheAppMan->AltDigits;
    int count = 0;
    int digits[12];
    value = value > 0 ? value : 0; // ONLINE: it comes from others too
    do {
        int digit = value % 10;
        value /= 10;
        const tDigitShape* shape = &shapes[digit];
        if (maxWidth < shape->Width) {
            maxWidth = shape->Width;
        }
        total += shape->Width;
        if (maxHeight < shape->Height) {
            maxHeight = shape->Height;
        }
        digits[count] = digit;
        count++;
        ASSERT(count < 11);
    } while (value > 0);
    if (flags & PICTURE_EVEN_DIGITS) {
        total = count * maxWidth;
        maxWidth *= width;
    }
    total *= width;
    maxHeight *= height;
    if (flags & PICTURE_CENTRED) {
        x -= total * 0.5f;
        y -= maxHeight * 0.5f;
    } else {
        if (flags & PICTURE_FROM_RIGHT) {
            x -= total;
        }
        if (flags & PICTURE_FROM_BOTTOM) {
            y -= maxHeight;
        }
    }
    for (int i = 0; i < count; i++) {
        int digit = digits[count - i - 1];
        const tDigitShape* shape = &shapes[digit];
        float fall = static_cast<float>(i ^ digit) + 2.0f;
        float shapeWidth = width * shape->Width;
        if (4.0f < fall) {
            fall *= 0.5f;
        }
        float digitY = y + fall * 200.0f * drop;
        if (flags & PICTURE_EVEN_DIGITS) {
            drawPicture(overlay, shape->Picture, x + (maxWidth - shapeWidth) * 0.5f, digitY, 0, width, height);
            x += maxWidth;
        } else {
            drawPicture(overlay, shape->Picture, x, digitY, 0, width, height);
            x += shapeWidth;
        }
    }
}

// Draws a picture of gOverlayPictures. width and height are factors of its size; flags (PICTURE_...) turn it and say
// which point of it x and y are.
void drawPicture(cScreenOverlay* overlay, int picture, float x, float y, int flags, float width,
    float height)
{
    tOverlayPicture* info = getOverlayPicture(overlay, picture);
    gGraphicsMan.SetTexture(info->TextureId, 1);
    float w = info->Width * width;
    float h = info->Height * height;
    float top = info->TexTop;
    float bottom = info->TexBottom;
    float left = info->TexLeft;
    float right = info->TexRight;
    float px = x;
    float py = y;
    if (flags & PICTURE_MIRRORED) {
        left = info->TexRight;
        right = info->TexLeft;
    }
    if (flags & PICTURE_UPSIDE_DOWN) {
        top = info->TexBottom;
        bottom = info->TexTop;
    }
    if (flags & PICTURE_FROM_BOTTOM) {
        if (flags & PICTURE_ON_SIDE) {
            py -= w;
        } else {
            py -= h;
        }
    }
    if (flags & PICTURE_FROM_RIGHT) {
        if (flags & PICTURE_ON_SIDE) {
            px -= h;
        } else {
            px -= w;
        }
    }
    if (flags & PICTURE_CENTRED) {
        if (flags & PICTURE_ON_SIDE) {
            px -= h * 0.5f;
            py -= w * 0.5f;
        } else {
            px -= w * 0.5f;
            py -= h * 0.5f;
        }
    }
    // ONLINE: which button it shows, as the player may want to see another controller's.
    gGraphicsMan.Button = picture == PICTURE_X ? std::optional(online::HudButton::South) : std::nullopt;
    if (flags & PICTURE_ON_SIDE) {
        gShapeRenderer.drawRotatedTexturedRect(px, py, w, h, top, left, right, bottom);
    } else {
        gShapeRenderer.drawTexturedRect(px, py, w, h, top, left, right, bottom);
    }
    gGraphicsMan.Button.reset();
}

// Draws a list of pictures one after the other, side by side or, on their side, one below the other.
void drawPopLines(cScreenOverlay* overlay, tPopLine* lines, int flags, float x, float y)
{
    ASSERT(lines);
    float height = 0.0f;
    tPopLine* line = lines;
    float drawX = x;
    float drawY = y;
    float width = 0.0f;
    int down = flags & PICTURE_ON_SIDE;
    int type;
    if (flags & (PICTURE_CENTRED | PICTURE_FROM_RIGHT | PICTURE_FROM_BOTTOM)) {
        int centred = flags & PICTURE_CENTRED;
        int left = flags & PICTURE_FROM_RIGHT;
        int above = flags & PICTURE_FROM_BOTTOM;
        for (; (type = line->Type) != PICTURE_LIST_END; line++) {
            if (type == PICTURE_SPACE) {
                width += line->ScaleX * 10.0f;
            } else {
                tOverlayPicture* picture = getOverlayPicture(overlay, type);
                float tall = (line->OffsetY + picture->Height) * line->ScaleY;
                width += picture->Width * line->ScaleX;
                if (height < tall) {
                    height = tall;
                }
            }
        }
        if (above) {
            drawY = down ? y - width : y - height;
        }
        if (left) {
            drawX = down ? x - height : x - width;
        }
        if (centred) {
            if (down) {
                drawX -= height * 0.5f;
                drawY -= width * 0.5f;
            } else {
                drawX -= width * 0.5f;
                drawY -= height * 0.5f;
            }
        }
    }
    for (line = lines; (type = line->Type) != PICTURE_LIST_END; line++) {
        if (type == PICTURE_SPACE) {
            if (down) {
                drawY += line->ScaleX * 10.0f;
            } else {
                drawX += line->ScaleX * 10.0f;
            }
        } else {
            drawPicture(overlay, type, drawX, drawY + line->OffsetY * line->ScaleY, down, line->ScaleX,
                line->ScaleY);
            tOverlayPicture* picture = getOverlayPicture(overlay, type);
            if (down) {
                drawY += picture->Width * line->ScaleX;
            } else {
                drawX += picture->Width * line->ScaleX;
            }
        }
    }
}
} // namespace ssx::online::ssx1::hud
