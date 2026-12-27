// Copied from SSX (2000)'s decomp (ui/textblock.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD1_TEXTBLOCK_H
#define HUD1_TEXTBLOCK_H

#include "hudworld.h"

namespace ssx::online::ssx1::hud {
// A box of wrapped text: a font, the box it is drawn in and a 16-bit string split into lines. Size 0x144C. The
// class name is SSX Tricky's, for the same class a year on.
class cTextBlock {
public:
    cTextBlock();
    void draw(); // draws the lines from FirstLine on
    void drawCentred(); // draws the text in the middle of its box
    void drawVCentred(); // draws the text ShiftX to the right, in the middle of its box from top to bottom
    void init(); // sets every member to its default
    void clearText(); // empties it
    void setFont(cFont* font);
    void setRect(float x, float y, float w, float h);
    int addText(const unsigned short* text); // adds to the text; gives the number of lines
    void setScale(float scale, float height);
    int wrapText(); // splits the text into lines that fit the box and gives how many there are
    int getNumLines(); // how many lines the text has
    int getWidth(); // the width of the longest line
    // Descriptive name (an inline of the original, inferred: the track screen's constructor stores the three through
    // the box's address).
    void setStyle(int a, int b, int c)
    {
        RightAligned = b;
        Centred = a;
        HasShadow = c;
    }
    // Sets both flags of the lines' place (SSX Tricky's name).
    void setLineFlags(int centred, int rightAligned)
    {
        RightAligned = rightAligned;
        Centred = centred;
    }
    void setCentred(int centred) { Centred = centred; } // descriptive names
    void setRightAligned(int rightAligned) { RightAligned = rightAligned; }
    void setShadow(int shadow) { HasShadow = shadow; } // SSX Tricky's name
    // Descriptive name: sets the height of a line.
    void setLineHeight(float value) { LineHeight = value; }

    unsigned short* Lines[0x81] = {}; // descriptive name: the start of each line in SplitText
    unsigned short SplitText[0x400]; // the string, split into lines
    unsigned short Text[0x400]; // the string
    int LineWidths[0x81]; // the width of each line
    cFont* Font = 0;
    float X; // the box (descriptive names)
    float Y;
    float Width;
    float Height;
    float LineHeight;
    float Scale;
    int FirstLine; // the first line drawn
    int Centred; // set: each line is centred
    int RightAligned; // set: each line is aligned right
    int HasShadow; // set: the text has a black shadow
    float LineIndent; // how far every line but the first starts to the right
    tARGB TextColour; // the colour
    int FirstLineX; // where the first line was drawn
    int FirstLineY;
    float ShiftX; // how far to the right drawVCentred draws the text
};
} // namespace ssx::online::ssx1::hud

#endif
