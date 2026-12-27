// Copied from SSX (2000)'s decomp (ui/hudoverlay.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD1_HUDOVERLAY_H
#define HUD1_HUDOVERLAY_H

#include "hudworld.h"

namespace ssx::online::ssx1::hud {
// Descriptive names (Tricky's, whose bits differ): the parts of the HUD, a bit for each (cHUDOverlay::ShownParts).
enum tHUDPart {
    HUD_RACE_TIME = 0x1,
    HUD_POINTS = 0x8,
    // 0x40: shown with much detail, but nothing is drawn for it
    HUD_FAKIE = 0x80,     // a sign while the rider rides fakie
    HUD_PROGRESS = 0x100, // the bar with the riders, checkpoints and the finish
    HUD_PLACE = 0x200,
    HUD_LAPS_LEFT = 0x400,
    HUD_SPEED = 0x800,
    HUD_METER = 0x1000,        // the boost meter
    HUD_TRICK_POINTS = 0x2000, // the points of the trick that is being done
    HUD_TRICK_NAME = 0x4000,
    HUD_TIMED_RACE = 0x10000, // the only bit set in a timed race; nothing is drawn for it
    HUD_MULTIPLIER = 0x20000,
    HUD_CHECKPOINT = 0x80000,     // the time bonus or the lead at a checkpoint
    HUD_LAST_SECONDS = 0x100000, // the count of the last ten seconds
    HUD_MEDAL = 0x200000,        // the medal so far and the points for the next one

    // The parts that each kind of event adds.
    HUD_RACE_PARTS = HUD_RACE_TIME | HUD_POINTS | HUD_TRICK_POINTS | HUD_CHECKPOINT,
    HUD_SHOWOFF_PARTS = HUD_RACE_PARTS | HUD_MULTIPLIER | HUD_LAST_SECONDS
};

// Descriptive names (Tricky's, whose numbers differ): where the parts of the HUD are drawn (tHUDTable::Entries).
// Nothing draws at 0, 25 and 28.
enum tHUDPlace {
    HUD_AT_PLACE = 1,
    HUD_AT_PLACE_SUFFIX = 2,
    HUD_AT_NUM_RIDERS = 3,
    HUD_AT_PROGRESS_LINE = 4, // the line beside the bar with the progress, in two halves
    HUD_AT_PROGRESS_OTHER_LINE = 5,
    HUD_AT_PROGRESS = 6,
    HUD_AT_FAKIE = 7,
    HUD_AT_CHECKPOINT = 8,
    HUD_AT_METER_SECTION_LOW = 9, // these up to the sparks are from the meter's place
    HUD_AT_METER_SECTION_MEDIUM = 10,
    HUD_AT_METER_SECTION_HIGH = 11,
    HUD_AT_METER_TOP = 12,
    HUD_AT_METER_LINE = 13,
    HUD_AT_METER_OTHER_LINE = 14,
    HUD_AT_SPARK_0 = 15,
    HUD_AT_SPARK_1 = 16,
    HUD_AT_SPARK_2 = 17,
    HUD_AT_SPARK_3 = 18,
    HUD_AT_SPARK_4 = 19,
    HUD_AT_METER = 20,
    HUD_AT_TRICK_POINTS = 21,
    HUD_AT_MULTIPLIER = 22,
    HUD_AT_POINTS = 23,
    HUD_AT_TRICK_NAME = 24,
    HUD_AT_RACE_TIME = 26,
    HUD_AT_SPEED = 27,
    HUD_AT_LAPS_LEFT = 29,
    HUD_AT_MEDAL = 30,
    HUD_AT_MEDAL_NAME = 31,
    HUD_AT_FIRST_GOAL = 32,
    HUD_AT_NEXT_GOAL = 33,
    HUD_AT_LAST_SECONDS = 34,
    HUD_AT_TRICK_PICTURE = 35, // the picture for a special grab or certain flips
    NUM_HUD_PLACES = 36
};

// Descriptive names (Tricky's): the tables of gHUDLayouts. The screen is one view, or two side by side.
enum tHUDLayout {
    HUD_LAYOUT_FULL = 0,
    HUD_LAYOUT_LEFT = 1,
    HUD_LAYOUT_RIGHT = 2,
};

// Descriptive names (after Tricky's, whose numbers differ): the draw layers of the HUD.
enum tHUDLayer {
    HUD_LAYER_LINES = 4,
    HUD_LAYER_PICTURES = 5,
    HUD_LAYER_TEXT = 5,
    HUD_LAYER_MARKERS = 5,
    HUD_LAYER_METER = 6,
    HUD_LAYER_COMPUTERS = 6, // on the bar with the progress
    HUD_LAYER_PLAYERS = 7,
    HUD_LAYER_SPARKS = 7,
    HUD_LAYER_OWN_MARKER = 8
};

// Descriptive names (Tricky's): the medal so far in a showoff (tHUDRider::Medal).
enum tHUDMedal {
    kHUDMedal_None = 0,
    kHUDMedal_Bronze = 1,
    kHUDMedal_Silver = 2,
    kHUDMedal_Gold = 3
};

// Descriptive names (Tricky's): the marks on the bar with the riders' progress (cHUDOverlay::MarkerTypes).
enum tHUDMarker { MARKER_NONE = -1, MARKER_CHECKPOINT = 0, MARKER_FINISH = 1, MARKER_LAP = 2 };

// Descriptive names (Tricky's): how many pieces the boost meter has, and how many marks the bar can have.
enum { NUM_HUD_METER_PARTS = 14, MAX_HUD_MARKERS = 25 };

// Where and how one part of the HUD is drawn. Size 0x14, descriptive names (Tricky's).
struct tHUDEntry {
    float X;
    float Y;
    int Flags; // ePictureFlags; for HUD_AT_TRICK_NAME tWrappedTextFlags
    float ScaleX;
    float ScaleY;
};

// How a piece of the boost meter is drawn for a rider (descriptive names, Tricky's).
struct tHUDMeterPartState {
    float Scale;
    int IsLit;
};

// What the display keeps for each rider. Size 0x124.
struct tHUDRider {
    float LeadTime; // descriptive name
    int CountedPoints; // the score shown; descriptive name
    int TrickPoints; // descriptive name
    tHUDMeterPartState MeterParts[NUM_HUD_METER_PARTS]; // descriptive name
    float Boost; // descriptive name
    float TrickPower; // descriptive name
    float PointsScale; // descriptive name
    float LandingTime; // descriptive name
    int IsFast; // descriptive name
    float SpeedBounceTime; // descriptive name
    int Medal; // a tHUDMedal; descriptive name
    float MedalBounceTime; // descriptive name
    int WipeoutFrames; // descriptive name
    int WipeoutBlink; // descriptive name
    int IsFakie; // descriptive name
    float RiderDistances[kMaxHUDRiders]; // one for each rider; descriptive name
    float MarkerDistances[MAX_HUD_MARKERS];
};

// One layout (the screen whole, and each half of a split one). Size 0x2D0.
struct tHUDTable {
    tHUDEntry Entries[NUM_HUD_PLACES];
};

class cHUDOverlay : public cScreenOverlay {
public:
    // ONLINE: where the race's time ends and at what size it is, for what is said beside it; 0 while it isn't shown.
    float TimeEnd = 0.0f, TimeTop = 0.0f, TimeScale = 0.0f;

    cHUDOverlay();
    virtual void renderBack(); // draws
    virtual void renderFront(); // draws the second layer
    virtual void updateOverlay(); // the update
    virtual void onShow(int arg);

    void findTrackMarkers();
    bool hasMarkerNear(float position, int type); // whether a marker of this type is within 500 units
    void chooseShownParts();
    void drawPictures(int view, float top, float left, float width, float height);
    void drawText(int view, float top, float left, float width, float height);
    tHUDEntry hudEntry(int n) const;
    float getBounceOffset(float time, float scale); // a bounce that dies out

    // ONLINE: the one layout that a screen of one view has.
    tHUDTable gHUDLayouts[1] = {};
    int gHUDLayout = HUD_LAYOUT_FULL;

    int NumMarkers = 0;
    float MarkerPositions[MAX_HUD_MARKERS];
    int MarkerTypes[MAX_HUD_MARKERS]; // tHUDMarker
    int MedalScores[3] = {}; // the points for gold, silver and bronze; descriptive name
    unsigned int ShownParts; // tHUDPart: one of the three below; descriptive name
    unsigned int MediumDetailParts; // the parts for each detail that the pause menu offers;
    unsigned int HighDetailParts; // descriptive names
    unsigned int LowDetailParts;
    tHUDRider Riders[1] = {};
    float LastTime; // the race time at the last update, for the count of the last ten seconds; descriptive name
};
} // namespace ssx::online::ssx1::hud

#endif
