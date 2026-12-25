// Copied from SSX Tricky's decomp (ui/textblock.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD_TEXTBLOCK_H
#define HUD_TEXTBLOCK_H

#include "hudworld.h"

namespace ssx::online::tricky::hud {
// A text broken into lines for its box. The class's name and those of its members are descriptive.
class cTextBlock {
public:
    enum { kMaxLines = 128, kMaxLength = 1024 };

    cTextBlock();
    // Sets both flags of the lines' place, where setAlign takes one number.
    void setLineFlags(int centred, int rightAligned)
    {
        Centred = centred;
        RightAligned = rightAligned;
    }
    ~cTextBlock() {}
    // Centres the lines, or aligns them right. Every caller passes true.
    void setCentred(bool centred)
    {
        RightAligned = !centred;
        Centred = centred;
    }
    // Sets where the lines are: 1 centred, 2 at the right edge, else at the left edge.
    void setAlign(int align)
    {
        Centred = 0;
        RightAligned = 0;
        if (align == 1) {
            Centred = 1;
        } else if (align == 2) {
            RightAligned = 1;
        }
    }
    void setShadow(bool shadow) { HasShadow = shadow; }
    // Resets the text, the scale and the line height.
    void init();
    int getNumLines();
    // Draws the given number of characters, with a cursor if asked.
    void draw(int count, int cursor);
    // Draws the text in its rectangle.
    void draw();
    // Draws the text in the middle of its rectangle.
    void drawCentred(int count, int cursor);
    // Draws the text centred between the top and bottom.
    void drawVCentred(int count, int cursor);
    // Drops the first line and moves the rest up by one.
    void scrollUp();
    void clearText();
    void setFont(cFont* font);
    // Sets the rectangle the text is wrapped to.
    void setRect(float x, float y, float width, float height);
    // Adds the text to the box and wraps it.
    int addText(const unsigned short* text);
    void setLineHeight(float height);
    float getLineHeight() { return LineHeight; }
    // Sets the scale of the text, and the height of a line as a part of the font's.
    void setScale(float scale, float height);
    // Splits the text into lines that fit the rectangle. A word that goes to the next line can be measured
    // again there, before the words behind it.
    int wrapText(int remeasureWord);
    // Returns the width of the widest line.
    int getWidth();
    // Returns the height of all lines.
    int getHeight();

    /* 0x00 */ cFont* Font;
    // The box that the text is wrapped to.
    /* 0x04 */ float X;
    /* 0x08 */ float Y;
    /* 0x0C */ float Width;
    /* 0x10 */ float Height;
    /* 0x14 */ float LineHeight;
    /* 0x18 */ float TextScale;
    // The first line that is drawn.
    /* 0x1C */ int FirstLine;
    /* 0x20 */ bool Centred;
    /* 0x24 */ bool RightAligned;
    // How far every line but the first starts to the right.
    /* 0x28 */ float LineIndent;
    // Where the first line was drawn.
    /* 0x2C */ int FirstLineX;
    /* 0x30 */ int FirstLineY;
    // How far to the right drawVCentred draws the text.
    /* 0x34 */ float ShiftX;
    // Multiplies the alpha.
    /* 0x38 */ float AlphaScale;
    /* 0x3C */ tARGB TextColour;
    // The colour of a line that starts with a tilde.
    /* 0x4C */ tARGB HeadingColour;
    /* 0x5C */ tARGB ShadowColour;
    /* 0x6C */ bool HasShadow;
    /* 0x70 */ unsigned short* Lines[kMaxLines]; // the start of each line in SplitText
    // The text, split into lines.
    /* 0x270 */ unsigned short SplitText[kMaxLength];
    // The text as it was given.
    /* 0xA70 */ unsigned short Text[kMaxLength];
    /* 0x1270 */ int LineWidths[kMaxLines];
};

} // namespace ssx::online::tricky::hud

#endif /* HUD_TEXTBLOCK_H */
