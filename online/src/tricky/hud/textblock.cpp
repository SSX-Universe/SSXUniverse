// Copied from SSX Tricky's decomp (ui/textblock.cpp): changed only to run in SSX Online (// ONLINE:).
#include "textblock.h"

namespace ssx::online::tricky::hud {
cTextBlock::cTextBlock()
{
    init();
}

// Draws the lines from FirstLine on, up to count characters in all (-1: every one), with a blinking cursor after
// each line if asked.
void cTextBlock::draw(int count, int cursor)
{
    int drawn = 0;
    float y = Y;
    for (int i = FirstLine; i < kMaxLines && Lines[i]; i++) {
        float x = X;
        if (Centred) {
            x += Width * 0.5f - LineWidths[i] * 0.5f;
        } else if (RightAligned) {
            x += Width - LineWidths[i];
        } else if (i) {
            x += LineIndent;
        }
        if (*Lines[i]) {
            int length = textLength(Lines[i]);
            int n;
            if (count == -1) {
                drawn += length;
                n = -1;
            } else {
                int left = count - drawn;
                if (left < length) {
                    n = left;
                    drawn += n;
                } else {
                    n = length;
                    drawn += n;
                }
            }
            gShapeRenderer.setColour(TextColour);
            gShapeRenderer.scaleAlpha(AlphaScale);
            Font->textShadowed(TextScale, x, y, Lines[i]); // ONLINE: always whole, with its shadow
            if (i == FirstLine) {
                FirstLineX = EA::Math::floatToInt(x);
                FirstLineY = EA::Math::floatToInt(y);
            }
        }
        y += LineHeight;
    }
}

// Draws the lines from FirstLine on through the font itself; one that starts with a tilde is drawn in red.
void cTextBlock::draw()
{
    float y = Y;
    for (int i = FirstLine; i < kMaxLines && Lines[i]; i++) {
        float x = X;
        if (Centred) {
            x += Width * 0.5f - LineWidths[i] * 0.5f;
        } else if (RightAligned) {
            x += Width - LineWidths[i];
        } else if (i) {
            x += LineIndent;
        }
        const unsigned short* line = Lines[i];
        if (*line) {
            bool marked = *line == '~';
            const unsigned short* text = marked ? line + 1 : line;
            if (HasShadow) {
                gShapeRenderer.setColour(ShadowColour);
                Font->text(x + 2.0f, y + 2.0f, text, TextScale);
            }
            if (marked) {
                HeadingColour = tARGB(1.0f, 0.0f, 0.0f, 1.0f);
                gShapeRenderer.setColour(HeadingColour);
            } else {
                gShapeRenderer.setColour(TextColour);
            }
            Font->text(x, y, text, TextScale);
            if (i == FirstLine) {
                FirstLineX = EA::Math::floatToInt(x);
                FirstLineY = EA::Math::floatToInt(y);
            }
        }
        y += LineHeight;
    }
}

// Draws the text in the middle of its box.
void cTextBlock::drawCentred(int count, int cursor)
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
        draw(count, cursor);
        Y = y;
        X = x;
    } else {
        draw(count, cursor);
    }
}

// Draws the text ShiftX to the right, in the middle of its box from top to bottom.
void cTextBlock::drawVCentred(int count, int cursor)
{
    if (getNumLines()) {
        float y = Y;
        float x = X;
        float height = LineHeight * (getNumLines() - 1) + Font->MaxCharHeight;
        if (height < Height) {
            Y += (Height - height) * 0.5f;
        }
        X += ShiftX;
        draw(count, cursor);
        Y = y;
        X = x;
    } else {
        float x = X;
        X += ShiftX;
        draw(count, cursor);
        X = x;
    }
}

void cTextBlock::init()
{
    SplitText[0] = 0;
    Text[0] = 0;
    Centred = 0;
    RightAligned = 0;
    TextColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    ShadowColour = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    HasShadow = 1;
    X = 0.0f;
    Y = 0.0f;
    Width = 100.0f;
    Height = 100.0f;
    setLineHeight(9.0f);
    FirstLine = 0;
    TextScale = 1.0f;
    AlphaScale = 1.0f;
    LineIndent = 0.0f;
    ShiftX = 0.0f;
    for (int i = 0; i < kMaxLines; i++) {
        Lines[i] = 0;
    }
}

// Empties the text.
void cTextBlock::clearText()
{
    SplitText[0] = 0;
    Text[0] = 0;
    for (int i = 0; i < kMaxLines; i++) {
        Lines[i] = 0;
    }
}

// Sets the font, with lines three units higher than its characters.
void cTextBlock::setFont(cFont* font)
{
    Font = font;
    setLineHeight(font->MaxCharHeight + 3.0f);
    wrapText(0);
}

void cTextBlock::setRect(float x, float y, float width, float height)
{
    X = x;
    Y = y;
    Width = width;
    Height = height;
}

// Adds to the text, after a space unless it ends with a backslash (which starts a new line).
int cTextBlock::addText(const unsigned short* text)
{
    if (Text[0]) {
        if (Text[textLength(Text) - 1] != '\\') {
            const unsigned short space[] = {' ', 0};
            appendText(Text, space);
        }
        appendText(Text, text);
    } else {
        copyText(Text, text);
    }
    FirstLine = 0;
    return wrapText(0);
}

// Sets the height of a line.
void cTextBlock::setLineHeight(float height)
{
    LineHeight = height;
}

// Sets the text's scale, and the height of a line as a part of the font's.
void cTextBlock::setScale(float scale, float height)
{
    TextScale = scale;
    setLineHeight((Font->MaxCharHeight + 3.0f) * height);
}

// Splits the text into lines that fit the box and gives how many there are.
int cTextBlock::wrapText(int remeasureWord)
{
    FirstLine = 0;
    for (int j = 0; j < kMaxLines; j++) {
        Lines[j] = 0;
    }
    copyText(SplitText, Text);
    if (SplitText[0]) {
        unsigned short* pos = SplitText;
        unsigned short* start = pos;
        unsigned short* space = pos;
        bool end = false;
        int width = Width;
        for (int i = 0; !end && i < kMaxLines; pos++) {
            end = *pos == 0;
            bool newLine = *pos == '\\';
            bool blank = *pos == ' ';
            if (blank || end || newLine) {
                // A word ends here: does the line still fit with it?
                unsigned short saved = *pos;
                *pos = 0;
                LineWidths[i] = Font->textExtent(start, 0, TextScale);
                float indent = 0.0f;
                if (i) {
                    indent = LineIndent;
                }
                if (width < LineWidths[i] + indent || newLine) {
                    if (*space == ' ' && !newLine) {
                        // No: the line ends at the space before the word.
                        *space = 0;
                        LineWidths[i] = Font->textExtent(start, 0, TextScale);
                        Lines[i] = start;
                        i++;
                        space++;
                        *pos = saved;
                        start = space;
                        if (remeasureWord) {
                            pos = space;
                        }
                        if (end && i < kMaxLines) {
                            LineWidths[i] = Font->textExtent(space, 0, TextScale);
                            Lines[i] = space;
                            i++;
                        }
                    } else {
                        Lines[i] = start;
                        i++;
                        space = pos + 1;
                        start = pos + 1;
                    }
                } else if (end) {
                    Lines[i] = start;
                    i++;
                } else {
                    *pos = saved;
                    space = pos;
                }
            }
        }
    }
    return getNumLines();
}

int cTextBlock::getNumLines()
{
    int i;
    for (i = 0; i < kMaxLines && Lines[i]; i++) {
    }
    return i;
}

// The width of the longest line.
int cTextBlock::getWidth()
{
    int longest = 0;
    for (int i = 0; i < kMaxLines && Lines[i]; i++) {
        if (longest < LineWidths[i]) {
            longest = LineWidths[i];
        }
    }
    return longest;
}

// The height of all the lines.
int cTextBlock::getHeight()
{
    int lines = getNumLines();
    if (lines) {
        int height = LineHeight * (lines - 1);
        return height + Font->MaxCharHeight * TextScale;
    }
    return 0;
}

// Drops the first line.
void cTextBlock::scrollUp()
{
    for (int i = 1; i < kMaxLines; i++) {
        Lines[i - 1] = Lines[i];
    }
}

} // namespace ssx::online::tricky::hud
