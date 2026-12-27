// Copied from SSX Tricky's decomp (ui/hudoverlay.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD_HUDOVERLAY_H
#define HUD_HUDOVERLAY_H

#include "hudworld.h"

namespace ssx::online::tricky::hud {

// Descriptive names: the parts of the HUD, a bit for each (cHUDOverlay::ShownParts).
enum tHUDPart {
    HUD_RACE_TIME = 0x1,
    HUD_POINTS = 0x8,
    HUD_FAKIE = 0x80, // a sign while the rider rides fakie
    HUD_PROGRESS = 0x100, // the bar with the riders, checkpoints and the finish
    HUD_PLACE = 0x200,
    HUD_LAPS_LEFT = 0x400,
    HUD_SPEED = 0x800,
    HUD_METER = 0x1000, // the boost meter
    HUD_UBER_ICON = 0x2000, // the picture above the meter that rises in the uber time
    HUD_METER_SPARKS = 0x4000, // what flies off the meter after a landing
    HUD_UBER_LETTERS = 0x8000, // the six letters of TRICKY
    HUD_TRICK_POINTS = 0x10000, // the points of the trick that is being done
    HUD_TRICK_NAME = 0x20000,
    HUD_DEMO = 0x80000, // the only bit set in the demo mode; nothing is drawn for it
    HUD_MULTIPLIER = 0x100000,
    HUD_CHECKPOINT = 0x400000, // the time bonus or the lead at a checkpoint
    HUD_LAST_SECONDS = 0x800000, // the count of the last ten seconds
    HUD_MEDAL = 0x1000000, // the medal so far and the points for the next one
    HUD_TRICK_POINTS_BOX = 0x2000000, // the coloured box around the trick's points
    HUD_COMBO_BONUS = 0x4000000,
    HUD_AIR_BONUS = 0x8000000,
    HUD_KNOCKDOWN = 0x10000000,
    HUD_TIME_TO_BEAT = 0x20000000,
    HUD_TRICK_GOAL = 0x40000000, // the sign for a trick goal that is met

    // The parts that each kind of event adds.
    HUD_RACE_PARTS = HUD_RACE_TIME | HUD_POINTS | HUD_TRICK_POINTS | HUD_CHECKPOINT | HUD_COMBO_BONUS | HUD_AIR_BONUS |
                     HUD_KNOCKDOWN,
    HUD_SHOWOFF_PARTS = HUD_RACE_PARTS | HUD_MULTIPLIER | HUD_LAST_SECONDS,
};

// Descriptive names: where the parts of the HUD are drawn (tHUDTable::Entries). Nothing draws at the other places.
enum tHUDPlace {
    HUD_AT_PLACE = 1,
    HUD_AT_PLACE_SUFFIX = 2,
    HUD_AT_NUM_RIDERS = 3,
    HUD_AT_POINTS = 4,
    HUD_AT_RACE_TIME = 5,
    HUD_AT_SPEED = 6,
    HUD_AT_PROGRESS = 7,
    HUD_AT_PROGRESS_BAR = 8,
    HUD_AT_PROGRESS_TOP = 9,
    HUD_AT_PROGRESS_MIDDLE = 10,
    HUD_AT_PROGRESS_BOTTOM = 11,
    HUD_AT_FAKIE = 12,
    HUD_AT_CHECKPOINT = 13,
    HUD_AT_METER = 14,
    HUD_AT_METER_FRAME = 15,
    HUD_AT_METER_SPARKS = 16,
    HUD_AT_SPARK_0 = 17,
    HUD_AT_SPARK_1 = 18,
    HUD_AT_SPARK_2 = 19,
    HUD_AT_SPARK_3 = 20,
    HUD_AT_SPARK_4 = 21,
    HUD_AT_UBER_ICON = 22,
    HUD_AT_UBER_LETTERS = 23,
    HUD_AT_LETTER_T = 24,
    HUD_AT_LETTER_R = 25,
    HUD_AT_LETTER_I = 26,
    HUD_AT_LETTER_C = 27,
    HUD_AT_LETTER_K = 28,
    HUD_AT_LETTER_Y = 29,
    HUD_AT_TRICK_POINTS = 30,
    HUD_AT_MULTIPLIER = 31,
    HUD_AT_TRICK_NAME = 32,
    HUD_AT_LAPS_LEFT = 35,
    HUD_AT_MEDAL = 36,
    HUD_AT_MEDAL_NAME = 37,
    HUD_AT_FIRST_GOAL = 38,
    HUD_AT_NEXT_GOAL = 39,
    HUD_AT_LAST_SECONDS = 40,
    HUD_AT_COMBO = 41,
    HUD_AT_TIME_TO_BEAT = 51,
    HUD_AT_TRICK_GOAL = 52,
    NUM_HUD_PLACES = 53,
};

// Descriptive names: the tables of gHUDLayouts. The screen is one view, or two side by side.
enum tHUDLayout {
    HUD_LAYOUT_FULL = 0,
    HUD_LAYOUT_LEFT = 1,
    HUD_LAYOUT_RIGHT = 2,
};

// Descriptive names: the draw layers of the HUD.
enum tHUDLayer {
    HUD_LAYER_PICTURES = 6,
    HUD_LAYER_TEXT = 7,
    HUD_LAYER_MARKERS = 7,
    HUD_LAYER_TRICK_GOAL = 7,
    HUD_LAYER_METER = 8,
    HUD_LAYER_RIDERS = 8, // the computer's, on the bar with the progress
    HUD_LAYER_PLAYERS = 9,
    HUD_LAYER_PROGRESS_BAR = 10,
};

// Descriptive names: the medal so far in a showoff (tHUDRider::Medal). Not in tMedal's order.
enum tHUDMedal {
    kHUDMedal_None = 0,
    kHUDMedal_Bronze = 1,
    kHUDMedal_Silver = 2,
    kHUDMedal_Gold = 3,
};

// Descriptive names: how many parts the boost meter has, and how many marks the bar with the progress can have.
enum { NUM_HUD_METER_PARTS = 14, MAX_HUD_MARKERS = 25 };

// Descriptive names: the marks on the bar with the riders' progress (cHUDOverlay::MarkerTypes).
enum tHUDMarker {
    MARKER_NONE = -1,
    MARKER_CHECKPOINT,
    MARKER_FINISH,
    MARKER_LAP,
};

// Where and how one part of the HUD is drawn. Descriptive names.
struct tHUDEntry {
    /* 0x00 */ float X;
    /* 0x04 */ float Y;
    /* 0x08 */ int Flags; // ePictureFlags; for HUD_AT_TRICK_NAME tWrappedTextFlags
    /* 0x0C */ float ScaleX;
    /* 0x10 */ float ScaleY;
};

// A colour of the scores and the points it starts at. Descriptive names.
struct tScoreColour {
    /* 0x00 */ float Points;
    // The channels, alpha first. Not a tARGB: its constructor would set the table up when the game starts.
    /* 0x04 */ float A;
    /* 0x08 */ float R;
    /* 0x0C */ float G;
    /* 0x10 */ float B;
};
// Descriptive name: The colour of a score, by the points it reaches (6 entries).
extern tScoreColour kScoreColours[6];

struct tHUDTable {
    /* 0x000 */ tHUDEntry Entries[NUM_HUD_PLACES];
};

// A part of the boost meter. Descriptive names.
struct tHUDMeterPart {
    /* 0x00 */ float EmptyScale;
    /* 0x04 */ float FullScale;
    /* 0x08 */ int Picture; // when it is lit
    /* 0x0C */ float X;     // from the meter's place
    /* 0x10 */ float Y;
};

// One of the six letters of TRICKY: its place (tHUDPlace) and its two pictures. Descriptive names.
struct tHUDLetter {
    /* 0x0 */ int Entry;
    /* 0x4 */ int OffShape;
    /* 0x8 */ int OnShape;
};

// How a part of the boost meter is drawn for a rider. Descriptive names.
struct tHUDMeterPartState {
    /* 0x0 */ float Scale;
    /* 0x4 */ int IsLit;
};

// What the HUD keeps for each rider with a view. Descriptive name.
struct tHUDRider {
    // Descriptive name: how long the rider has been first, 1 after three seconds; nothing reads it.
    /* 0x000 */ float LeadTime;
    // Descriptive name: the points of the trick, counting up 50 at a time.
    /* 0x004 */ int CountedPoints;
    // Descriptive name: the points of the trick that is being done.
    /* 0x008 */ int TrickPoints;
    // Descriptive name: the parts of the boost meter.
    /* 0x00C */ tHUDMeterPartState MeterParts[NUM_HUD_METER_PARTS];
    // Descriptive name: the boost that the meter shows; it follows the rider's.
    /* 0x07C */ float Boost;
    // Descriptive name: the boost that the trick will give, as the meter shows it.
    /* 0x080 */ float TrickPower;
    // Descriptive name: how much larger the points are after a landing.
    /* 0x084 */ float PointsScale;
    // Descriptive name: how far the show of a landing is, 0 to 1.
    /* 0x088 */ float LandingTime;
    // Descriptive name: whether the rider goes at 119.5 km/h or more.
    /* 0x08C */ bool IsFast;
    // Descriptive name: how far the bounce of the speed is, 0 to 1.
    /* 0x090 */ float SpeedBounceTime;
    // Descriptive name: the medal so far (tHUDMedal).
    /* 0x094 */ int Medal;
    // Descriptive name: how far the bounce of a new medal is, 0 to 1.
    /* 0x098 */ float MedalBounceTime;
    // Descriptive name: the frames of the wipeout, from 0 again after 54.
    /* 0x09C */ int WipeoutFrames;
    // Descriptive name: on for the last 35 of the 54 frames; nothing reads it.
    /* 0x0A0 */ int WipeoutBlink;
    // Descriptive name: whether the rider rides fakie.
    /* 0x0A4 */ bool IsFakie;
    // Descriptive name: whether the picture above the meter has been drawn.
    /* 0x0A8 */ bool ShowsUberIcon;
    // Descriptive name: how high the picture above the meter has risen.
    /* 0x0AC */ float UberIconHeight;
    // Descriptive name: how the picture above the meter is turned.
    /* 0x0B0 */ float UberIconSpin;
    // Descriptive name: the index of the colour of the trick's points, -1 for none.
    /* 0x0B4 */ int PointsColour;
    // Descriptive name: how much larger the trick's points are after they change their colour.
    /* 0x0B8 */ float PointsGrowth;
    // Descriptive name: the tick at which they started to grow.
    /* 0x0BC */ float PointsGrowthStart;
    // Descriptive name: whether the letters are drawn.
    /* 0x0C0 */ bool ShowsUberLetters;
    // Descriptive name: how far each rider is behind this one.
    /* 0x0C4 */ float RiderDistances[kMaxHUDRiders]; // ONLINE: 6 in the game
    // Descriptive name: how far each of the overlay's markers is ahead.
    /* 0x0DC */ float MarkerDistances[MAX_HUD_MARKERS];
};

// What a player sees during a race: place, points, speed, boost and the rest. The HUD of two players is split.
class cHUDOverlay : public cScreenOverlay {
public:
    // ONLINE: where the race's time ends and at what size it is, for what is said beside it; 0 while it isn't shown.
    float TimeEnd = 0.0f, TimeTop = 0.0f, TimeScale = 0.0f;

    cHUDOverlay();
    virtual ~cHUDOverlay() {}
    // Descriptive name: Draws the overlay's back layer.
    virtual void renderBack();
    // Descriptive name: Draws the overlay's front layer.
    virtual void renderFront();
    // Descriptive name: Updates the overlay each frame.
    virtual void updateOverlay();
    // Descriptive name: Sets the overlay up when it's shown in a view, or in all with -1.
    virtual void onShow(int view);
    // ONLINE: forgets what was on it.
    void restart() { findTrackMarkers(); }

    // Descriptive name: Finds the markers of the track.
    void findTrackMarkers();
    // Descriptive name: whether a marker of this type is within 500 units of a position.
    bool hasMarkerNear(float position, int type);
    // Descriptive name: picks the parts to show by the HUD's detail.
    void chooseShownParts();
    // Descriptive name: Draws the pictures of a player's display.
    void drawPictures(int index, float top, float left, float width, float height);
    // Descriptive name: Draws the text of a player's display.
    void drawText(int index, float top, float left, float width, float height);
    // Descriptive name: an offset that swings and dies out.
    float getBounceOffset(float time, float scale);

    // Descriptive name: Returns where a part of the display is drawn.
    // PORT: the entry moved out to the side of a picture wider than 4:3 (portHUDEntry in hudoverlay.cpp).
    tHUDEntry* getEntry(int index) { return portHUDEntry(gHUDLayout, index); }
    tHUDEntry* portHUDEntry(int layout, int index);
    // Descriptive name: Returns the layout of the display.
    int getLayout() { return gHUDLayout; }
    // Descriptive name: Sets the layout of the display.
    void setLayout(int index) { gHUDLayout = index; }

    // ONLINE: variables of ui/overlayman.cpp and of portHUDEntry.
    // Descriptive name: The places of the HUD's parts, one table for each layout.
    tHUDTable gHUDLayouts[1] = {};
    // Descriptive name: The layout of the HUD in use.
    int gHUDLayout = 0;
    tHUDEntry Moved[NUM_HUD_PLACES] = {};

    /* 0x02C */ int NumMarkers = 0;
    /* 0x030 */ float MarkerPositions[MAX_HUD_MARKERS];
    /* 0x094 */ int MarkerTypes[MAX_HUD_MARKERS];
    // Descriptive name: the points for gold, silver and bronze on this course.
    /* 0x0F8 */ int MedalPoints[3];
    // Descriptive name: the parts that are shown now, one bit for each (tHUDPart).
    /* 0x104 */ unsigned int ShownParts;
    // Descriptive name: the parts shown with the HUD's detail at medium.
    /* 0x108 */ unsigned int MediumParts;
    // Descriptive name: the parts shown with the HUD's detail at high.
    /* 0x10C */ unsigned int HighParts;
    // Descriptive name: the parts shown with the HUD's detail at low.
    /* 0x110 */ unsigned int LowParts;
    /* 0x114 */ tHUDRider Riders[1]; // ONLINE: 4 in the game
    // Descriptive name: the race's clock at the last update, in whole seconds.
    /* 0x614 */ float LastTime;
};

// Descriptive name: the colour for a score, and its index: the last one whose points it reaches.
int getScoreColour(int points, tARGB* colour);

} // namespace ssx::online::tricky::hud

#endif /* HUD_HUDOVERLAY_H */
