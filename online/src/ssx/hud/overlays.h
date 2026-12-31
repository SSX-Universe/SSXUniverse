// Copied from SSX (2000)'s decomp (ui/overlays.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD1_OVERLAYS_H
#define HUD1_OVERLAYS_H

#include "hudworld.h"

namespace ssx::online::ssx1::hud {
// The backdrop's snow flakes, which turn up and go, and its lines, which move left (descriptive names).
struct tBackdropPanel {
    float X;
    float Y;
    float Size;
    float TimeLeft;
    float Life;
};
struct tBackdropLine {
    float Speed;
    float X; // its left end before the box cuts it off
    float Y;
    float Left; // what is drawn
    float Right;
};

// The backdrop of the results. Without its messages, which only the memory card needs.
class cBackdropOverlay : public cScreenOverlay {
public:
    cBackdropOverlay();
    void drawPanels();
    void drawBackdrop();
    void updateBackdropLine(int index); // moves a line; descriptive name
    void animateBackdrop();

    tBackdropPanel Panels[5] = {};
    tBackdropLine Lines[3] = {};
    float BoxTop; // the box that the backdrop is drawn in (descriptive names)
    float BoxLeft;
    float BoxWidth;
    float BoxHeight;
};

// The countdown before a race. Size 0x28.
class cCountdownOverlay : public cScreenOverlay {
public:
    cCountdownOverlay() {}
    virtual ~cCountdownOverlay() {}
    virtual void renderBack();
    virtual void updateOverlay();
    virtual void onShow(int arg);

    int GoFrames = -1; // frames that GO! stays up yet; descriptive name
    int Number = 0; // the number shown; descriptive name
    float Progress = 0.0f; // the size: a number shrinks from 2 to 1, GO! grows from 0 to 1; descriptive name
};

// Enums of their own: retail loads the counts of cPopFinishOverlay ahead of stores of these.
typedef tOverlayPictureId tPopLineType;
// A picture of a view's finishing message (descriptive names); PICTURE_LIST_END ends a list. Size 0x10.
struct tPopLine {
    tPopLineType Type;
    float OffsetY;
    float ScaleX;
    float ScaleY;
};

// Size 0x4C.
class cPopFinishOverlay : public cScreenOverlay {
public:
    enum { kViews = 1, kMostPopLines = 9 }; // ONLINE: retail has room for two views, of six pictures each
    void renderBack();
    void renderFront();
    void updateOverlay();
    void onShow(int arg);

    float X; // where the message is drawn, and its size (descriptive names)
    float Y;
    float ScaleX;
    float ScaleY;
    int Delay[kViews]; // per view: frames until its message is made; descriptive name
    tBool IsWaiting[kViews]; // descriptive name
    tBool ShowsLines[kViews]; // whether it has lines (gPopLines); descriptive name
    int NumLines[kViews]; // the end mark among them; descriptive name

    tPopLine PopLines[kViews][kMostPopLines] = {};
    unsigned short ViewPopText[kViews][kTextSize] = {};

    void addPlace(int ranking, int view);
    void addPopLines(const tPopLine* lines, int view);
    void addPopLine(const tPopLine* line, int view);
};

// Which side a column's text keeps to (names from SSX Tricky).
enum tResultsAlign {
    kResultsAlignLeft = 0,
    kResultsAlignCentre = 1,
    kResultsAlignRight = 2
};

// The colour of a row or a column (names from SSX Tricky).
enum tResultsColour {
    kResultsColourNone = -1,
    kResultsColourYellow = 0,
    kResultsColourOrange = 1
};

// Descriptive names: what the lines under the results do.
enum tResultsOption {
    RESULTS_CONTINUE = 0,
    RESULTS_REPLAY = 1,
    RESULTS_RESTART = 2, // the same race
    RESULTS_QUIT = 3,
    RESULTS_HI_SCORES = 4,
    RESULTS_RESTART_ROUND = 5 // the circuit's round
};

// A line the result screens offer. Size 8.
struct tResultsPrompt {
    int Type; // tResultsOption
    const unsigned short* Text;

    void set(int type, const unsigned short* text) // descriptive name (an inline of the original, inferred)
    {
        Type = type;
        Text = text;
    }
};

// The base of the result screens: its data (0x44 bytes), then the virtual base.
class cResultsOverlay : public cBackdropOverlay {
public:
    enum { kMostResults = 12 };
    virtual bool isEnabled(int prompt) const { return true; } // ONLINE: always in the game
    virtual void renderFront();
    virtual void updateOverlay();

    // Inline setters of the column layout, declared in the reverse of their retail address order.
    void setRowHeight(int index, float delta) { gResultsRowPositions[index + 1] = gResultsRowPositions[index] + delta; }
    void setColumnX(int index, float value) { gResultsColumnPositions[index] = value; }
    void setColumnWidth(int index, float delta) { gResultsColumnPositions[index + 1] = gResultsColumnPositions[index] + delta; }
    void setColumnAlign(int index, tResultsAlign align) { gResultsColumnAlign[index] = align; }

    void setRows(float x);
    void drawResultsBackground();
    void clear();

    int NumRows = 0; // descriptive name
    int NumColumns = 0; // descriptive name
    tResultsPrompt Prompts[5] = {};
    int NumPrompts = 0;
    int Selected = 0;
    int BlinkOn = 0; // the blinking cursor's state; descriptive name
    int BlinkTicks = 0; // and its frame; descriptive name

    // The table (gResultsCells and what goes with it).
    float gResultsRowPositions[18] = {};
    float gResultsColumnPositions[10] = {};
    float gResultsHeadingY = 0.0f;
    unsigned short gResultsCells[8][16][kTextSize] = {}; // the table's texts, by column and row
    unsigned short gResultsHeadings[8][kTextSize] = {}; // the columns' headings
    unsigned short gResultsTitle[kTextSize] = {};
    tResultsAlign gResultsColumnAlign[8] = {};
    tBool gResultsColumnUsesMenuFont[8] = {};
    tResultsColour gResultsColumnColours[8] = {};
    tResultsColour gResultsRowColours[16] = {};
};

class cRaceResultsOverlay : public cResultsOverlay {
public:
    void onShow(int arg);
    void setup();
    void renderBack();
    void renderFront();
    void updateOverlay();
    bool isEnabled(int prompt) const { return Prompts[prompt].Type != RESULTS_RESTART || CanRestart; }
    void setupRaceStandings();
    void setupKnockdownResults();
    void setupShowoffResults();
    void setName(int column, int row, const unsigned short* name);
    int addShowoffStats(int column, int row);
    void drawBestTrick(float x, float y, float width, float height, int align);

    int Medal = kMedalNone;
    float MedalX = 320.0f, MessageX = 320.0f, MessageY = 224.0f;
    int ShowsBestTricks = 0;
    unsigned short Message[kTextSize] = {};
    unsigned short TrickName[kTextSize] = {};
    // ONLINE: whether racing again is offered, and possible now; and what was chosen, a tResultsOption or -1.
    bool OffersRestart = true, CanRestart = true;
    int Chosen = -1;
};
} // namespace ssx::online::ssx1::hud

#endif
