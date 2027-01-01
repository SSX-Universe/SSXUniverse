// Copied from SSX Tricky's decomp (ui/backdropoverlay.h, ui/popoverlays.h, ui/resultsoverlay.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD_OVERLAYS_H
#define HUD_OVERLAYS_H

#include "hudworld.h"

namespace ssx::online::tricky::hud {
// Descriptive name: picks the text that follows the number of a place (st, nd, rd, th). first is the value of the
// first place.
#define PICK_PLACE_SUFFIX(suffix, place, first)                                                                        \
    switch (place) {                                                                                                   \
    case (first):                                                                                                      \
        suffix = kOvFirst;                                                                                             \
        break;                                                                                                         \
    case (first) + 1:                                                                                                  \
        suffix = kOvSecond;                                                                                            \
        break;                                                                                                         \
    case (first) + 2:                                                                                                  \
        suffix = kOvThird;                                                                                             \
        break;                                                                                                         \
    case (first) + 20: /* ONLINE: more than 20 ride */                                                                 \
        suffix = kOvFirst;                                                                                             \
        break;                                                                                                         \
    default:                                                                                                           \
        suffix = kOvFourth;                                                                                            \
        break;                                                                                                         \
    }

// Descriptive names: how the panel and the text come in (PanelFlags, TextFlags). The text only fades or comes from the
// sides.
enum tOverlayMove {
    MOVE_NONE = 0x1,
    MOVE_FADE = 0x2,
    MOVE_FROM_RIGHT = 0x4,
    MOVE_FROM_LEFT = 0x8,
    MOVE_FROM_TOP = 0x10,
    MOVE_FROM_BOTTOM = 0x20,
    MOVE_GROW = 0x40
};

// Descriptive names: how the title comes in (TitleFlags).
enum tTitleMove {
    TITLE_MOVE_NONE = 0x1,
    TITLE_MOVE_FROM_LEFT = 0x2,
    TITLE_MOVE_FROM_TOP = 0x4
};

// Descriptive names: the prompts of a message, as getMessageAnswer gives them.
enum tMessageAnswer {
    ANSWER_NONE,
    ANSWER_ACCEPT,
    ANSWER_CANCEL,
    ANSWER_REFUSE
};

class cBackdropOverlay : public cScreenOverlay {
public:
    cBackdropOverlay();
    virtual ~cBackdropOverlay() {}
    // Descriptive name: Updates the overlay each frame.
    virtual void updateOverlay();
    // Descriptive name: Tells whether a message is up.
    bool hasMessage() const { return MessageLines[0] != 0; }

    // Descriptive name: draws a percentage bar for a change from one value to another, with the new value and a word
    // for it.
    void drawChangeBar(float x, float y, float a, float b, float time, bool isTight = false); // ONLINE: isTight leaves the words out
    // Descriptive name: Draws the backdrop with the given height on a draw layer.
    void drawBackdrop(float height, int layer);
    // Descriptive name: Sets the message with its two lines and its prompts.
    void setMessage(const unsigned short* line0, const unsigned short* line1, const unsigned short* prompt0,
                    const unsigned short* prompt1, const unsigned short* prompt2);
    // Descriptive name: Draws the message set with setMessage and its prompts.
    void drawPromptMessage();
    // Draws a column of texts under a title (either may be missing). align: 1 right, 4 centred, 2 above y, 8 centred
    // on y. The selected text (-1: none) is drawn in yellow, with the picture (-1: none) beside it; a text that isn't
    // enabled is grey. With animate set the selected text grows and shrinks.
    // Descriptive name: Draws the lines of a menu and marks the selected one.
    void drawMenu(float x, float y, int align, const unsigned short* title, float scale,
                  const unsigned short** texts, int count, int selected, int picture, int unused, int animate,
                  bool* enabled);
    // Descriptive name: Returns the prompt that was chosen for the message and closes the message.
    int getMessageAnswer(int pad);
    // Descriptive name: sets how the panel comes in. The number is its full alpha with MOVE_FADE, the delay with MOVE_GROW.
    void startPanelMove(int moves, float alphaOrDelay);
    // Descriptive name: sets how the text comes in.
    void startTextMove(int moves, float delay);
    // Descriptive name: moves and fades the panel on.
    void updatePanelMove();
    // Descriptive name: moves and fades the text on.
    void updateTextMove();
    // Descriptive name: moves the title on.
    void updateTitleMove();

    // Descriptive name: The height the panel is drawn with, growing while it opens.
    /* 0x2C */ float PanelHeight;
    // Descriptive name: How much the panel's height grows each frame.
    /* 0x30 */ float PanelHeightStep;
    // Descriptive name: the height the panel grows to.
    /* 0x34 */ float PanelFullHeight;
    // Descriptive name: how far the panel is from its place sideways while it slides in.
    /* 0x38 */ float PanelX;
    // Descriptive name: how far the panel slides sideways each frame.
    /* 0x3C */ float PanelStepX;
    // Descriptive name: how much PanelStepX changes each frame, so that the panel slows down.
    /* 0x40 */ float PanelStepChangeX;
    // Descriptive name: the step the panel slows down to.
    /* 0x44 */ float PanelLastStepX;
    // Descriptive name: how far the panel is from its place up or down while it slides in.
    /* 0x48 */ float PanelY;
    // Descriptive name: how far the panel slides up or down each frame.
    /* 0x4C */ float PanelStepY;
    // Descriptive name: the alpha of the panel.
    /* 0x50 */ float PanelAlpha;
    // Descriptive name: How much the panel's alpha grows each frame.
    /* 0x54 */ float PanelAlphaStep;
    // Descriptive name: The alpha the panel fades in to.
    /* 0x58 */ float PanelFullAlpha;
    // Descriptive name: the frames to wait before the panel grows.
    /* 0x5C */ float PanelDelay;
    // Descriptive name: Which ways the panel comes in: bits for fading, sliding and growing.
    /* 0x60 */ int PanelFlags;
    // Descriptive name: How far the text is from its place sideways while it slides in.
    /* 0x64 */ float TextX;
    // Descriptive name: How far the text slides sideways each frame.
    /* 0x68 */ float TextStepX;
    // Descriptive name: how much TextStepX changes each frame.
    /* 0x6C */ float TextStepChangeX;
    // Descriptive name: The alpha that scales the text's colours while it fades in.
    /* 0x70 */ float TextAlpha;
    // Descriptive name: How much the text's alpha grows each frame.
    /* 0x74 */ float TextAlphaStep;
    // Descriptive name: The frames to wait before the text comes in.
    /* 0x78 */ float TextDelay;
    // Descriptive name: Which ways the text comes in: bits for fading and sliding.
    /* 0x7C */ int TextFlags;
    // Descriptive name: How far the title is from its place sideways while it slides in.
    /* 0x80 */ float TitleX;
    // Descriptive name: How far the title slides sideways each frame.
    /* 0x84 */ float TitleStepX;
    // Descriptive name: How far the title is from its place up or down while it slides in.
    /* 0x88 */ float TitleY;
    // Descriptive name: How far the title slides up or down each frame.
    /* 0x8C */ float TitleStepY;
    // Descriptive name: Which ways the title comes in: bits for sliding sideways and down.
    /* 0x90 */ int TitleFlags;
    // Descriptive name: The two lines of the message that is shown, 0 for none.
    /* 0x328 */ const unsigned short* MessageLines[2];
    // Descriptive name: the text beside the X button, 0 for none.
    /* 0x330 */ const unsigned short* AcceptPrompt;
    // Descriptive name: the text beside the triangle, which SELECT stands for too; 0 for none.
    /* 0x334 */ const unsigned short* CancelPrompt;
    // Descriptive name: the text beside the circle, 0 for none.
    /* 0x338 */ const unsigned short* RefusePrompt;
    // Descriptive name: The width of the message's widest line.
    /* 0x33C */ float MessageWidth;
    // Descriptive name: The height of the message's box.
    /* 0x340 */ float MessageHeight;
    // Descriptive name: where the prompts start, from the message's left edge.
    /* 0x344 */ float PromptsLeft;
    // ONLINE: variables of ui/overlayman.cpp. How much larger the selected text is, and how much that changes each frame.
    float SelectedTextScale = 1.0f, SelectedTextScaleStep = 0.005f;
};

// Descriptive file name. The overlays of the unit `ui/overlayman` that come last in its headers (ui/overlayman.h): the
// small ones over the race, the two of the lessons, and the screens between two events.

// The countdown before a race. Size 0x38.
class cCountdownOverlay : public cScreenOverlay {
public:
    cCountdownOverlay() {}
    virtual ~cCountdownOverlay() {}
    // Descriptive name: Draws the overlay's back layer.
    virtual void renderBack();
    // Descriptive name: Updates the overlay each frame.
    virtual void updateOverlay();
    // Descriptive name: Sets the overlay up when it's shown for a player.
    virtual void onShow(int view);

    // Descriptive name: how many frames GO still shows.
    /* 0x2C */ int GoFrames = -1;
    // Descriptive name: the number shown, 0 for GO.
    /* 0x30 */ int Number = 0;
    // Descriptive name: how far the number or GO is through its time, 0 to 1.
    /* 0x34 */ float Progress = 0.0f;
};

// One of the two entries of cPopFinishOverlay. Size 0x3C.
class tPopFinishEntry {
public:
    // Descriptive name: whether the rider's place is shown, instead of the word for having finished.
    /* 0x00 */ bool ShowsPlace;
    // Descriptive name: frames until the texts are filled in.
    /* 0x04 */ int Delay;
    // Descriptive name: whether the texts are still to be filled in.
    /* 0x08 */ bool IsWaiting;
    // Descriptive name: whether the time is shown against the one to beat.
    /* 0x0C */ bool ShowsTime;
    // Descriptive name: the medal's picture, -1 for none.
    /* 0x10 */ int MedalPicture;
    // Descriptive name: the place as a character.
    /* 0x14 */ int Place; // ONLINE: as a number, 0 for none; a character in the game
    // Descriptive name: the points or the time as text.
    /* 0x16 */ unsigned short ResultText[kTextSize];
    // Descriptive name: how far the texts have faded in, 0 to 1.
    /* 0x38 */ float Alpha;
};

// Size 0xA4.
class cPopFinishOverlay : public cScreenOverlay {
public:
    cPopFinishOverlay() {}
    virtual ~cPopFinishOverlay() {}
    // Descriptive name: Draws the overlay's back layer.
    virtual void renderBack();
    // Descriptive name: Draws the overlay's front layer.
    virtual void renderFront();
    // Descriptive name: Updates the overlay each frame.
    virtual void updateOverlay();
    // Descriptive name: Sets the overlay up when it's shown for a player.
    virtual void onShow(int view);

    /* 0x2C */ tPopFinishEntry Entries[1]; // ONLINE: 2 in the game
};

// Descriptive names: where a column of the results puts its text (renderFront of cResultsOverlay).
enum tResultsAlign {
    kResultsAlignLeft = 0,
    kResultsAlignCentre = 1,
    kResultsAlignRight = 2,
};
// Descriptive names, from the colours renderFront of cResultsOverlay draws them in. The higher of a
// cell's row and column counts.
enum tResultsColour {
    kResultsColourNone = -1, // white, like kResultsColourWhite
    kResultsColourYellow = 0,
    kResultsColourOrange = 1,
    kResultsColourWhite = 2,
};
enum { kMostResults = 16 }; // of rows

// Descriptive names: the lines of the menu below the results (tResultsEntry::Id).
enum tResultsOption {
    RESULTS_CONTINUE,
    RESULTS_REPLAY,
    RESULTS_RESTART,
    RESULTS_QUIT,
    RESULTS_HI_SCORES,
    RESULTS_RESTART_NOW // no menu has this line
};

// A line of the results screens: a flag and its text.
struct tResultsEntry {
    // Descriptive name: fills in the line.
    void Set(int id, const unsigned short* text)
    {
        Id = id;
        Text = text;
    }

    // Descriptive name: the number of the menu entry.
    /* 0x00 */ int Id;
    // Descriptive name: its text.
    /* 0x04 */ const unsigned short* Text;
};

class cResultsOverlay : public cBackdropOverlay {
public:
    cResultsOverlay();
    virtual bool isEnabled(int) const { return true; } // ONLINE: whether a line of the menu can be chosen
    virtual ~cResultsOverlay() {}
    // Descriptive name: Sets where the rows of the results table start and the space between them.
    void setRowLayout(float y, float spacing);
    // Descriptive name: Draws the backdrop and the header of the results table.
    void drawHeader(float x);
    // Descriptive name: draws the line between the two columns of the results.
    void drawColumnDivider();
    // Descriptive name: Draws the overlay's front layer.
    virtual void renderFront();
    // Descriptive name: Empties the results table.
    void clear();
    // Descriptive name: Updates the overlay each frame.
    virtual void updateOverlay();

    // ONLINE: variables of ui/overlayman.cpp.
    // Descriptive name: The alignment of each results column.
    tResultsAlign gResultsColumnAlign[8] = {};
    // Descriptive name: The colour of each results column.
    tResultsColour gResultsColumnColours[8] = {};
    // Descriptive name: The colour of each results row.
    tResultsColour gResultsRowColours[kMostResults] = {};
    // Descriptive name: The 17 edges that the results rows lie between.
    float gResultsRowPositions[kMostResults + 1] = {};
    // Descriptive name: The x of the edges between the results columns.
    float gResultsColumnPositions[9] = {};
    // Descriptive name: the y of the headings, with the rows of the results below it.
    float gResultsHeadingY = 0.0f;
    // Descriptive name: The results screens' texts, by group and index.
    unsigned short gResultsText[8][kMostResults][kTextSize] = {};
    // Descriptive name: The heading of each results column.
    unsigned short gResultsHeadings[8][kTextSize] = {};
    // Descriptive name: The title of the results screen.
    unsigned short gResultsTitle[kTextSize] = {};
    float RowScale = 1.0f; // ONLINE: of the rows' letters, where there are more of them than in the game

    // Descriptive name: the number of rows in the table.
    /* 0x04 */ int NumRows = 0;
    // Descriptive name: the number of columns in the table.
    /* 0x08 */ int NumColumns = 0;
    /* 0x0C */ tResultsEntry Entries[5];
    // Descriptive name: the number of menu entries below the table.
    /* 0x34 */ int NumEntries = 0;
    // Descriptive name: the selected menu entry.
    /* 0x38 */ int SelectedEntry = 0;
    // Descriptive name: whether what blinks is bright now.
    /* 0x3C */ int BlinkOn;
    // Descriptive name: the frames since the blinking started over.
    /* 0x40 */ int BlinkTicks;
    // Descriptive name: whether the first column has the places or ranks, not the names.
    /* 0x44 */ int FirstColumnIsPlace;
    // Descriptive name: whether the title is drawn smaller.
    /* 0x48 */ int SmallTitle;
    // Descriptive name: whether the first heading is at the right of its column.
    /* 0x4C */ int FirstHeadingRight;
    // Descriptive name: whether the third heading is drawn smaller.
    /* 0x50 */ bool SmallThirdHeading;
    // Descriptive name: returns the height of a row of the results.
    float getRowHeight(int index) const { return gResultsRowPositions[index + 1] - gResultsRowPositions[index]; }
    // Descriptive name: sets the height of a row of the results, by the place of the next one.
    void setRowHeight(int index, float delta) { gResultsRowPositions[index + 1] = gResultsRowPositions[index] + delta; }
    // Descriptive name: Returns the x position of a column.
    float getColumnX(int index) const { return gResultsColumnPositions[index]; }
    // Descriptive name: Sets the x position of a column.
    void setColumnX(int index, float x) { gResultsColumnPositions[index] = x; }
    // Descriptive name: Returns the distance from a column to the next one.
    float getColumnWidth(int index) const
    {
        return gResultsColumnPositions[index + 1] - gResultsColumnPositions[index];
    }
    // Descriptive name: Sets the width of a column by placing the next one.
    void setColumnWidth(int index, float delta)
    {
        gResultsColumnPositions[index + 1] = gResultsColumnPositions[index] + delta;
    }
    // Descriptive name: Returns the alignment of a column.
    tResultsAlign getColumnAlign(int index) const { return gResultsColumnAlign[index]; }
    // Descriptive name: Sets the alignment of a column.
    void setColumnAlign(int index, tResultsAlign align) { gResultsColumnAlign[index] = align; }
    // Descriptive name: Returns the title of the results screen.
    const unsigned short* getTitle() const { return gResultsTitle; }
    // Descriptive name: Returns the title of the results screen.
    unsigned short* getTitle() { return gResultsTitle; }
    // Descriptive name: Sets the title of the results screen.
    void setTitle(const char* text) { widenText(gResultsTitle, text); }
    // Descriptive name: Sets the title of the results screen.
    void setTitle(const unsigned short* text) { copyText(gResultsTitle, text); }
    // Descriptive name: Returns the header text of a column.
    const unsigned short* getColumnHeader(int index) const { return gResultsHeadings[index]; }
    // Descriptive name: Returns the header text of a column.
    unsigned short* getColumnHeader(int index) { return gResultsHeadings[index]; }
    // Descriptive name: Sets the header text of a column.
    void setColumnHeader(int index, const char* text) { widenText(gResultsHeadings[index], text); }
    // Descriptive name: Sets the header text of a column.
    void setColumnHeader(int index, const unsigned short* text) { copyText(gResultsHeadings[index], text); }
    // Descriptive name: Returns the text of a cell of the results table.
    const unsigned short* getColumnText(int column, int row) const { return gResultsText[column][row]; }
    // Descriptive name: Returns the text of a cell of the results table.
    unsigned short* getColumnText(int column, int row) { return gResultsText[column][row]; }
    // Descriptive name: Copies a text into a cell of the results table.
    void setColumnText(int column, int row, const char* text) { widenText(gResultsText[column][row], text); }
    // Descriptive name: Copies a text into a cell of the results table.
    void setColumnText(int column, int row, const unsigned short* text)
    {
        copyText(gResultsText[column][row], text);
    }
    // These four format a number into a text of the table.
    // Descriptive name: Writes a number into a cell of the results table.
    void setColumnText(int column, int row, int value)
    {
        usprintf(gResultsText[column][row], "%d", value);
    }
    // Descriptive name: Writes a number and a suffix into a cell of the results table.
    void setColumnText(int column, int row, int value, const char* suffix)
    {
        usprintf(gResultsText[column][row], "%d%s", value, suffix);
    }
    // Descriptive name: Writes a number into a cell of the results table.
    void setColumnText(int column, int row, float value)
    {
        usprintf(gResultsText[column][row], "%f", value);
    }
    // Descriptive name: Writes a number and a suffix into a cell of the results table.
    void setColumnText(int column, int row, const char* suffix, float value)
    {
        usprintf(gResultsText[column][row], "%f%s", value, suffix);
    }
};

// The overlays derived from cResultsOverlay (RTTI names; the type-info functions call cResultsOverlay's).

// The results of a race: it is a results screen and a memory card screen at once.
// ONLINE: of a single race or showoff, without the memory card; and what was chosen on it is for the engine (HudChoice).
class cRaceResultsOverlay : public cResultsOverlay {
public:
    cRaceResultsOverlay();
    virtual ~cRaceResultsOverlay() {}
    // Descriptive name: Sets the overlay up when it's shown for a player.
    virtual void onShow(int view);
    // Descriptive name: Draws the overlay's back layer.
    virtual void renderBack();
    // Descriptive name: Draws the overlay's front layer.
    virtual void renderFront();
    // Descriptive name: Updates the overlay each frame.
    virtual void updateOverlay();
    // ONLINE: see resultsoverlay.cpp.
    void setup();
    void setRows(float y);
    void setName(int column, int row, const unsigned short* name);
    virtual bool isEnabled(int entry) const { return Entries[entry].Id != RESULTS_RESTART || CanRestart; }
    // Descriptive name: the results page of a single race.
    void setupRaceResults();
    void setupKnockdownResults(); // ONLINE: as SSX (2000) has them
    void setupShowoffTable(); // ONLINE: of any number of riders, laid out as a race's
    // Descriptive name: the results page of a showoff.
    void setupShowoffResults();
    // Descriptive name: writes a rider's figures in a showoff, returns the number of rows.
    int setShowoffStats();
    // Descriptive name: writes the title and the name of a rider's best trick; align is 0 for left, 2 for right.
    void drawBestTrick(float x, float y, float width, float height, int align);

    // Descriptive name: the medal won, 0 for gold to 2 for bronze, 3 for none.
    /* 0x1C */ int Medal = kMedalNone;
    // Descriptive name: the text below the table.
    /* 0x20 */ unsigned short Message[kTextSize] = {};
    // Descriptive name: whether the results are a showoff's.
    /* 0xC8 */ bool IsShowoff = false;
    // Descriptive name: the frames of the arrows beside the bars. ONLINE: a variable of ui/overlayman.cpp.
    float gResultsAnimFrame = 0.0f;
    // ONLINE: the name of the best trick, whether racing again is offered and possible, and what was chosen (tResultsOption),
    // -1 for nothing.
    unsigned short TrickName[256] = {};
    bool OffersRestart = true, CanRestart = true;
    int Chosen = -1;
};

} // namespace ssx::online::tricky::hud

#endif /* HUD_OVERLAYS_H */
