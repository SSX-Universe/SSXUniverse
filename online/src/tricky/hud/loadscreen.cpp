// The loading screen before a race, copied from SSX Tricky's decomp (main/loadmodules.cpp, with what it uses of render/font.cpp and
// main/riderstats.cpp): c1PTrackLoad over cFlakeSpinnerLoad, in one class. Changed only to run in SSX Online (// ONLINE:); what
// reads the pictures and fills in the texts, at the end, is ours. Left out: the player's rank, trick book and medal, which nobody has here.
#include "loadscreen.h"

#include "hudworld.h"
#include "valuetimeline.h"

#include "ssx/core/image.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/course_build.h"
#include "ssx/online/content_id.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <utility>

namespace ssx::online::tricky::hud {

unsigned short* copyTextPart(unsigned short* dest, const unsigned short* src, int size);
char* narrowTextPart(char* dest, const unsigned short* src, int size);

namespace {

// main/textids.h
enum {
    kLOAD_difficulty = 0x11D, kLOAD_length = 0x11E, kLOAD_location = 0x11F, kLOAD_rider = 0x121, kLOAD_verticaldrop = 0x124,
    kOVLoading = 0x175, kLOAD_freeridesubheading = 0xE2A, kLOAD_practice = 0xE2B, kLOAD_racesubheading = 0xE2C,
    kLOAD_showoffsubheading = 0xE2D, kLOAD_singleevent = 0xE71, kLOAD_timedracesubheading = 0xE72,
};

// render/drawlayers.h
enum tLoadLayer {
    LOAD_LAYER_BACKDROP = 4,
    LOAD_LAYER_BORDER = 5,
    LOAD_LAYER_STRIP = 6, // the black one along the top
    LOAD_LAYER_LINES = 7,
    LOAD_LAYER_PANEL = 7, // takes four layers: the shadow, the picture and the text
    LOAD_LAYER_MAP = 8,
    LOAD_LAYER_MAP_MARKER = 9,
    LOAD_LAYER_LOADING_TEXT = 9,
    LOAD_LAYER_TRACK_TEXT = 10,
};

enum {
    kSlot_Map = 1,           // the mountain with the courses
    kSlot_MapMarker = 2,     // where the course is on it
    kSlot_Border = 3,        // the strip along the top and the bottom
    kSlot_ProgressIcons = 6, // ten, one for each step of the load
    kSlot_BackdropLast = 23, // the piece that ends the backdrop on the right
    kSlot_BackdropStep = 24, // the piece at each of its two steps
    kNumSpinnerSlots = 28,
    kNumProgressIcons = 10,
};

float getMapX(int course)
{
    switch (course) {
    case kVenueGaribaldi:
        return 0.092f;
    case kVenueSnowdream:
    case kVenueTokyoMegaplex:
        return 0.92f;
    case kVenueElysiumAlps:
        return 0.47f;
    case kVenueMesablanca:
        return 0.12f;
    case kVenueMerquryCity:
        return 0.22f;
    case kVenueAlohaIceJam:
        return 0.035f;
    case kVenuePipedream:
    case kVenueBigAirDome:
        return 0.46f;
    case kVenueUntracked:
    case kVenueAlaska:
        return 0.08f;
    case kVenueTrickTutorial:
    default:
        return 0.05f;
    }
}

float getMapY(int course)
{
    switch (course) {
    case kVenueGaribaldi:
        return 0.25f;
    case kVenueSnowdream:
    case kVenueMesablanca:
    case kVenueTokyoMegaplex:
        return 0.38f;
    case kVenueElysiumAlps:
    case kVenuePipedream:
    case kVenueBigAirDome:
        return 0.29f;
    case kVenueMerquryCity:
        return 0.34f;
    case kVenueAlohaIceJam:
        return 0.37f;
    case kVenueUntracked:
    case kVenueAlaska:
        return 0.2f;
    case kVenueTrickTutorial:
    default:
        return 0.05f;
    }
}

class cTextPrinter {
public:
    void drawTyped(int align, float scale, float x, float y, const unsigned short* text, int count, int shadow, int);
    void setFont(cFont* font) { Font = font; }
    cFont* Font = 0;
};
class cCursorTextPrinter : public cTextPrinter {
public:
    void drawTypedWithCursor(int align, float scale, float x, float y, const unsigned short* text, int count, int shadow, int cursor);
    int *Timer = 0, *Visible = 0; // ONLINE: the screen's own (gTextCursorTimer, gTextCursorVisible)
};

// Descriptive names: the width added for a space that is typed last, and for how many frames the cursor stays on or off.
#define TYPED_SPACE_WIDTH 6.0f
#define CURSOR_BLINK_FRAMES 70

// Descriptive name: draws a text to the right of x, around it or to its left. Without a shadow a centred text isn't centred.
#define DRAW_ALIGNED(align, shadow, scale, x, y, string) \
    { \
        switch (align) { \
        case TEXT_LEFT: \
            if (shadow) { \
                Font->textShadowed(scale, x, y, string); \
            } else { \
                Font->text(x, y, string, scale); \
            } \
            break; \
        case TEXT_CENTRE: \
            if (shadow) { \
                Font->textCentred(scale, x, y, string); \
            } else { \
                Font->text(x, y, string, scale); \
            } \
            break; \
        case TEXT_RIGHT: \
            if (shadow) { \
                Font->textRight(scale, x, y, string); \
            } else { \
                Font->text(x - Font->textExtent(string, 0, scale), y, string, scale); \
            } \
            break; \
        } \
    }

// Draws the first count characters of text (-1 for all of it) and the one after them at half the alpha.
void cTextPrinter::drawTyped(int align, float scale, float x, float y, const unsigned short* text, int count,
                             int shadow, int)
{
    float alpha = gShapeRenderer.Colour.A;
    if (count == -1) {
        DRAW_ALIGNED(align, shadow, scale, x, y, text);
        return;
    }
    int length = textLength(text);
    unsigned short typed[kTextSize];
    unsigned short next[2];
    next[0] = 0;
    copyTextPart(typed, text, count);
    if (count > 0 && count < length) {
        next[1] = 0;
        next[0] = text[count];
    }
    DRAW_ALIGNED(align, shadow, scale, x, y, typed);
    float width = Font->textExtent(typed, 0, scale);
    if (count > 0 && typed[count - 1] == ' ') {
        width += scale * TYPED_SPACE_WIDTH;
    }
    gShapeRenderer.Colour.A *= 0.5f;
    text = next;
    DRAW_ALIGNED(align, shadow, scale, x + width, y, text);
    Font->textExtent(text, 0, scale);
    gShapeRenderer.Colour.A = alpha;
}

void cCursorTextPrinter::drawTypedWithCursor(int align, float scale, float x, float y, const unsigned short* text,
                                             int count, int shadow, int cursor)
{
    if (count == -1) {
        if (shadow) {
            Font->textShadowed(scale, x, y, text);
        } else {
            Font->text(x, y, text, scale);
        }
        return;
    }
    int length = textLength(text);
    char typed[kTextSize];
    strcpy(typed, "");
    narrowTextPart(typed, text, count);
    drawTyped(align, scale, x, y, text, count, shadow, 0);
    if (--*Timer < 0) {
        *Timer = CURSOR_BLINK_FRAMES;
        *Visible ^= 1;
    }
    float width = Font->textExtent(typed, 0, scale);
    if (count > 0 && count < length && typed[count - 1] == ' ') {
        width += scale * TYPED_SPACE_WIDTH;
    }
    float height = Font->MaxCharHeight * scale;
    cAppMan::TheAppMan->GraphicsMan->SetTexture(-1, 0);
    if (*Visible && cursor) {
        gShapeRenderer.drawRect(x + width + 3.0f, y, 10.0f, height);
    }
}

// ONLINE: how wide the place for the name in a panel is (InFrame).
static const float kNotch = 108.0f;

// Descriptive name: the yellow of the screens' titles.
#define TITLE_COLOUR tARGB(1.0f, 0.953f, 0.729f, 0.106f)

// Descriptive names: where the rows of labels and values stand, and how large they are.
static const float kLabelRight = 460.0f;
static const float kValueLeft = 475.0f;
static const float kRowTextScale = 1.16f;
static const float kRowHeight = 26.0f;

// Descriptive names: a row's label, and its value, which is written out letter by letter in its step of Timeline.
#define DRAW_LABEL(y, name) MenuFont->text(kLabelRight - MenuFont->textExtent(Texts[kText_##name##Label], 0, kRowTextScale), y, Texts[kText_##name##Label], kRowTextScale)
#define DRAW_VALUE(line, y, name, step)                                                                                \
    (line).drawTypedWithCursor(TEXT_LEFT, kRowTextScale, kValueLeft, y, Texts[kText_##name],                           \
                               Timeline.getCount(kTiming_##name), 0, Timeline.Step == (step))

// Descriptive name: the next pictures are drawn in their own colours.
static inline void setWhite()
{
    tARGB white;
    white.A = 1.0f;
    white.R = 1.0f;
    white.G = 1.0f;
    white.B = 1.0f;
    gShapeRenderer.setColour(white);
}

} // namespace

class c1PTrackLoad {
public:
    // Descriptive names: the texts of the screen. A label stands to the left of its value.
    enum tText {
        kText_Title, kText_Mode, kText_Track, kText_DifficultyLabel, kText_LocationLabel, kText_VerticalDropLabel,
        kText_LengthLabel, kText_RiderLabel, kText_Difficulty, kText_Location, kText_VerticalDrop, kText_Length, kText_Rider,
        kText_Course, // ONLINE: on the panel of another game's course
        kText_FirstName, // ONLINE: and on that of another game's rider
        kText_Status, // ONLINE: what there is to wait for
        kNumTexts,
    };
    // Descriptive names: the records of Timeline, one for each part that appears.
    enum tTiming {
        kTiming_Title = 1, kTiming_ModePanel = 4, kTiming_Track = 5, kTiming_Map = 6,
        kTiming_MapMarker = 7, kTiming_TrackPanel = 8, kTiming_Difficulty = 9, kTiming_Location = 10,
        kTiming_VerticalDrop = 11, kTiming_Length = 12, kTiming_RiderPanel = 13, kTiming_Rider = 14,
    };
    struct tLoadPicture {
        int Texture = -1;
        bool OwnName = true; // ONLINE: whether the picture says what it is of
    };

    c1PTrackLoad() : MenuFont(cAppMan::TheAppMan->MenuFont), TitleFont(cAppMan::TheAppMan->TitleFont) {}
    void setSlots(const int* sheets);
    void setupTimeline();
    void onShow();
    void update();
    void render(int progress);
    void renderPictures(int progress);
    void renderTexts();
    void drawProgressIcons(tOverlayPicture* slots, int progress);
    void drawPanel(tOverlayPicture* slots, int texture, float x, float y, const unsigned short* text, float alpha, float size, int layer);
    void drawBorder(tOverlayPicture* slots);
    void drawBackdrop(tOverlayPicture* slots);

    cFont* MenuFont;
    cFont* TitleFont;
    float FadeAlpha = 1.0f;
    cValueSequence LinePositions; // the three lines of the backdrop
    cValueSequence Timeline; // when each text is written
    unsigned short Texts[kNumTexts][kTextSize] = {};
    tOverlayPicture Slots[kNumSpinnerSlots];
    tLoadPicture Pictures[3];
    int Track = kVenueNone; // ONLINE: whose place on the map is marked
    int CursorTimer = CURSOR_BLINK_FRAMES, CursorVisible = 1;
};

#define SET_SLOT(index, texture, top, bottom, left, right, width, height) \
    Slots[index].TextureId = sheets[texture]; \
    Slots[index].TexTop = top / 512.0f; \
    Slots[index].TexBottom = bottom / 512.0f; \
    Slots[index].TexLeft = left / 512.0f; \
    Slots[index].TexRight = right / 512.0f; \
    Slots[index].Width = width; \
    Slots[index].Height = height

void c1PTrackLoad::setSlots(const int* sheets)
{
    SET_SLOT(kSlot_Map, 0, 387.0f, 511.0f, 133.0f, 449.0f, 159.0f, 63.0f);
    SET_SLOT(kSlot_MapMarker, 0, 11.0f, 71.0f, 441.0f, 505.0f, 33.0f, 31.0f);
    SET_SLOT(kSlot_Border, 0, 299.0f, 511.0f, 1.0f, 129.0f, 65.0f, 107.0f);
    SET_SLOT(6, 1, 323.0f, 375.0f, 13.0f, 89.0f, 39.0f, 27.0f);
    SET_SLOT(7, 1, 317.0f, 371.0f, 113.0f, 173.0f, 31.0f, 28.0f);
    SET_SLOT(8, 1, 323.0f, 377.0f, 197.0f, 277.0f, 41.0f, 28.0f);
    SET_SLOT(9, 1, 325.0f, 373.0f, 309.0f, 395.0f, 44.0f, 25.0f);
    SET_SLOT(10, 1, 307.0f, 395.0f, 419.0f, 483.0f, 33.0f, 45.0f);
    SET_SLOT(11, 1, 385.0f, 461.0f, 23.0f, 73.0f, 26.0f, 39.0f);
    SET_SLOT(12, 1, 389.0f, 483.0f, 109.0f, 185.0f, 39.0f, 48.0f);
    SET_SLOT(13, 1, 391.0f, 489.0f, 213.0f, 291.0f, 40.0f, 50.0f);
    SET_SLOT(14, 1, 407.0f, 503.0f, 305.0f, 397.0f, 47.0f, 49.0f);
    SET_SLOT(15, 1, 411.0f, 497.0f, 419.0f, 485.0f, 34.0f, 44.0f);
    SET_SLOT(kSlot_BackdropLast, 0, 229.0f, 275.0f, 451.0f, 497.0f, 24.0f, 24.0f);
    SET_SLOT(kSlot_BackdropStep, 0, 229.0f, 275.0f, 397.0f, 443.0f, 24.0f, 24.0f);
}

void c1PTrackLoad::drawProgressIcons(tOverlayPicture* slots, int progress)
{
    // How far each icon is from the one before it, and its height on the screen.
    float steps[kNumProgressIcons] = {0.0f, 50.0f, 45.0f, 50.0f, 54.0f, 43.0f, 43.0f, 52.0f, 52.0f, 57.0f};
    float heights[kNumProgressIcons] = {430.0f, 422.0f, 419.0f, 415.0f, 406.0f, 410.0f, 413.0f, 418.0f, 426.0f, 430.0f};
    float scales[kNumProgressIcons] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.9f, 0.8f, 0.8f, 0.9f};
    int numReached = progress > kNumProgressIcons ? kNumProgressIcons : progress;
    float x = 120.0f;
    // Those that the load has reached are yellow, the others faint.
    for (int i = 0; i < kNumProgressIcons; i++) {
        x += steps[i];
        if (i >= numReached) {
            gShapeRenderer.setColour(0.38f, 1.0f, 1.0f, 1.0f);
        } else {
            gShapeRenderer.setColour(1.0f, 243.0f / 255.0f, 216.0f / 255.0f, 142.0f / 255.0f);
        }
        drawPictureScaled(&slots[kSlot_ProgressIcons + i], x, heights[i], 0, 1.0f, scales[i]);
    }
}

void c1PTrackLoad::drawPanel(tOverlayPicture* slots, int texture, float x, float y, const unsigned short* text,
                                  float alpha, float size, int layer)
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    cFont& font = *TitleFont;
    // The shadow, three pixels down and to the right.
    gShapeRenderer.setColour(tARGB(1.0f, 0.0f, 0.0f, 0.0f));
    gShapeRenderer.Colour.A *= alpha;
    graphics->SetDrawLayer(layer);
    graphics->SetTexture(texture, 0);
    gShapeRenderer.drawTexturedRect(x + 3.0f, y + 3.0f, 254.0f, 79.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    // The picture.
    gShapeRenderer.setColour(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
    gShapeRenderer.Colour.A *= alpha;
    graphics->SetDrawLayer(layer + 1);
    gShapeRenderer.drawTexturedRect(x, y, 254.0f, 79.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    // The text at its lower right, in a size of its own.
    graphics->SetDrawLayer(layer + 3);
    gShapeRenderer.setColour(tARGB(1.0f, 0.0f, 0.0f, 0.0f));
    gShapeRenderer.Colour.A *= alpha;
    // ONLINE: a font has one size here, so what it draws is stretched to 1.27 by 1.34.
    if (text) {
        float scale = 0.6f * 1.27f / 1.25f;
        if (font.textExtent(text, 0, scale) > kNotch) {
            scale *= kNotch / font.textExtent(text, 0, scale);
        }
        const float stretch = 1.34f * 1.25f / 1.27f;
        const float top = y + 52.0f + 5.0f;
        const size_t first = graphics->Quads.size();
        font.text(x + 240.0f - font.textExtent(text, 0, scale), top, text, scale);
        for (size_t i = first; i < graphics->Quads.size(); i++) {
            graphics->Quads[i].at.y = top + (graphics->Quads[i].at.y - top) * stretch;
            graphics->Quads[i].size.y *= stretch;
        }
    }
}

void c1PTrackLoad::drawBorder(tOverlayPicture* slots)
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    setWhite();
    graphics->SetDrawLayer(LOAD_LAYER_BORDER);
    float height = slots[kSlot_Border].Height;
    // Six tiles along the bottom of the screen, and six upside down along the top.
    drawPictureTiled(&slots[kSlot_Border], 0.0f, 480.0f - height - 80.0f + 18.0f, 700.0f, height + height, 0, 6.0f, 1.0f);
    drawPictureTiled(&slots[kSlot_Border], -57.0f, -76.0f, 700.0f, height + height, PICTURE_UPSIDE_DOWN, 6.0f, 1.0f);
}

// ONLINE: what reaches a side of a 4:3 screen, or nearly, reaches that of a wide one (the port's portReachSides).
static void fillToSides(float x, float y, float w, float h)
{
    const float margin = cAppMan::TheAppMan->Margin;
    const float right = x + w >= 632.0f ? 640.0f + margin : x + w;
    const float left = x <= 8.0f ? -margin : x;
    gShapeRenderer.drawRect(left, y, right - left, h);
}

void c1PTrackLoad::drawBackdrop(tOverlayPicture* slots)
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    float width = slots[kSlot_BackdropStep].Width;
    float height = slots[kSlot_BackdropStep].Height;
    float right = 640.0f - width;
    // A yellow screen. ONLINE: without a texture a colour is of 255, not of 128, for the console.
    graphics->SetTexture(-1, 0);
    graphics->SetDrawLayer(LOAD_LAYER_BACKDROP);
    gShapeRenderer.setColour(tARGB(1.0f, 1.519f * 128.0f / 255.0f, 1.162f * 128.0f / 255.0f, 0.169f * 128.0f / 255.0f));
    fillToSides(0.0f, 0.0f, 640.0f, 480.0f);
    // The black strip along the top, whose lower edge has steps at 120, at 520 and at the right. Then its shadow, eight pixels
    // down and to the right.
    graphics->SetDrawLayer(LOAD_LAYER_STRIP);
    gShapeRenderer.setColour(1.0f, 0.0f, 0.0f, 0.0f);
    float x = 0.0f;
    float y = 0.0f;
    for (int i = 0; i < 2; i++) {
        graphics->SetTexture(-1, 0);
        fillToSides(x, y, 640.0f, 80.0f - height);
        fillToSides(x, y + 80.0f - height, 120.0f, height);
        drawPictureScaled(&slots[kSlot_BackdropStep], x + 120.0f, y + 80.0f - height, PICTURE_UPSIDE_DOWN, 1.0f, 1.0f);
        graphics->SetTexture(-1, 0);
        fillToSides(x + 120.0f + width, y + 80.0f - height, 400.0f - width, height);
        drawPictureScaled(&slots[kSlot_BackdropStep], x + 520.0f, y + 80.0f - height, PICTURE_UPSIDE_DOWN, 1.0f, 1.0f);
        graphics->SetTexture(-1, 0);
        fillToSides(x + 520.0f + width, y + 80.0f - height, right - 520.0f - width, height);
        drawPictureScaled(&slots[kSlot_BackdropLast], x + right, y + 80.0f - height, PICTURE_UPSIDE_DOWN, 1.0f, 1.0f);
        x += 8.0f;
        y += 8.0f;
        gShapeRenderer.setColour(0.4f, 0.0f, 0.0f, 0.0f);
    }
    // The strip along the bottom in the same way, with its steps at the upper edge and the shadow above it.
    x = 0.0f;
    y = 0.0f;
    gShapeRenderer.setColour(1.0f, 0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 2; i++) {
        graphics->SetTexture(-1, 0);
        fillToSides(x, y + 400.0f, 120.0f, height);
        drawPictureScaled(&slots[kSlot_BackdropStep], x + 120.0f, y + 400.0f, 0, 1.0f, 1.0f);
        graphics->SetTexture(-1, 0);
        fillToSides(x + 120.0f + width, y + 400.0f, 400.0f - width, height);
        drawPictureScaled(&slots[kSlot_BackdropStep], x + 520.0f, y + 400.0f, 0, 1.0f, 1.0f);
        graphics->SetTexture(-1, 0);
        fillToSides(x + 520.0f + width, y + 400.0f, right - 520.0f - width, height);
        drawPictureScaled(&slots[kSlot_BackdropLast], x + right, y + 400.0f, 0, 1.0f, 1.0f);
        graphics->SetTexture(-1, 0);
        fillToSides(x, y + 400.0f + height, 640.0f, 80.0f - height);
        x += 8.0f;
        y -= 8.0f;
        gShapeRenderer.setColour(0.4f, 0.0f, 0.0f, 0.0f);
    }
    // Three faint lines that move up and down.
    gShapeRenderer.setColour(0.3f, 1.0f, 1.0f, 1.0f);
    graphics->SetTexture(-1, 0);
    graphics->SetDrawLayer(LOAD_LAYER_LINES);
    for (int i = 1; i < 4; i++) {
        gShapeRenderer.drawRect(0.0f, LinePositions.getValue(i), 640.0f, 1.0f);
    }
}

void c1PTrackLoad::setupTimeline()
{
    Timeline.reset();
    Timeline.addRecord(kTiming_Title, 1, 2, TIMELINE_UP, 0, textLength(Texts[kText_Title]));
    Timeline.addRecord(19, 1, 1, TIMELINE_UP, 0, 130); // nothing reads it
    Timeline.addRecord(kTiming_ModePanel, 1, 70, TIMELINE_LINE, 0, 1000);
    Timeline.addRecord(kTiming_Track, 2, 2, TIMELINE_UP, 0, textLength(Texts[kText_Track]));
    Timeline.addRecord(kTiming_Map, 2, 60, TIMELINE_LINE, 0, 1000);
    Timeline.addRecord(kTiming_MapMarker, 3, 50, TIMELINE_WAVE, 400, 1000);
    Timeline.addRecord(kTiming_TrackPanel, 3, 70, TIMELINE_LINE, 0, 1000);
    Timeline.addRecord(kTiming_Difficulty, 3, 2, TIMELINE_UP, 0, textLength(Texts[kText_Difficulty]) + 20);
    Timeline.addRecord(kTiming_Location, 4, 2, TIMELINE_UP, 0, textLength(Texts[kText_Location]) + 20);
    Timeline.addRecord(kTiming_VerticalDrop, 5, 2, TIMELINE_UP, 0, textLength(Texts[kText_VerticalDrop]) + 20);
    Timeline.addRecord(kTiming_Length, 6, 2, TIMELINE_UP, 0, textLength(Texts[kText_Length]) + 20);
    Timeline.addRecord(kTiming_RiderPanel, 7, 50, TIMELINE_LINE, 0, 1000);
    Timeline.addRecord(kTiming_Rider, 7, 2, TIMELINE_UP, 0, textLength(Texts[kText_Rider]) + 20);
}

void c1PTrackLoad::onShow()
{
    FadeAlpha = 1.0f;
    LinePositions.reset();
    LinePositions.addRecord(1, 1, 100, TIMELINE_WAVE, 5000, 70000);
    LinePositions.addRecord(2, 1, 250, TIMELINE_WAVE, 5000, 70000);
    LinePositions.addRecord(3, 1, 400, TIMELINE_WAVE, 5000, 70000);
    setupTimeline();
}

void c1PTrackLoad::update()
{
    FadeAlpha -= 2.0f / 60.0f; // ONLINE: from here on quicker than retail, as a race loads in a few seconds
    if (FadeAlpha < 0.0f) {
        FadeAlpha = 0.0f;
    }
    LinePositions.update();
    for (int i = 0; i < 3; i++) {
        Timeline.update();
    }
}

void c1PTrackLoad::render(int progress)
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetDrawLayer(LOAD_LAYER_BACKDROP);
    int stretched = port_ui_stretch_edges(1); // PORT: loading screens fill a wide picture
    renderPictures(progress);
    renderTexts();
    port_ui_stretch_edges(stretched);
    graphics->SetDrawLayer(LOAD_LAYER_LOADING_TEXT);
    gShapeRenderer.setColour(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
    MenuFont->textShadowed(1.0f, 28.0f, 430.0f, Texts[kText_Status][0] ? Texts[kText_Status] : appText(kOVLoading));
    if (FadeAlpha > 0.0f) {
        graphics->SetDrawLayer(DRAW_LAYER_TOP);
        graphics->SetTexture(-1, 0);
        gShapeRenderer.setColour(FadeAlpha, 0.0f, 0.0f, 0.0f);
        stretched = port_ui_stretch_edges(1);
        gShapeRenderer.drawRect(0.0f, 0.0f, 640.0f, 480.0f);
        port_ui_stretch_edges(stretched);
    }
}

void c1PTrackLoad::renderPictures(int progress)
{
    float scale = 80.0f / Slots[kSlot_Map].Height;
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    drawBackdrop(Slots);
    drawBorder(Slots);
    // The pictures of the kind of event, of the course and of the rider.
    for (int i = 0; i < 3; i++) {
        tLoadPicture* picture = &Pictures[i];
        if (picture->Texture >= 0) {
            switch (i) {
            case 0:
                drawPanel(Slots, picture->Texture, 23.0f, 100.0f, Texts[kText_Mode],
                          Timeline.getValue(kTiming_ModePanel), 208.0f, LOAD_LAYER_PANEL);
                break;
            case 1:
                drawPanel(Slots, picture->Texture, 23.0f, 199.0f, picture->OwnName ? 0 : Texts[kText_Course],
                          Timeline.getValue(kTiming_TrackPanel), 162.0f, LOAD_LAYER_PANEL);
                break;
            case 2:
                drawPanel(Slots, picture->Texture, 23.0f, 300.0f, picture->OwnName ? 0 : Texts[kText_FirstName],
                          Timeline.getValue(kTiming_RiderPanel), 192.0f, LOAD_LAYER_PANEL);
                break;
            }
        }
    }
    // The map with the mark where the course is. Untracked isn't on it. ONLINE: nor are other games' courses.
    graphics->SetDrawLayer(LOAD_LAYER_MAP);
    gShapeRenderer.setColour(1.0f, 0.45f, 0.45f, 0.45f);
    gShapeRenderer.Colour.A *= Timeline.getValue(kTiming_Map);
    drawPictureScaled(&Slots[kSlot_Map], 320.0f, 0.0f, 0, 1.8f, scale);
    float width = Slots[kSlot_Map].Width * 1.8f;
    float height = Slots[kSlot_Map].Height * scale;
    graphics->SetDrawLayer(LOAD_LAYER_MAP_MARKER);
    gShapeRenderer.setColour(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
    float size = Timeline.getValue(kTiming_MapMarker);
    if (Track != kVenueUntracked && Track != kVenueNone) {
        drawPictureScaled(&Slots[kSlot_MapMarker], width * getMapX(Track) + 320.0f,
                      height * getMapY(Track) + 0.0f, PICTURE_CENTRED, size, size);
    }
    if (!Texts[kText_Status][0]) { // ONLINE: they are where it says what to wait for
        drawProgressIcons(Slots, progress);
    }
}

void c1PTrackLoad::renderTexts()
{
    cAppMan::TheAppMan->GraphicsMan->SetDrawLayer(LOAD_LAYER_TRACK_TEXT);
    cTextPrinter title;
    cCursorTextPrinter line;
    title.setFont(TitleFont);
    line.setFont(MenuFont);
    line.Timer = &CursorTimer;
    line.Visible = &CursorVisible;
    gShapeRenderer.setColour(TITLE_COLOUR);
    title.drawTyped(TEXT_LEFT, 1.2f, 30.0f, 30.0f, Texts[kText_Title], Timeline.getCount(kTiming_Title), 0, 1);
    gShapeRenderer.setColour(tARGB(1.0f, 0.537f, 0.773f, 0.827f));
    title.drawTyped(TEXT_LEFT, 0.8f, 395.0f, 30.0f, Texts[kText_Track], Timeline.getCount(kTiming_Track), 0, 1);
    gShapeRenderer.setColour(1.0f, 0.0f, 0.0f, 0.0f);
    // The labels, and the values beside them, one after the other. ONLINE: only those that the course's game tells.
    float y = 186.0f;
#define DRAW_ROW(name, step)                                                                                           \
    if (Texts[kText_##name][0]) {                                                                                      \
        DRAW_LABEL(y, name);                                                                                           \
        DRAW_VALUE(line, y, name, step);                                                                               \
    }
    DRAW_ROW(Difficulty, 3);
    y += kRowHeight;
    DRAW_ROW(Location, 4);
    y += kRowHeight;
    DRAW_ROW(VerticalDrop, 5);
    y += kRowHeight;
    DRAW_ROW(Length, 6);
    y += 39.0f;
    DRAW_ROW(Rider, 7);
}

} // namespace ssx::online::tricky::hud

namespace ssx::online::tricky {
namespace {

using hud::c1PTrackLoad;

// What of a panel of the game's isn't its picture: that is inside a grey frame, which reaches in from the edge.
std::vector<bool> FrameOf(const Image& frame) {
  const u32 w = frame.width, h = frame.height;
  std::vector<bool> outside(size_t{w} * h);
  std::vector<u32> next;
  const auto visit = [&](u32 x, u32 y) {
    const size_t i = size_t{y} * w + x;
    if (outside[i]) return;
    const u8* const p = &frame.rgba[i * 4];
    const auto [least, most] = std::minmax({p[0], p[1], p[2]});
    if (p[3] > 100 && (most - least > 14 || least < 150)) return;
    outside[i] = true, next.push_back(static_cast<u32>(i));
  };
  for (u32 x = 0; x < w; ++x) visit(x, 0), visit(x, h - 1);
  for (u32 y = 0; y < h; ++y) visit(0, y), visit(w - 1, y);
  while (!next.empty()) {
    const u32 at = next.back(), x = at % w, y = at / w;
    next.pop_back();
    if (x > 0) visit(x - 1, y);
    if (x + 1 < w) visit(x + 1, y);
    if (y > 0) visit(x, y - 1);
    if (y + 1 < h) visit(x, y + 1);
  }
  return outside;
}

// One of the panels with `photo` in place of its picture, across all of it and as high as it is seen there, `from` of the way down.
// A picture has grey at its edge here and there: what all the `panels` have is the frame.
Image InFrame(std::span<const Image> panels, const Image& photo, float from) {
  if (panels.empty()) return {};
  Image frame = panels.front();
  frame.detail.reset();
  const u32 w = frame.width, h = frame.height;
  std::vector<bool> outside = FrameOf(frame);
  for (const Image& other : panels.subspan(1)) {
    if (other.width != w || other.height != h) continue;
    const std::vector<bool> its = FrameOf(other);
    for (size_t i = 0; i < its.size(); ++i) outside[i] = outside[i] && its[i];
  }
  constexpr float kHigh = 79.0f / 254.0f;  // of its width, as drawPanel has it
  const u32 high = std::clamp(static_cast<u32>(static_cast<float>(photo.width) * kHigh), 1u, photo.height);
  const Image part = Scaled(Crop(photo, 0, static_cast<u32>(static_cast<float>(photo.height - high) * from), photo.width, high), w, h);
  if (part.width != w || part.height != h) return frame;
  for (size_t i = 0; i < outside.size(); ++i) {
    if (!outside[i]) std::copy_n(&part.rgba[i * 4], 3, &frame.rgba[i * 4]), frame.rgba[i * 4 + 3] = 255;
  }
  return frame;
}

class Loading final : public LoadingScreen {
public:
  explicit Loading(const std::string& filesDir)
      : title_(platform::JoinPath(filesDir, "DATA/FONTS/TITLE.SFN"), 1.25f, 1.0f, pictures_), menu_(platform::JoinPath(filesDir, "DATA/FONTS/MENU.SFN"), 1.25f, 1.0f, pictures_) {}

  bool Load(const std::string& filesDir, const LoadingEvent& event, std::string* error) {
    const auto fail = [&](const char* what) {
      if (error) *error = std::format("{} can't be read", what);
      return false;
    };
    if (!title_.Good()) return fail("DATA/FONTS/TITLE.SFN");
    if (!menu_.Good()) return fail("DATA/FONTS/MENU.SFN");
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> shapes;
    if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/TEXTURES/LOADING.SSH"), bytes) || !games::common::ReadShapeFile(bytes, shapes) || shapes.size() < 2) return fail("DATA/TEXTURES/LOADING.SSH");
    int sheets[2] = {};
    for (size_t i = 0; i < std::size(sheets); ++i) {
      if (shapes[i].image.Empty()) return fail("DATA/TEXTURES/LOADING.SSH");
      sheets[i] = Add(std::move(shapes[i]));
    }

    std::vector<u8> language;
    if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/LANG/AMERICAN.LOC"), language)) return fail("DATA/LANG/AMERICAN.LOC");
    app_ = std::make_unique<hud::cHUDAppMan>(title_, menu_);
    app_->enter();
    screen_ = std::make_unique<c1PTrackLoad>();
    app_->Texts.resize(hud::kOVLoading + 1);
    for (const unsigned short c : LanguageText(language, hud::kOVLoading)) app_->Texts[hud::kOVLoading].push_back(c);
    app_->Texts[hud::kOVLoading].push_back(0);
    screen_->setSlots(sheets);
    const bool race = event.kind == EventKind::Race, freeride = event.kind == EventKind::Freeride;
    const auto word = [&](c1PTrackLoad::tText to, u32 id) { Write(to, LanguageText(language, id)); };
    word(c1PTrackLoad::kText_Title, freeride ? hud::kLOAD_practice : hud::kLOAD_singleevent);
    word(c1PTrackLoad::kText_Mode, event.kind == EventKind::TimeChallenge ? hud::kLOAD_timedracesubheading : race ? hud::kLOAD_racesubheading : freeride ? hud::kLOAD_freeridesubheading : hud::kLOAD_showoffsubheading);
    if (event.kind == EventKind::Knockdown) Write(c1PTrackLoad::kText_Mode, u"knockdown");  // the game has no word for it
    if (event.mirrored) Write(c1PTrackLoad::kText_Mode, u"mirror " + std::u16string(LanguageText(language, race ? hud::kLOAD_racesubheading : hud::kLOAD_showoffsubheading)));
    word(c1PTrackLoad::kText_DifficultyLabel, hud::kLOAD_difficulty);
    word(c1PTrackLoad::kText_LocationLabel, hud::kLOAD_location);
    word(c1PTrackLoad::kText_VerticalDropLabel, hud::kLOAD_verticaldrop);
    word(c1PTrackLoad::kText_LengthLabel, hud::kLOAD_length);
    word(c1PTrackLoad::kText_RiderLabel, hud::kLOAD_rider);
    Write(c1PTrackLoad::kText_Track, ea::Wide(event.course));
    const auto small = [](std::string text) {  // as the game's panels have the names
      for (char& c : text) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
      return ea::Wide(text);
    };
    Write(c1PTrackLoad::kText_Course, small(event.course));
    Write(c1PTrackLoad::kText_FirstName, small(event.rider.substr(0, event.rider.find(' '))));
    Write(c1PTrackLoad::kText_Rider, ea::Wide(event.rider));
    Write(c1PTrackLoad::kText_Difficulty, ea::Wide(event.facts.difficulty));
    Write(c1PTrackLoad::kText_Location, ea::Wide(event.facts.location));
    Write(c1PTrackLoad::kText_VerticalDrop, ea::Wide(event.facts.drop));
    Write(c1PTrackLoad::kText_Length, ea::Wide(event.facts.length));

    // The panels. SSX (2000) has most of this game's places too, under nearly the same codes.
    struct Panel {
      const char *code, *picture;
    };
    constexpr Panel kTracks[] = {{"gari", "ldtrackgari"}, {"snow", "ldtracksnow"}, {"elysium", "ldtrackelys"}, {"mesa", "ldtrackmesa"}, {"merquer", "ldtrackmerq"},
                                 {"aloha", "ldtrackaloh"}, {"pipe", "ldtrackpipe"}, {"untrack", "ldtrackuntr"}, {"megaple", "ldtracktoky"}, {"alaska", "ldtrackalas"}};
    const std::string_view courseGame = ContentGame(event.courseId), course = std::string_view(event.courseId).substr(event.courseId.rfind('/') + 1);
    std::string track, rider;
    if (courseGame == "tricky" || courseGame == "ssx") {
      for (const Panel& p : kTracks) {
        if (course.starts_with(p.code)) track = p.picture;
      }
      for (const games::tricky::EventCourse& c : games::tricky::EventCourses()) {
        if (course.starts_with(c.code)) screen_->Track = c.id;
      }
    }
    if (ContentGame(event.riderId) == "tricky") rider = "ldrider" + event.riderId.substr(event.riderId.rfind('/') + 1);
    std::vector<u8> archive;
    std::vector<games::common::BigMember> members;
    if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/TEXTURES/PS2LOAD.BIG"), archive) || !games::common::ReadC0fbArchive(archive, members)) return fail("DATA/TEXTURES/PS2LOAD.BIG");
    const auto panel = [&](const std::string& name) -> std::optional<games::common::ShapeImage> {
      const games::common::BigMember* const member = name.empty() ? nullptr : games::common::FindBigMember(members, name + ".ssh");
      if (!member) return std::nullopt;
      std::span<const u8> file = games::common::BigMemberData(archive, *member);
      std::vector<u8> unpacked;
      std::vector<games::common::ShapeImage> in;
      if (games::common::IsRefPack(file)) {
        if (!games::common::RefPackDecompress(file, unpacked)) return std::nullopt;
        file = unpacked;
      }
      if (!games::common::ReadShapeFile(file, in) || in.empty() || in.front().image.Empty()) return std::nullopt;
      if (in.front().storedAlpha) WidenAlpha(in.front().image), in.front().storedAlpha = false;
      return std::move(in.front());
    };
    std::optional<games::common::ShapeImage> mode = panel(race ? "ldmoderace" : freeride ? "ldmodefreeride" : "ldmodeshowoff");
    std::vector<Image> frames;  // those with room for a long name, and none on them
    const auto show = [&](int which, const std::string& own, const Image& photo, float from) {
      c1PTrackLoad::tLoadPicture& to = screen_->Pictures[which];
      if (std::optional<games::common::ShapeImage> found = panel(own)) {
        to.Texture = Add(std::move(*found));
      } else if (!photo.Empty()) {
        for (const char* name : {"ldmodeshowoff", "ldmodefreeride"}) {
          if (std::optional<games::common::ShapeImage> frame = frames.size() < 2 ? panel(name) : std::nullopt) frames.push_back(std::move(frame->image));
        }
        if (frames.empty()) return;
        to.Texture = Add({.image = InFrame(frames, photo, from)}), to.OwnName = false;
      }
    };
    show(1, track, event.facts.photo, 0.6f);
    show(2, rider, event.riderPicture, 0.2f);
    if (mode) screen_->Pictures[0].Texture = Add(std::move(*mode));
    return true;
  }

  const std::vector<Image>& Pictures() const override { return pictures_; }
  void SetLook(std::span<const std::string> on) override { fonts_ = ea::ChosenFonts(on); }
  void Begin() override {
    app_->enter();
    screen_->onShow();
    quads_.clear();
  }
  void Step(const View& v) override {
    app_->enter();
    app_->Margin = std::max(v.width - 640.0f, 0.0f) * 0.5f;
    app_->Graphics.Quads.clear();
    Write(c1PTrackLoad::kText_Status, ea::Wide(v.says));
    screen_->update();
    screen_->render(static_cast<int>(std::clamp(v.done, 0.0f, 1.0f) * static_cast<float>(hud::kNumProgressIcons)));
    quads_ = std::exchange(app_->Graphics.Quads, {});
    std::stable_sort(quads_.begin(), quads_.end(), [](const HudQuad& a, const HudQuad& b) { return a.layer < b.layer; });
  }
  void Draw(const View&, std::vector<HudQuad>& out) const override {
    for (const HudQuad& quad : quads_) {
      HudQuad& q = out.emplace_back(quad);
      for (const Letters* l : {&title_, &menu_}) {
        if (quad.picture == l->Picture()) q.picture = l->Picture(fonts_);
      }
    }
  }

private:
  int Add(games::common::ShapeImage shape) {
    pictures_.push_back(std::move(shape.image));
    if (shape.storedAlpha) WidenAlpha(pictures_.back());
    return static_cast<int>(pictures_.size() - 1);
  }
  void Write(c1PTrackLoad::tText to, std::u16string_view text) {
    unsigned short* const out = screen_->Texts[to];
    const size_t n = std::min<size_t>(text.size(), hud::kLongestText);
    std::copy_n(text.begin(), n, out);
    out[n] = 0;
  }

  std::vector<Image> pictures_;  // first of all, as the letters add to it
  Letters title_, menu_;
  std::unique_ptr<hud::cHUDAppMan> app_;
  std::unique_ptr<c1PTrackLoad> screen_;
  std::vector<HudQuad> quads_;
  ea::Fonts fonts_ = ea::Fonts::Vectorized;
};

}  // namespace

std::unique_ptr<LoadingScreen> MakeLoadingScreen(const std::string& filesDir, const LoadingEvent& event, std::string* error) {
  auto screen = std::make_unique<Loading>(filesDir);
  if (!screen->Load(filesDir, event, error)) return nullptr;
  return screen;
}

}  // namespace ssx::online::tricky
