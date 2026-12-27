// Copied from SSX (2000)'s decomp (ui/textblock.cpp): changed only to run in SSX Online (// ONLINE:).
#include "textblock.h"

namespace ssx::online::ssx1::hud {
static const unsigned short kWideSpace[2] = { ' ', 0 };

cTextBlock::cTextBlock()
{
    init();
}

// Draws the lines from FirstLine on through the font itself, each over a black copy if HasShadow is set.
void cTextBlock::draw()
{
    float y = Y;
    for (int i = FirstLine; i < 0x80 && Lines[i]; i++) {
        float x = X;
        if (Centred) {
            x += Width * 0.5f - LineWidths[i] * 0.5f;
        } else if (RightAligned) {
            x += Width - LineWidths[i];
        } else if (i) {
            x += LineIndent;
        }
        if (*Lines[i]) {
            if (HasShadow) {
                gShapeRenderer.setColour(1.0f, 0.0f, 0.0f, 0.0f);
                Font->text(x + 2.0f, y + 2.0f, Lines[i], Scale);
            }
            gShapeRenderer.setColour(TextColour);
            Font->text(x, y, Lines[i], Scale);
            if (i == FirstLine) {
                FirstLineX = EA::Math::floatToInt(x);
                FirstLineY = EA::Math::floatToInt(y);
            }
        }
        y += LineHeight;
    }
}

// Draws the text in the middle of its box.
void cTextBlock::drawCentred()
{
    if (getNumLines()) {
        float y = Y;
        float x = X;
        float height = LineHeight * (getNumLines() - 1) + Font->MaxCharHeight;
        if (height < Height) {
            Y += (Height - height) * 0.5f;
        }
        float width = getWidth();
        if (!Centred && !RightAligned && width < Width) {
            X += (Width - width) * 0.5f;
        }
        draw();
        Y = y;
        X = x;
    } else {
        draw();
    }
}

// Draws the text ShiftX to the right, in the middle of its box from top to bottom.
void cTextBlock::drawVCentred()
{
    if (getNumLines()) {
        float y = Y;
        float x = X;
        float height = LineHeight * (getNumLines() - 1) + Font->MaxCharHeight;
        if (height < Height) {
            Y += (Height - height) * 0.5f;
        }
        X += ShiftX;
        draw();
        Y = y;
        X = x;
    } else {
        float x = X;
        X += ShiftX;
        draw();
        X = x;
    }
}

// Empties it and gives the settings their defaults.
void cTextBlock::init()
{
    SplitText[0] = 0;
    Text[0] = 0;
    Centred = 0;
    RightAligned = 0;
    TextColour = COLOUR_WHITE;
    HasShadow = 1;
    X = 0.0f;
    Y = 0.0f;
    Width = 100.0f;
    Height = 100.0f;
    setLineHeight(9.0f);
    FirstLine = 0;
    Scale = 1.0f;
    LineIndent = 0.0f;
    ShiftX = 0.0f;
    for (int i = 0; i < 0x80; i++) {
        Lines[i] = 0;
    }
}

// Empties the text.
void cTextBlock::clearText()
{
    SplitText[0] = 0;
    Text[0] = 0;
    for (int i = 0; i < 0x80; i++) {
        Lines[i] = 0;
    }
}

// Sets the font, with lines three units higher than its characters.
void cTextBlock::setFont(cFont* font)
{
    Font = font;
    setLineHeight(font->MaxCharHeight + 3.0f);
    wrapText();
}

// The box that the text is wrapped to.
void cTextBlock::setRect(float x, float y, float w, float h)
{
    X = x;
    Y = y;
    Width = w;
    Height = h;
}

// Adds to the text, after a space unless it ends with a backslash (which starts a new line).
int cTextBlock::addText(const unsigned short* text)
{
    if (textLength(Text) + textLength(text) + 2 > 0x400) { // ONLINE: retail trusts its texts
        return getNumLines();
    }
    if (Text[0]) {
        if (Text[textLength(Text) - 1] != '\\') {
            appendText(Text, kWideSpace);
        }
        appendText(Text, text);
    } else {
        copyText(Text, text);
    }
    FirstLine = 0;
    return wrapText();
}

// Sets the text's scale, and the height of a line as a part of the font's.
void cTextBlock::setScale(float scale, float height)
{
    Scale = scale;
    setLineHeight((Font->MaxCharHeight + 3.0f) * height);
}

// Splits the text into lines that fit the box and gives how many there are.
int cTextBlock::wrapText()
{
    FirstLine = 0;
    for (int j = 0; j < 0x80; j++) {
        Lines[j] = 0;
    }
    copyText(SplitText, Text);
    if (SplitText[0]) {
        unsigned short* p = SplitText;
        unsigned short* start = p;
        unsigned short* space = p;
        bool end = false;
        int width = Width;
        for (int i = 0; !end && i < 0x80; p++) {
            end = *p == 0;
            bool newLine = *p == '\\';
            bool blank = *p == ' ';
            if (blank || end || newLine) {
                unsigned short saved = *p;
                *p = 0;
                LineWidths[i] = Font->textExtent(start, 0, Scale);
                float indent = 0.0f;
                if (i) {
                    indent = LineIndent;
                }
                if (width < LineWidths[i] + indent || newLine) {
                    if (*space == ' ' && !newLine) {
                        *space = 0;
                        LineWidths[i] = Font->textExtent(start, 0, Scale);
                        Lines[i] = start;
                        i++;
                        space++;
                        *p = saved;
                        start = space;
                        if (end && i < 0x80) {
                            LineWidths[i] = Font->textExtent(space, 0, Scale);
                            Lines[i] = space;
                            i++;
                        }
                    } else {
                        Lines[i] = start;
                        i++;
                        space = p + 1;
                        start = p + 1;
                    }
                } else if (end) {
                    Lines[i] = start;
                    i++;
                } else {
                    *p = saved;
                    space = p;
                }
            }
        }
    }
    return getNumLines();
}

// How many lines the text was split into, 128 at most.
int cTextBlock::getNumLines()
{
    int i;
    for (i = 0; i < 0x80 && Lines[i]; i++) {
    }
    return i;
}

// The width of the longest line.
int cTextBlock::getWidth()
{
    int longest = 0;
    for (int i = 0; i < 0x80 && Lines[i]; i++) {
        if (longest < LineWidths[i]) {
            longest = LineWidths[i];
        }
    }
    return longest;
}
} // namespace ssx::online::ssx1::hud
