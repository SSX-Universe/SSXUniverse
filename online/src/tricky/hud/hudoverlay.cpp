// Copied from SSX Tricky's decomp (ui/hudoverlay.cpp): changed only to run in SSX Online (// ONLINE:).
#include "hudoverlay.h"

namespace ssx::online::tricky::hud {

// ONLINE: as wide whatever the time is, so that what stands beside it doesn't jump about.
static const unsigned short* steadyDigits(unsigned short* text)
{
    for (unsigned short* c = text; *c; ++c) {
        if (*c >= '0' && *c <= '9') {
            *c = '0';
        }
    }
    return text;
}
// ui/medalpoints.h
// Descriptive name: sets the points for the gold, silver and bronze medal of a showoff, if it is on this venue's course.
#define SET_MEDAL_POINTS(points, course, venue, gold, silver, bronze) \
    if (course == venue) {                                            \
        points[0] = gold;                                             \
        points[1] = silver;                                           \
        points[2] = bronze;                                           \
    }

// Descriptive name: the 14 parts of the boost meter, from the bottom.
extern tHUDMeterPart gHUDMeterParts[NUM_HUD_METER_PARTS];
// Descriptive name: The HUD's six letters: their entry of the layout and their two pictures.
extern tHUDLetter kHUDLetters[6];

// Descriptive name: the title font.
inline cFont* getFont()
{
    return cAppMan::TheAppMan->TitleFont;
}

// Descriptive name: the colour for a score, and its index: the last one whose points it reaches.
int getScoreColour(int points, tARGB* colour)
{
    int index = 0;
    if (colour != 0) {
        colour->A = kScoreColours[0].A;
        colour->R = kScoreColours[0].R;
        colour->G = kScoreColours[0].G;
        colour->B = kScoreColours[0].B;
    }
    for (int i = 5; i >= 0; i--) {
        if (points >= kScoreColours[i].Points) {
            index = i;
            if (colour != 0) {
                colour->A = kScoreColours[i].A;
                colour->R = kScoreColours[i].R;
                colour->G = kScoreColours[i].G;
                colour->B = kScoreColours[i].B;
            }
            break;
        }
    }
    return index;
}

// The colour at an index, its alpha first.
void getScoreColourAt(int index, tARGB* colour)
{
    colour->A = kScoreColours[index].A;
    colour->R = kScoreColours[index].R;
    colour->G = kScoreColours[index].G;
    colour->B = kScoreColours[index].B;
}

// How far the 3D picture reaches past each side of the 4:3 screen, in the HUD's 640-wide units (games/tricky/port).

// PORT: an entry of a layout as getEntry gives it, with the single view's elements that sit near a side moved out by
// the picture's margin, as SSX 3's port moves its race HUD (portHUDOffset). Only the top-level elements move: the rest
// are offsets from one of them (the meter's frame and sparks, the TRICKY letters, the progress bar's parts). The split
// screen layouts stay as they are, as each view is no wider than its half. At 4:3 the margin is 0 and nothing moves.
tHUDEntry* cHUDOverlay::portHUDEntry(int layout, int index)
{
    tHUDEntry* moved = Moved; // ONLINE: a static in the port
    tHUDEntry* entry = &gHUDLayouts[layout].Entries[index];
    if (layout != 0) {
        return entry;
    }
    float side;
    switch (index) {
    case HUD_AT_PLACE:
    case HUD_AT_PLACE_SUFFIX:
    case HUD_AT_NUM_RIDERS:
    case HUD_AT_RACE_TIME:
    case HUD_AT_SPEED:
    case HUD_AT_PROGRESS:
    case HUD_AT_MEDAL:
    case HUD_AT_MEDAL_NAME:
    case HUD_AT_FIRST_GOAL:
    case HUD_AT_NEXT_GOAL:
    case HUD_AT_TRICK_GOAL:
        side = -1.0f;
        break;
    case HUD_AT_POINTS:
    case HUD_AT_FAKIE:
    case HUD_AT_METER:
        side = 1.0f;
        break;
    default:
        return entry;
    }
    moved[index] = *entry;
    moved[index].X += side * port_ui_margin();
    return &moved[index];
}

cHUDOverlay::cHUDOverlay()
{
    // The parts of the boost meter from the bottom: 18 from one to the next, 28 where the colour changes.
    gHUDMeterParts[0].Picture = PICTURE_METER_YELLOW;
    gHUDMeterParts[0].Y = 288.0f;
    float position = 1.0f / 14.0f;
    for (int i = 1; i < NUM_HUD_METER_PARTS; i++) {
        float next = position + 1.0f / 14.0f;
        if (next >= kBoostLevelHigh) {
            gHUDMeterParts[i].Picture = PICTURE_METER_RED;
            if (position >= kBoostLevelHigh) {
                gHUDMeterParts[i].Y = gHUDMeterParts[i - 1].Y - 18.0f;
            } else {
                gHUDMeterParts[i].Y = gHUDMeterParts[i - 1].Y - 28.0f;
            }
        } else if (next >= kBoostLevelMedium) {
            gHUDMeterParts[i].Picture = PICTURE_METER_ORANGE;
            if (position >= kBoostLevelMedium) {
                gHUDMeterParts[i].Y = gHUDMeterParts[i - 1].Y - 18.0f;
            } else {
                gHUDMeterParts[i].Y = gHUDMeterParts[i - 1].Y - 28.0f;
            }
        } else {
            gHUDMeterParts[i].Picture = PICTURE_METER_YELLOW;
            gHUDMeterParts[i].Y = gHUDMeterParts[i - 1].Y - 18.0f;
        }
        position = next;
    }
    findTrackMarkers();
    LastTime = cAppMan::TheAppMan->Game->AI->SecondsLeft;
    // For each part: x, y, how it is drawn (ePictureFlags), and the scale across and down. Nothing draws at the places
    // that are given by number.
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[0] = tHUDEntry{320.0f, 240.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_PLACE] = tHUDEntry{66.0f, 27.0f, 0x8, 1.9f, 2.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_PLACE_SUFFIX] = tHUDEntry{71.0f, 30.0f, 0x0, 0.7f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_NUM_RIDERS] = tHUDEntry{66.0f, 49.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_POINTS] = tHUDEntry{620.0f, 24.0f, 0x8, 1.1f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_RACE_TIME] = tHUDEntry{26.0f, 460.0f, 0x0, 0.9f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_SPEED] = tHUDEntry{90.0f, 430.0f, 0x0, 0.9f, 0.7f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_PROGRESS] = tHUDEntry{55.0f, 90.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_PROGRESS_BAR] = tHUDEntry{0.0f, 150.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_PROGRESS_TOP] = tHUDEntry{0.0f, 0.0f, 0x20, 0.75f, 0.75f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_PROGRESS_MIDDLE] = tHUDEntry{0.0f, 18.0f, 0x20, 1.0f, 264.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_PROGRESS_BOTTOM] = tHUDEntry{0.0f, 282.0f, 0x23, 0.75f, 0.75f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_FAKIE] = tHUDEntry{570.0f, 450.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_CHECKPOINT] = tHUDEntry{320.0f, 45.0f, 0xE0, 0.9f, 0.9f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_METER] = tHUDEntry{570.0f, 140.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_METER_FRAME] = tHUDEntry{0.0f, 34.0f, 0x20, 1.0f, 254.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_METER_SPARKS] = tHUDEntry{-45.0f, 0.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_SPARK_0] = tHUDEntry{0.0f, 0.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_SPARK_1] = tHUDEntry{21.0f, -8.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_SPARK_2] = tHUDEntry{38.0f, -10.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_SPARK_3] = tHUDEntry{50.0f, -6.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_SPARK_4] = tHUDEntry{61.0f, 4.0f, 0x0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_UBER_ICON] = tHUDEntry{0.0f, 10.0f, 0x60, 1.25f, 1.25f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_UBER_LETTERS] = tHUDEntry{0.0f, 5.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LETTER_T] = tHUDEntry{-42.0f, -25.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LETTER_R] = tHUDEntry{-27.0f, -35.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LETTER_I] = tHUDEntry{-13.0f, -43.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LETTER_C] = tHUDEntry{2.0f, -42.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LETTER_K] = tHUDEntry{20.0f, -41.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LETTER_Y] = tHUDEntry{35.0f, -24.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_TRICK_POINTS] = tHUDEntry{320.0f, 80.0f, 0xA0, 0.75f, 1.4f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_MULTIPLIER] = tHUDEntry{320.0f, 110.0f, 0x60, 1.9f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_TRICK_NAME] = tHUDEntry{320.0f, 38.0f, 0x3, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[33] = tHUDEntry{320.0f, 38.0f, 0xE0, 1.0f, 1.3f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[34] = tHUDEntry{320.0f, 240.0f, 0x60, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LAPS_LEFT] = tHUDEntry{320.0f, 160.0f, 0x60, 2.0f, 1.3f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_MEDAL] = tHUDEntry{40.0f, 46.0f, 0x60, 0.7f, 0.7f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_MEDAL_NAME] = tHUDEntry{70.0f, 50.0f, 0x60, 0.9f, 0.6f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_FIRST_GOAL] = tHUDEntry{30.0f, 46.0f, 0x0, 0.6f, 0.8f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_NEXT_GOAL] = tHUDEntry{70.0f, 46.0f, 0x0, 0.6f, 0.8f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_LAST_SECONDS] = tHUDEntry{320.0f, 240.0f, 0xE0, 2.0f, 1.8f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_COMBO] = tHUDEntry{320.0f, 240.0f, 0xE0, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[42] = tHUDEntry{210.0f, 440.0f, 0x0, 0.7f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[43] = tHUDEntry{0.0f, 0.0f, 0x40, 1.7f, 0.4f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[44] = tHUDEntry{65.0f, 0.0f, 0x40, 2.2f, 0.4f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[45] = tHUDEntry{171.0f, 0.0f, 0x40, 1.7f, 0.4f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[46] = tHUDEntry{180.0f, 140.0f, 0x60, 2.0f, 2.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[47] = tHUDEntry{320.0f, 140.0f, 0x60, 2.0f, 2.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[48] = tHUDEntry{460.0f, 140.0f, 0x60, 2.0f, 2.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[49] = tHUDEntry{250.0f, 140.0f, 0x60, 2.0f, 2.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[50] = tHUDEntry{390.0f, 140.0f, 0x60, 2.0f, 2.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_TIME_TO_BEAT] = tHUDEntry{247.0f, 120.0f, 0x0, 1.2f, 1.2f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[HUD_AT_TRICK_GOAL] = tHUDEntry{110.0f, 365.0f, 0x0, 0.6f, 0.6f};
    // ONLINE: there is always one view, so the layouts for two are left out.
    // The points for the medals. Pipedream needs more than any other course.
    int course = gGameData.getRoster()->getCourse();
    int mode = gGameData.getRoster()->getMode();
    MedalPoints[0] = MedalPoints[1] = MedalPoints[2] = 0; // ONLINE: no medals on another game's course
    if (mode == kGameModePracticeShowoff && course == kVenuePipedream) {
        MedalPoints[0] = 800000;
        MedalPoints[1] = 500000;
        MedalPoints[2] = 250000;
    } else if (course == kVenueUntracked) {
        MedalPoints[0] = kUntrackedGold;
        MedalPoints[1] = kUntrackedSilver;
        MedalPoints[2] = kUntrackedBronze;
    } else {
        SET_MEDAL_POINTS(MedalPoints, course, kVenueGaribaldi, 55000, 40000, 25000)
        SET_MEDAL_POINTS(MedalPoints, course, kVenueSnowdream, 95000, 65000, 35000)
        SET_MEDAL_POINTS(MedalPoints, course, kVenueElysiumAlps, 225000, 150000, 75000)
        SET_MEDAL_POINTS(MedalPoints, course, kVenueMesablanca, 225000, 150000, 75000)
        SET_MEDAL_POINTS(MedalPoints, course, kVenueMerquryCity, 275000, 175000, 125000)
        SET_MEDAL_POINTS(MedalPoints, course, kVenueTokyoMegaplex, 350000, 225000, 100000)
        SET_MEDAL_POINTS(MedalPoints, course, kVenueAlohaIceJam, 175000, 115000, 75000)
        SET_MEDAL_POINTS(MedalPoints, course, kVenueAlaska, 500000, 300000, 150000)
    }
    // What each detail of the HUD shows: the same everywhere at first, then by the course, the number of riders and
    // the kind of event.
    int raceCourse = gGameData.getRoster()->getCourse();
    MediumParts = HUD_METER | HUD_UBER_ICON | HUD_UBER_LETTERS;
    // Nothing reads 0x40.
    HighParts = 0x40 | HUD_FAKIE | HUD_PROGRESS | HUD_SPEED | HUD_METER | HUD_UBER_ICON | HUD_UBER_LETTERS |
                HUD_TRICK_NAME | HUD_TRICK_GOAL;
    ShownParts = 0;
    LowParts = 0;
    if (gGameData.Roster.HasLaps) {
        MediumParts = HUD_LAPS_LEFT | HUD_METER | HUD_UBER_ICON | HUD_UBER_LETTERS;
        HighParts = 0x40 | HUD_FAKIE | HUD_PROGRESS | HUD_LAPS_LEFT | HUD_SPEED | HUD_METER | HUD_UBER_ICON |
                    HUD_UBER_LETTERS | HUD_TRICK_NAME | HUD_TRICK_GOAL;
    }
    if (gGameData.Roster.Count >= 2) {
        MediumParts |= HUD_PLACE;
        HighParts |= HUD_PROGRESS | HUD_PLACE;
    }
    int raceMode = gGameData.getRoster()->getMode();
    if (raceMode == kGameModeLesson) {
        MediumParts &= ~HUD_TRICK_GOAL;
        HighParts &= ~HUD_TRICK_GOAL;
    }
    switch (raceMode) {
    case kGameModePracticeKnockdown: // ONLINE: the clock, and the words for who was knocked down
        LowParts |= HUD_RACE_TIME | HUD_KNOCKDOWN;
        MediumParts |= HUD_RACE_TIME | HUD_CHECKPOINT | HUD_KNOCKDOWN;
        HighParts |= HUD_RACE_TIME | HUD_CHECKPOINT | HUD_KNOCKDOWN;
        break;
    case kGameModePracticeFreeride:
    case kGameModeLesson:
        LowParts &= ~(HUD_PROGRESS | HUD_PLACE);
        MediumParts &= ~(HUD_PROGRESS | HUD_PLACE);
        HighParts &= ~(HUD_PROGRESS | HUD_PLACE);
        MediumParts |= HUD_KNOCKDOWN;
        HighParts |= HUD_KNOCKDOWN;
        break;
    case kGameModePracticeRace:
    case kGameModeCircuitRace:
    case kGameModeTest:
        MediumParts |= HUD_RACE_PARTS;
        HighParts |= HUD_RACE_PARTS;
        break;
    case kGameModePracticeTimedRace:
        MediumParts |= HUD_KNOCKDOWN | HUD_TIME_TO_BEAT | HUD_CHECKPOINT; // ONLINE: HUD_CHECKPOINT
        HighParts |= HUD_KNOCKDOWN | HUD_TIME_TO_BEAT | HUD_CHECKPOINT;
        MediumParts &= ~HUD_PROGRESS;
        HighParts &= ~HUD_PROGRESS;
        break;
    case kGameModePracticeShowoff:
    case kGameModeCircuitShowoff:
        MediumParts |= HUD_SHOWOFF_PARTS;
        if (gGameData.Roster.Count >= 2 || !MedalPoints[0]) { // ONLINE: any number of others counts as two players
            HighParts |= HUD_SHOWOFF_PARTS;
        } else {
            HighParts |= HUD_SHOWOFF_PARTS | HUD_MEDAL;
        }
        break;
    case kGameModeDemo:
        LowParts = HUD_DEMO;
        MediumParts = HUD_DEMO;
        HighParts = HUD_DEMO;
        break;
    }
    if (gGameData.Roster.NoPoints) { // ONLINE: what a timed race leaves out, with others as well
        const unsigned int points = HUD_POINTS | HUD_TRICK_POINTS | HUD_COMBO_BONUS | HUD_AIR_BONUS;
        MediumParts &= ~points;
        HighParts &= ~points;
    }
    MediumParts |= HUD_TRICK_POINTS_BOX;
    HighParts |= HUD_TRICK_POINTS_BOX;
    LowParts |= HUD_TRICK_POINTS_BOX;
}

// ONLINE: how far the place's suffix and the number of riders move aside for a place of more than the game's one digit,
// which would go off the picture's left side otherwise.
static float roomForPlace(int place)
{
    return place > 99 ? 60.0f : place > 9 ? 26.0f : 0.0f;
}

void cHUDOverlay::onShow(int view)
{
    findTrackMarkers();
}

void cHUDOverlay::findTrackMarkers()
{
    NumMarkers = 0;
    for (int i = 0; i < MAX_HUD_MARKERS; i++) {
        MarkerPositions[i] = 0.0f;
        MarkerTypes[i] = MARKER_NONE;
    }
    // A marker's position is the distance left there, so the finish is at 0.
    NumMarkers = 1;
    MarkerTypes[0] = MARKER_FINISH;
    MarkerPositions[0] = 0.0f;
    int count = 1;
    // The checkpoints and laps from the events of all paths. Tokyo Megaplex has three laps, so its markers come again
    // in each of them.
    for (int i = 0; i < gPaths.getNumTrackPaths(); i++) {
        cEventPath* path = &gPaths.TrackPaths[i];
        float length = path->BaseDistanceLeft;
        tPathEventNode* event = path->Events;
        for (int j = 0; j < path->NumEvents; j++, event++) {
            switch (event->Type) {
            case PE_Checkpoint:
                if (gGameData.Roster.HasLaps) {
                    float lapLength = gPaths.getMainPath()->BaseDistanceLeft;
                    for (int lap = 0; lap < 3; lap++) {
                        float position = length - event->ParamStart + lap * lapLength;
                        if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_CHECKPOINT)) { // ONLINE: checked
                            MarkerTypes[count] = MARKER_CHECKPOINT;
                            MarkerPositions[count] = position;
                            count++;
                        }
                    }
                } else {
                    float position = length - event->ParamStart;
                    if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_CHECKPOINT)) { // ONLINE: checked
                        MarkerTypes[count] = MARKER_CHECKPOINT;
                        MarkerPositions[count] = position;
                        count++;
                    }
                }
                break;
            case PE_Lap:
                if (gGameData.Roster.HasLaps) {
                    float lapLength = gPaths.getMainPath()->BaseDistanceLeft;
                    for (int lap = 1; lap < 3; lap++) {
                        float position = length - event->ParamStart + lap * lapLength;
                        if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_LAP)) { // ONLINE: checked
                            MarkerTypes[count] = MARKER_LAP;
                            MarkerPositions[count] = position;
                            count++;
                        }
                    }
                } else {
                    float position = length - event->ParamStart;
                    if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_LAP)) { // ONLINE: checked
                        MarkerTypes[count] = MARKER_LAP;
                        MarkerPositions[count] = position;
                        count++;
                    }
                }
                break;
            }
        }
    }
    NumMarkers = count;
    // Nothing is shown yet for the riders.
    for (int i = 0; i < 1; i++) { // ONLINE: 4 views in the game
        tHUDRider* rider = &Riders[i];
        cBoarder* boarder = (&cAppMan::TheAppMan->Game->Views[i])->Boarder;
        if (boarder) {
            rider->Boost = 0.0f;
            rider->TrickPower = 0.0f;
            for (int j = 0; j < NUM_HUD_METER_PARTS; j++) {
                rider->MeterParts[j].IsLit = 0;
                rider->MeterParts[j].Scale = gHUDMeterParts[j].EmptyScale;
            }
            rider->WipeoutFrames = 0;
            rider->Medal = kHUDMedal_None;
            rider->WipeoutBlink = 0;
            rider->LeadTime = 1.0f;
            rider->PointsScale = 1.0f;
            rider->IsFast = false;
            rider->SpeedBounceTime = 0.0f;
            rider->MedalBounceTime = 0.0f;
            rider->LandingTime = 0.0f;
            rider->IsFakie = false;
            rider->ShowsUberIcon = false;
            rider->UberIconHeight = 0.0f;
            rider->UberIconSpin = 1.0f;
            rider->PointsColour = -1;
            rider->PointsGrowth = 0.0f;
            rider->PointsGrowthStart = 1.0f;
            rider->ShowsUberLetters = false;
            for (int j = 0; j < cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated; j++) {
                rider->RiderDistances[j] = 0.0f;
            }
            for (int j = 0; j < MAX_HUD_MARKERS; j++) {
                rider->MarkerDistances[j] = MarkerPositions[j] - boarder->getTotalPathDistance();
            }
        }
    }
}

bool cHUDOverlay::hasMarkerNear(float position, int type)
{
    for (int i = 0; i < MAX_HUD_MARKERS; i++) {
        if (MarkerTypes[i] == type) {
            float distance = position - MarkerPositions[i];
            if (EA::Math::fAbs(distance) < 500.0f) {
                return true;
            }
        }
    }
    return false;
}

void cHUDOverlay::chooseShownParts()
{
    if (getHUDDetail(cAppMan::TheAppMan->Game) == HUD_DETAIL_HIGH) {
        ShownParts = HighParts;
    } else if (getHUDDetail(cAppMan::TheAppMan->Game) == HUD_DETAIL_MEDIUM) {
        ShownParts = MediumParts;
    } else {
        ShownParts = LowParts;
    }
}

void cHUDOverlay::updateOverlay()
{
    chooseShownParts();
    if (cAppMan::TheAppMan->Game->OverlayMan->isGamePaused()) {
        cScreenOverlay::updateOverlay();
        return;
    }
    // A showoff counts its last ten seconds with a beep each, as long as somebody is still riding. ONLINE: so does whatever
    // else has an end, and a showoff without one doesn't.
    if (cAppMan::TheAppMan->Game->AI->SecondsLeft >= 0.0f) {
        int last = EA::Math::floatToInt(LastTime);
        int time = EA::Math::floatToInt(cAppMan::TheAppMan->Game->AI->SecondsLeft);
        if (time >= 1 && time <= 10 && time == last - 1) {
            int i = 0;
            do {
                cBoarder* boarder = (&cAppMan::TheAppMan->Game->Views[i])->Boarder;
                if (boarder && boarder->FinishTime < 0) {
                    if (time == 10) {
                        SayTenSecondsLeft(gpBXAudio, boarder);
                    }
                    gpBXAudio->CountdownBeep();
                    break;
                }
                i++;
            } while (i < 1);
        }
    }
    LastTime = EA::Math::floatToInt(cAppMan::TheAppMan->Game->AI->SecondsLeft);
    for (int i = 0; i < 1; i++) { // ONLINE: 4 views in the game
        cBoarder* boarder = (&cAppMan::TheAppMan->Game->Views[i])->Boarder;
        if (boarder) {
            tHUDRider* rider = &Riders[i];
            eControlState state = boarder->ControlState;
            // Whether the rider is down.
            rider->WipeoutFrames = (rider->WipeoutFrames + 1) % 54;
            rider->WipeoutBlink = 0;
            rider->IsFakie = false;
            if (state == CS_Wipeout || boarder->SurfaceType == eST_Reset) {
                if (rider->WipeoutFrames >= 19) {
                    rider->WipeoutBlink = 1;
                }
            } else {
                rider->WipeoutFrames = 0;
            }
            cRiderMetrix& score = boarder->RiderMetrix;
            // The trick's points count up, with a sound at every hundred.
            int points = score.getCurTrickPointsWithMult();
            if (points > 0 && points >= rider->CountedPoints) {
                float previous = rider->CountedPoints;
                rider->CountedPoints = rateslide(rider->CountedPoints, points, 50);
                rider->TrickPoints = score.getCurTrickPoints();
                if (ShownParts & HUD_TRICK_POINTS) {
                    if (rider->CountedPoints % 100 < EA::Math::floatToInt(previous) % 100) {
                        gpBXAudio->PlayPointsCount();
                    }
                }
            } else {
                rider->CountedPoints = 0;
                rider->TrickPoints = 0;
            }
            // The meter follows the boost slowly. In a lesson about uber tricks it is there at once.
            rider->Boost = rateslide(rider->Boost, boarder->BoostPowerBar, 0.3f * (1.0f / 60.0f));
            rider->TrickPower = rateslide(rider->TrickPower, score.getCurTrickPower(), 0.3f * (1.0f / 60.0f));
            // The lit parts show the boost; those above them grow by what the trick will add.
            float boostLeft = rider->Boost;
            float trickPower = rider->TrickPower;
            for (int j = 0; j < NUM_HUD_METER_PARTS; j++) {
                float part;
                if (boostLeft > 0.0f) {
                    rider->MeterParts[j].IsLit = 1;
                    part = boostLeft / (1.0f / 14.0f);
                } else {
                    rider->MeterParts[j].IsLit = 0;
                    part = (trickPower + boostLeft) / (1.0f / 14.0f);
                }
                part = bracket(0.0f, part, 1.0f);
                rider->MeterParts[j].Scale = part * gHUDMeterParts[j].FullScale +
                    (1.0f - part) * gHUDMeterParts[j].EmptyScale;
                boostLeft -= 1.0f / 14.0f;
            }
            // After a landing the points and the meter bounce.
            rider->PointsScale = 1.0f;
            rider->LandingTime = 0.0f;
            for (int j = 0; j < cRiderMetrix::kNumHUDfx; j++) {
                const tRiderScoreEvent& event = score.Events[j];
                if (event.getType() == kHFX_EarnPoints || event.getType() == kHFX_EarnRepeatPoints) {
                    rider->PointsScale = getBounceOffset(event.Time / event.Duration, 1.4f) + 1.0f;
                    rider->LandingTime = event.Time / event.Duration;
                }
            }
            // The speed bounces when it gets over 119.5 km/h.
            if (rider->SpeedBounceTime > 0.0f) {
                rider->SpeedBounceTime += 1.0f / 120.0f;
                if (rider->SpeedBounceTime > 1.0f) {
                    rider->SpeedBounceTime = 0.0f;
                }
            }
            if (~boarder->Velocity >= kph2cps(119.5f)) {
                if (!rider->IsFast) {
                    rider->SpeedBounceTime = 1.0f / 120.0f;
                    rider->IsFast = true;
                }
            } else {
                rider->IsFast = false;
            }
            // How far the others and the markers are from this rider. The bar follows them slowly.
            float position = boarder->getDistanceLeft();
            if (boarder->FinishTime >= 0) {
                position = 0.0f;
            }
            for (int j = 0; j < cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated; j++) {
                float distance = cAppMan::TheAppMan->Game->getRider(j)->getDistanceLeft() - position;
                rider->RiderDistances[j] -= (rider->RiderDistances[j] - distance) / 36.0f;
            }
            for (int j = 0; j < NumMarkers; j++) {
                float distance = MarkerPositions[j] - position;
                rider->MarkerDistances[j] -= (rider->MarkerDistances[j] - distance) / 36.0f;
            }
            if (!boarder->RaceRanking) {
                if (rider->LeadTime < 1.0f) {
                    rider->LeadTime += 1.0f / 180.0f;
                } else {
                    rider->LeadTime = 1.0f;
                }
            } else {
                rider->LeadTime = 0.0f;
            }
            if (boarder->IsRidingFakie != boarder->Entry->IsGoofy) {
                rider->IsFakie = true;
            }
            // The medal so far goes up one at a time, with a bounce for each.
            if (gGameData.getRoster()->getMode() == kGameModePracticeShowoff ||
                gGameData.getRoster()->getMode() == kGameModeCircuitShowoff) {
                const tRiderStats& totals = boarder->RiderMetrix.Totals;
                if (rider->MedalBounceTime > 0.0f) {
                    rider->MedalBounceTime += 1.0f / 120.0f;
                    if (rider->MedalBounceTime > 1.0f) {
                        rider->MedalBounceTime = 0.0f;
                    }
                } else {
                    if (totals.TotalPoints >= MedalPoints[0] && rider->Medal == kHUDMedal_Silver) {
                        rider->Medal = kHUDMedal_Gold;
                        rider->MedalBounceTime += 1.0f / 120.0f;
                    } else if (totals.TotalPoints >= MedalPoints[1] && rider->Medal == kHUDMedal_Bronze) {
                        rider->Medal = kHUDMedal_Silver;
                        rider->MedalBounceTime += 1.0f / 120.0f;
                    } else if (totals.TotalPoints >= MedalPoints[2] && rider->Medal == kHUDMedal_None) {
                        rider->Medal = kHUDMedal_Bronze;
                        rider->MedalBounceTime += 1.0f / 120.0f;
                    }
                }
            }
        }
    }
}

void cHUDOverlay::renderBack()
{
    port_ui_stretch_edges(0); // PORT: the HUD is moved to the sides instead (portHUDEntry)
    float scaleX = 640.0f / cAppMan::TheAppMan->GraphicsMan->GetScreenWidth();
    float scaleY = 480.0f / cAppMan::TheAppMan->GraphicsMan->GetScreenHeight();
    for (int i = 0; i < cAppMan::TheAppMan->Game->NumViews; i++) {
        tGameView* view = &cAppMan::TheAppMan->Game->Views[i];
        drawPictures(i, view->Window.Y * scaleY, view->Window.X * scaleX, view->Window.W * scaleX,
            view->Window.H * scaleY);
    }
}

void cHUDOverlay::renderFront()
{
    port_ui_stretch_edges(0);
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetDrawLayer(5); // nothing is drawn in it: drawText sets HUD_LAYER_TEXT
    float scaleX = 640.0f / graphics->GetScreenWidth();
    float scaleY = 480.0f / graphics->GetScreenHeight();
    for (int i = 0; i < cAppMan::TheAppMan->Game->NumViews; i++) {
        tGameView* view = &cAppMan::TheAppMan->Game->Views[i];
        drawText(i, view->Window.Y * scaleY, view->Window.X * scaleX, view->Window.W * scaleX, view->Window.H * scaleY);
    }
}

// Descriptive name: draws one of the five sparks of the boost meter at its place.
#define DRAW_SPARK(picture, place, x, y) \
    { \
        const tHUDEntry& part = *getEntry(place); \
        drawPicture(picture, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY); \
    }

// Draws one view's pictures and the texts of the score events, part by part: the medal, the boost meter, the progress
// and the points. The places are the layout's, moved by the view's.
void cHUDOverlay::drawPictures(int index, float top, float left, float width, float height)
{
    int layout = gHUDLayout;
    cBoarder* boarder = cAppMan::TheAppMan->Game->getView(index)->Boarder;
    tHUDRider* rider = &Riders[index];
    float alpha;
    if (cAppMan::TheAppMan->Game->OverlayMan->isInputBlocked() || boarder->FinishTime >= 0) {
        alpha = 0.5f;
    } else {
        alpha = 1.0f;
    }
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetBlendMode(GM_BLEND_ALPHA);
    graphics->SetTextureClamp(GM_CLAMP_EDGE, 0);
    graphics->SetDrawLayer(HUD_LAYER_PICTURES);
    if (ShownParts & HUD_MEDAL) {
        int medal = rider->Medal;
        if (medal != kHUDMedal_None) {
            int shape = medal + PICTURE_MEDAL_BRONZE - kHUDMedal_Bronze;
            const tHUDEntry& entry = *getEntry(HUD_AT_MEDAL);
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
            float scale = entry.ScaleX + getBounceOffset(rider->MedalBounceTime, 0.7f);
            drawPicture(shape, left + entry.X, top + entry.Y, entry.Flags, scale, scale);
        }
    }
    if (ShownParts & HUD_METER) {
        float meterAlpha = alpha;
        int layer = graphics->GetDrawLayer();
        if (rider->MeterParts[0].Scale == gHUDMeterParts[0].EmptyScale) {
            meterAlpha = 0.5f;
        }
        const tHUDEntry& meter = *getEntry(HUD_AT_METER);
        float x = meter.X + left;
        float y = meter.Y + top;
        graphics->SetDrawLayer(HUD_LAYER_METER);
        // The parts of the meter. The lit ones are larger right after a landing.
        int topLitPart = -1;
        for (int i = 0; i < NUM_HUD_METER_PARTS; i++) {
            float size = rider->MeterParts[i].Scale;
            float scale = meter.ScaleX;
            int shape = PICTURE_METER_EMPTY;
            gShapeRenderer.setColour(meterAlpha, 1.0f, 1.0f, 1.0f);
            if (rider->MeterParts[i].IsLit) {
                topLitPart = i;
                shape = gHUDMeterParts[i].Picture;
                scale *= rider->PointsScale;
            }
            drawPicture(shape, x + gHUDMeterParts[i].X, y + gHUDMeterParts[i].Y, PICTURE_CENTRED,
                        scale * size, size);
        }
        graphics->SetDrawLayer(layer);
        gShapeRenderer.setColour(meterAlpha, 1.0f, 1.0f, 1.0f);
        {
            const tHUDEntry& part = *getEntry(HUD_AT_METER_FRAME);
            drawPicture(PICTURE_METER_FRAME, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
        }
        if (ShownParts & HUD_UBER_ICON) {
            const tHUDEntry& entry = *getEntry(HUD_AT_UBER_ICON);
            rider->ShowsUberIcon = true;
            float entryX = x + entry.X;
            float entryY = y + entry.Y;
            float time = boarder->UberStateSec;
            if (time > 0.0f) {
                // In the 20 seconds of the uber time the picture jumps up, spins and sinks back.
                float elapsed = 20.0f - time;
                float part;
                if (elapsed < 0.7f) {
                    part = elapsed / 0.7f;
                } else {
                    part = time / 19.3f;
                }
                rider->UberIconHeight = part * 40.0f;
                float speed = (1.0f - rider->UberIconHeight / 40.0f) * 0.15f;
                float spin = rider->UberIconSpin;
                if (boarder->FinishTime < 0) {
                    rider->UberIconSpin = spin - speed;
                }
                if (spin <= -3.0f) {
                    spin = 1.0f - EA::Math::fAbs(spin + 3.0f);
                    rider->UberIconSpin = spin;
                } else if (spin <= -2.0f) {
                    spin = EA::Math::fAbs(spin + 2.0f);
                } else if (spin < -1.0f) {
                    spin = -(spin + 2.0f);
                }
                gShapeRenderer.setColour(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
                gShapeRenderer.Colour.A *= meterAlpha;
                drawPicture(PICTURE_UBER_ICON, entryX, entryY - rider->UberIconHeight, entry.Flags,
                    entry.ScaleX * spin, entry.ScaleY);
            } else {
                rider->UberIconSpin = 1.0f;
                rider->UberIconHeight = 0.0f;
                gShapeRenderer.setColour(tARGB(0.7f, 1.0f, 1.0f, 1.0f));
                gShapeRenderer.Colour.A *= meterAlpha;
                drawPicture(PICTURE_UBER_ICON_OFF, entryX, entryY - rider->UberIconHeight, entry.Flags, entry.ScaleX,
                    entry.ScaleY);
            }
        }
        if (ShownParts & HUD_UBER_LETTERS) {
            const tHUDEntry& letters = *getEntry(HUD_AT_UBER_LETTERS);
            const tHUDEntry& icon = *getEntry(HUD_AT_UBER_ICON);
            rider->ShowsUberLetters = true;
            float entryX = x + letters.X + icon.X;
            float entryY = y + letters.Y + icon.Y - rider->UberIconHeight;
            gShapeRenderer.setColour(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
            gShapeRenderer.Colour.A *= alpha;
            // A letter is lit for each uber trick that was done.
            int count = boarder->RiderMetrix.Totals.NumUberTricks;
            for (int i = 0; i < 6; i++) {
                const tHUDEntry& entry = *getEntry(kHUDLetters[i].Entry);
                if (i < count) {
                    drawPicture(kHUDLetters[i].OnShape, entryX + entry.X, entryY + entry.Y, entry.Flags,
                                entry.ScaleX, entry.ScaleY);
                } else {
                    drawPicture(kHUDLetters[i].OffShape, entryX + entry.X, entryY + entry.Y, entry.Flags,
                                entry.ScaleX, entry.ScaleY);
                }
            }
        } else {
            rider->ShowsUberLetters = false;
        }
        if (ShownParts & HUD_METER_SPARKS) {
            if (rider->LandingTime > 0.0f && !rider->ShowsUberLetters && !rider->ShowsUberIcon) {
                int frame = static_cast<int>(rider->LandingTime * 14.0f) % 7;
                const tHUDEntry& entry = *getEntry(HUD_AT_METER_SPARKS);
                float entryX = x + entry.X;
                float entryY = y + entry.Y;
                int layer = graphics->GetDrawLayer();
                graphics->SetDrawLayer(HUD_LAYER_METER);
                if (gHUDMeterParts[topLitPart].Picture == PICTURE_METER_RED) {
                    gShapeRenderer.setColour(1.0f, 246.0f / 255.0f, 56.0f / 255.0f, 36.0f / 255.0f);
                } else if (gHUDMeterParts[topLitPart].Picture == PICTURE_METER_ORANGE) {
                    gShapeRenderer.setColour(1.0f, 243.0f / 255.0f, 168.0f / 255.0f, 16.0f / 255.0f);
                } else {
                    gShapeRenderer.setColour(1.0f, 251.0f / 255.0f, 251.0f / 255.0f, 86.0f / 255.0f);
                }
                // One spark more with each frame: every case goes on into the next.
                switch (frame) {
                case 5:
                case 6:
                    DRAW_SPARK(PICTURE_SPARK_4, HUD_AT_SPARK_4, entryX, entryY)
                case 4:
                    DRAW_SPARK(PICTURE_SPARK_3, HUD_AT_SPARK_3, entryX, entryY)
                case 3:
                    DRAW_SPARK(PICTURE_SPARK_2, HUD_AT_SPARK_2, entryX, entryY)
                case 2:
                    DRAW_SPARK(PICTURE_SPARK_1, HUD_AT_SPARK_1, entryX, entryY)
                case 1:
                    DRAW_SPARK(PICTURE_SPARK_0, HUD_AT_SPARK_0, entryX, entryY)
                case 0:
                    break;
                }
                graphics->SetDrawLayer(layer);
            }
        }
    }
    if (ShownParts & HUD_FAKIE) {
        const tHUDEntry& entry = *getEntry(HUD_AT_FAKIE);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        if (rider->IsFakie) {
            drawPicture(PICTURE_FAKIE, left + entry.X, top + entry.Y, entry.Flags, entry.ScaleX, entry.ScaleY);
        }
    }
    if (ShownParts & HUD_PROGRESS) {
        int layer = graphics->GetDrawLayer();
        // The bar shows 20000 units ahead and behind, 150 on the screen each. What is far away fades.
        float length = gPaths.getMainPath()->BaseDistanceLeft;
        const tHUDEntry& bar = *getEntry(HUD_AT_PROGRESS);
        const tHUDEntry& track = *getEntry(HUD_AT_PROGRESS_BAR);
        graphics->SetDrawLayer(HUD_LAYER_PROGRESS_BAR);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        float x = left + bar.X + track.X;
        float y = top + bar.Y + track.Y;
        if (layout == HUD_LAYOUT_FULL || layout == HUD_LAYOUT_LEFT) {
            drawPicture(PICTURE_PROGRESS_BAR, x, y, PICTURE_FROM_RIGHT | PICTURE_CENTRED_Y, track.ScaleX, bar.ScaleY);
        } else {
            drawPicture(PICTURE_PROGRESS_BAR_LEFT, x, y, PICTURE_CENTRED_Y, bar.ScaleX, bar.ScaleY);
        }
        for (int i = 0; i < cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated; i++) {
            cBoarder* other = cAppMan::TheAppMan->Game->getRider(i);
            if (other != boarder && length > 0.0f) {
                float distance = rider->RiderDistances[i] / 20000.0f;
                // A rider in the finish isn't on the bar until this one gets there.
                if (other->DistanceLeft < 0.0f) {
                    distance = boarder->getDistanceLeft();
                }
                if (distance > -1.0f && distance < 1.0f) {
                    float offset = distance * 150.0f;
                    float fade = (EA::Math::fAbs(distance) - 0.5f) * 2.0f;
                    if (fade < 0.0f) {
                        fade = alpha;
                    } else {
                        fade = (1.0f - fade) * alpha;
                    }
                    gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                    if (other->Entry->SlotId >= 0) {
                        graphics->SetDrawLayer(HUD_LAYER_PLAYERS);
                        if (layout == HUD_LAYOUT_RIGHT) {
                            drawPicture(PICTURE_PLAYER_RIGHT, x, y + offset, PICTURE_CENTRED_Y, bar.ScaleX, bar.ScaleY);
                        } else if (layout == HUD_LAYOUT_LEFT) {
                            drawPicture(PICTURE_PLAYER_LEFT, x, y + offset, PICTURE_FROM_RIGHT | PICTURE_CENTRED_Y,
                                        bar.ScaleX, bar.ScaleY);
                        }
                    } else {
                        graphics->SetDrawLayer(HUD_LAYER_RIDERS);
                        if (layout == HUD_LAYOUT_FULL || layout == HUD_LAYOUT_RIGHT) {
                            drawPicture(PICTURE_RIDER_RIGHT, x, y + offset, PICTURE_CENTRED_Y, bar.ScaleX, bar.ScaleY);
                        } else {
                            drawPicture(PICTURE_RIDER_LEFT, x, y + offset, PICTURE_FROM_RIGHT | PICTURE_CENTRED_Y,
                                        bar.ScaleX, bar.ScaleY);
                        }
                    }
                }
            }
        }
        graphics->SetDrawLayer(HUD_LAYER_MARKERS);
        for (int i = 0; i < NumMarkers; i++) {
            float distance = rider->MarkerDistances[i] / 20000.0f;
            if (distance > -1.0f && distance < 1.0f) {
                float offset = distance * 150.0f;
                float fade;
                if (offset > 0.0f) {
                    fade = (EA::Math::fAbs(distance) - 0.25f) * 4.0f;
                } else {
                    fade = (EA::Math::fAbs(distance) - 0.5f) * 2.0f;
                }
                if (fade < 0.0f) {
                    fade = alpha;
                } else if (fade > 1.0f) {
                    fade = 0.0f;
                } else {
                    fade = (1.0f - fade) * alpha;
                }
                gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                // The finish stays at the middle once the rider is past it.
                int shape = 0;
                switch (MarkerTypes[i]) {
                case MARKER_FINISH:
                    if (offset > 0.0f) {
                        offset = 0.0f;
                    }
                    shape = PICTURE_FINISH;
                    break;
                case MARKER_CHECKPOINT:
                    shape = PICTURE_CHECKPOINT;
                    break;
                case MARKER_LAP:
                    shape = PICTURE_CHECKPOINT;
                    break;
                }
                float markerX = left + bar.X + track.X;
                float markerY = top + bar.Y + track.Y + offset;
                switch (layout) {
                case HUD_LAYOUT_FULL:
                    drawPicture(shape, markerX, markerY, PICTURE_FROM_RIGHT, bar.ScaleX, bar.ScaleY);
                    drawPicture(shape, markerX, markerY, PICTURE_MIRRORED, bar.ScaleX, bar.ScaleY);
                    break;
                case HUD_LAYOUT_LEFT:
                    drawPicture(shape, markerX, markerY, PICTURE_FROM_RIGHT, bar.ScaleX, bar.ScaleY);
                    break;
                case HUD_LAYOUT_RIGHT:
                    drawPicture(shape, markerX, markerY, PICTURE_MIRRORED, bar.ScaleX, bar.ScaleY);
                    break;
                }
            }
        }
        graphics->SetPixelTest(GM_DEPTHTEST_GEQUAL, GM_ALPHATEST_NONE, 0.08f);
        graphics->SetDrawLayer(layer);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        // The frame: two ends and a middle. The right view has none, it is between the two.
        const tHUDEntry& topEnd = *getEntry(HUD_AT_PROGRESS_TOP);
        if (topEnd.ScaleX > 0.0f) {
            const tHUDEntry& bottomEnd = *getEntry(HUD_AT_PROGRESS_BOTTOM);
            const tHUDEntry& middle = *getEntry(HUD_AT_PROGRESS_MIDDLE);
            float barX = left + bar.X;
            float barY = top + bar.Y;
            drawPicture(PICTURE_PROGRESS_END, barX + topEnd.X, barY + topEnd.Y, topEnd.Flags, topEnd.ScaleX,
                        topEnd.ScaleY);
            drawPicture(PICTURE_PROGRESS_MIDDLE, barX + middle.X, barY + middle.Y, middle.Flags, middle.ScaleX,
                middle.ScaleY);
            drawPicture(PICTURE_PROGRESS_END, barX + bottomEnd.X, barY + bottomEnd.Y, bottomEnd.Flags, bottomEnd.ScaleX,
                bottomEnd.ScaleY);
        }
        graphics->SetPixelTest(GM_DEPTHTEST_GEQUAL, GM_ALPHATEST_GREATER, 0.08f);
    }
    if (cAppMan::TheAppMan->Game->OverlayMan->isGamePaused()) {
        return;
    }
    bool showsCombo = false;
    // The bonuses and the knockdown: large texts in the middle that fade. A combo is on top, the next one below it.
    if (ShownParts & HUD_COMBO_BONUS) {
        for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
            const tRiderScoreEvent& event = boarder->RiderMetrix.getEvent(i);
            if (event.Type == kHFX_EarnComboPoints) {
                char name[kTextSize];
                char points[kTextSize];
                float textX = width * 0.5f;
                showsCombo = true;
                float nameY = 175.0f;
                float pointsY = 225.0f;
                float scale = 0.94f;
                if (layout != HUD_LAYOUT_FULL) {
                    scale = 0.6f;
                }
                float size = scale;
                float fade = (1.0f - event.Time / event.Duration) * alpha;
                float shift = getFont()->MaxCharHeight * (size - scale) * 0.5f;
                int tier = boarder->RiderMetrix.getComboCount(event.getValue());
                if (tier == 2) {
                    narrowText(name, appText(kOvCombo1));
                } else if (tier == 3) {
                    narrowText(name, appText(kOvCombo2));
                } else if (tier == 4) {
                    narrowText(name, appText(kOvCombo3));
                } else if (tier >= 5) {
                    narrowText(name, appText(kOvCombo4));
                }
                sprintf(points, "+%d", event.getValue());
                float x = left + textX;
                gShapeRenderer.setColour(fade, 0.953f, 0.729f, 0.106f);
                getFont()->textCentred(size, x, top + nameY - shift, name);
                getFont()->textCentred(size, x - 15.0f, top + pointsY - shift, points);
            }
        }
    }
    bool showsAirBonus = false;
    if (ShownParts & HUD_AIR_BONUS) {
        for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
            const tRiderScoreEvent& event = boarder->RiderMetrix.getEvent(i);
            if (event.Type == kHFX_EarnAirTimePoints) {
                char name[kTextSize];
                char points[kTextSize];
                float textX = width * 0.5f;
                showsAirBonus = true;
                float nameY = 175.0f;
                float pointsY = 225.0f;
                if (showsCombo) {
                    nameY = 275.0f;
                    pointsY = 325.0f;
                }
                float scale = 0.94f;
                if (layout != HUD_LAYOUT_FULL) {
                    scale = 0.6f;
                }
                float size = scale;
                float fade = (1.0f - event.Time / event.Duration) * alpha;
                float shift = getFont()->MaxCharHeight * (size - scale) * 0.5f;
                narrowText(name, appText(kHUDBigAirBonus));
                sprintf(points, "+%d", event.getValue());
                float x = left + textX;
                gShapeRenderer.setColour(fade, 0.953f, 0.729f, 0.106f);
                getFont()->textCentred(size, x, top + nameY - shift, name);
                getFont()->textCentred(size, x - 15.0f, top + pointsY - shift, points);
            }
        }
    }
    if (ShownParts & HUD_KNOCKDOWN) {
        if (!showsCombo || !showsAirBonus) {
            for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
                const tRiderScoreEvent& event = boarder->RiderMetrix.getEvent(i);
                if (event.Type == kHFX_Frag) {
                    float textX = width * 0.5f;
                    float textY = 210.0f;
                    if (showsCombo || showsAirBonus) {
                        textY = 300.0f;
                    }
                    float scale = 1.0f;
                    if (layout != HUD_LAYOUT_FULL) {
                        scale = 0.7f;
                    }
                    float x = left + textX;
                    float y = top + textY;
                    gShapeRenderer.setColour((1.0f - event.Time / event.Duration) * alpha, 0.953f, 0.729f, 0.106f);
                    getFont()->textCentred(scale, x, y, appText(kHUDKnockdown));
                }
            }
        }
    }
    if (ShownParts & HUD_TRICK_GOAL) {
        const tHUDEntry& entry = *getEntry(HUD_AT_TRICK_GOAL);
        for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
            if (boarder->RiderMetrix.getEvent(i).Type == kHFX_TrickGoal) {
                float x = entry.X;
                float y = entry.Y;
                float scale = entry.ScaleX;
                int layer = graphics->GetDrawLayer();
                graphics->SetDrawLayer(HUD_LAYER_TRICK_GOAL);
                gShapeRenderer.setColour(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
                gShapeRenderer.Colour.A = alpha;
                drawPicture(PICTURE_TRICK_GOAL, x, y, PICTURE_CENTRED, scale, scale);
                graphics->SetDrawLayer(layer);
            }
        }
    }
    if (ShownParts & HUD_TRICK_POINTS) {
        const tHUDEntry& entry = *getEntry(HUD_AT_TRICK_POINTS);
        if (rider->TrickPoints > 0) {
            float scale = entry.ScaleX;
            if (ShownParts & HUD_TRICK_POINTS_BOX) {
                float y = top + entry.Y;
                float x = left + entry.X;
                int layer = graphics->GetDrawLayer();
                if (rider->TrickPoints < kScoreColours[0].Points) {
                    rider->PointsColour = 0;
                    rider->PointsGrowth = 0.0f;
                }
                tARGB colour;
                int level = getScoreColour(rider->TrickPoints, &colour);
                // With each new colour the number grows and shrinks again.
                if (level != rider->PointsColour) {
                    if (rider->PointsGrowth != 0.0f) {
                        rider->PointsGrowthStart = cAppMan::TheAppMan->TimerTick - rider->PointsGrowth / 0.8f * 18.0f;
                    } else {
                        rider->PointsGrowth = 0.0f;
                        rider->PointsGrowthStart = cAppMan::TheAppMan->TimerTick;
                    }
                    rider->PointsColour = level;
                } else {
                    float age = cAppMan::TheAppMan->TimerTick - rider->PointsGrowthStart;
                    if (age <= 36.0f) {
                        if (age < 18.0f) {
                            rider->PointsGrowth = scale * 0.8f * age / 18.0f;
                        } else {
                            rider->PointsGrowth = scale * 0.8f * (1.0f - (age - 18.0f) / 36.0f);
                        }
                    } else {
                        rider->PointsGrowth = 0.0f;
                    }
                }
                scale += rider->PointsGrowth;
                gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
                graphics->SetDrawLayer(layer + 2);
                // The number, then the coloured box behind it: a middle as wide as the number and two ends.
                float textWidth = drawNumber(this, rider->TrickPoints, entry.Flags, x, y, scale, 0.0f);
                graphics->SetDrawLayer(layer);
                gShapeRenderer.setColour(alpha * colour.A, colour.R, colour.G, colour.B);
                float boxHeight = getFont()->MaxCharHeight * scale + scale * 14.0f;
                float endWidth = getOverlayPicture(PICTURE_NUMBER_BOX_LEFT)->Width +
                    boxHeight * 0.37f;
                y -= scale * 7.0f;
                drawPictureTiled(getOverlayPicture(PICTURE_NUMBER_BOX_MIDDLE), x, y, textWidth, boxHeight,
                                 PICTURE_CENTRED_X, textWidth, 1.0f);
                drawPictureSized(getOverlayPicture(PICTURE_NUMBER_BOX_LEFT), x - textWidth * 0.5f, y, endWidth,
                    boxHeight, PICTURE_FROM_RIGHT);
                drawPictureSized(getOverlayPicture(PICTURE_NUMBER_BOX_RIGHT), x + textWidth * 0.5f, y, endWidth,
                    boxHeight, 0);
            } else {
                gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
                drawNumber(this, rider->TrickPoints, entry.Flags, left + entry.X, top + entry.Y, scale, 0.0f);
            }
        } else {
            rider->PointsColour = -1;
        }
        // What became of the last trick: points earned, lost, or a trick that joins a combo.
        if (boarder->FinishTime < 0) {
            for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
                const tRiderScoreEvent& event = boarder->RiderMetrix.getEvent(i);
                if (event.getType() == kHFX_EarnPoints || event.getType() == kHFX_EarnRepeatPoints) {
                    float time = event.Time / event.Duration;
                    // The landed points fly to the total, shrink and fade.
                    const tHUDEntry& target = *getEntry(HUD_AT_POINTS);
                    float way = time * time + time;
                    float x = left + entry.X + (target.X - entry.X) * way;
                    float scale = 1.0f - time * 0.5f;
                    scale *= rider->PointsScale * entry.ScaleY * entry.ScaleX;
                    float y = top + entry.Y + (target.Y - entry.Y) * way;
                    float fade = (1.0f - time) * alpha;
                    if (event.getType() == kHFX_EarnRepeatPoints) {
                        gShapeRenderer.setColour(fade, 1.0f, 0.5f, 0.5f);
                    } else {
                        gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                    }
                    int layer = graphics->GetDrawLayer();
                    if (ShownParts & HUD_TRICK_POINTS_BOX) {
                        graphics->SetDrawLayer(layer + 2);
                    }
                    float textWidth = drawNumber(this, event.getValue(), entry.Flags, x, y, scale, 0.0f);
                    if (ShownParts & HUD_TRICK_POINTS_BOX) {
                        tARGB colour;
                        graphics->SetDrawLayer(layer);
                        getScoreColour(event.BasePoints, &colour);
                        gShapeRenderer.setColour(fade * colour.A, colour.R, colour.G, colour.B);
                        float boxHeight = getFont()->MaxCharHeight * scale + scale * 14.0f;
                        float endWidth =
                            getOverlayPicture(PICTURE_NUMBER_BOX_LEFT)->Width +
                            boxHeight * 0.37f;
                        y -= scale * 7.0f;
                        drawPictureSized(getOverlayPicture(PICTURE_NUMBER_BOX_MIDDLE), x, y, textWidth, boxHeight,
                            PICTURE_CENTRED_X);
                        drawPictureSized(getOverlayPicture(PICTURE_NUMBER_BOX_LEFT), x - textWidth * 0.5f, y, endWidth,
                            boxHeight, PICTURE_FROM_RIGHT);
                        drawPictureSized(getOverlayPicture(PICTURE_NUMBER_BOX_RIGHT), x + textWidth * 0.5f, y,
                            endWidth, boxHeight, 0);
                    }
                } else if (event.getType() == kHFX_LosePoints) {
                    float time = event.Time / event.Duration;
                    gShapeRenderer.setColour((1.0f - time) * alpha, 1.0f, 1.0f, 1.0f);
                    drawNumber(this, event.getValue(), entry.Flags, left + entry.X, top + entry.Y, entry.ScaleX, time);
                } else if (event.getType() == kHFX_Combo) {
                    float time = event.Time / event.Duration;
                    const tHUDEntry& target = *getEntry(HUD_AT_COMBO);
                    float scale = target.ScaleX + time * 0.75f;
                    float x = left + target.X;
                    float y = top + target.Y;
                    gShapeRenderer.setColour((1.0f - time) * alpha, 1.0f, 1.0f, 1.0f);
                    getFont()->textCentred(scale, x, y, appText(kOvCombo));
                }
            }
        }
    }
    if (ShownParts & HUD_CHECKPOINT) {
        for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
            const tRiderScoreEvent& event = boarder->RiderMetrix.getEvent(i);
            const tHUDEntry& entry = *getEntry(HUD_AT_CHECKPOINT);
            // The first half of the time only says what it is; drawText writes the number in the second half.
            if (event.Type == kHFX_CheckpointTime) {
                float time = event.Time / event.Duration * 2.0f;
                float x = left + entry.X;
                float y = top + entry.Y;
                if (time < 1.0f) {
                    gShapeRenderer.setColour((1.0f - time) * alpha, 0.0f, 1.0f, 1.0f);
                    getFont()->textCentred(entry.ScaleX, x, y, appText(kOvTimeBonus));
                }
            } else if (event.Type == kHFX_CheckpointLead) {
                float time = event.Time / event.Duration * 2.0f;
                float x = left + entry.X;
                float y = top + entry.Y;
                if (time < 1.0f) {
                    gShapeRenderer.setColour((1.0f - time) * alpha, 1.0f, 1.0f, 1.0f);
                    getFont()->textCentred(entry.ScaleX, x, y, appText(kOvCheckpoint));
                }
            }
        }
    }
    if (cAppMan::TheAppMan->Game->AI->SecondsLeft >= 0.0f) { // ONLINE: ShownParts & HUD_LAST_SECONDS
        if (!boarder->hasFinishedWaiting() && boarder->FinishTime < 0) {
            float time = cAppMan::TheAppMan->Game->AI->SecondsLeft;
            if (time < 11.0f && time > 1.0f) {
                const tHUDEntry& entry = *getEntry(HUD_AT_LAST_SECONDS);
                // Each second grows and fades.
                int seconds = EA::Math::floatToInt(time);
                float part = time - seconds;
                gShapeRenderer.setColour(part * alpha, 230.0f / 255.0f, 24.0f / 255.0f, 24.0f / 255.0f);
                drawNumber(this, seconds, entry.Flags, left + entry.X, top + entry.Y, entry.ScaleX + (1.0f - part),
                           0.0f);
            }
        }
    }
}

void cHUDOverlay::drawText(int index, float top, float left, float width, float height)
{
    cBoarder* boarder = (&cAppMan::TheAppMan->Game->Views[index])->Boarder;
    cFont* font = getFont();
    float lineHeight = font->MaxCharHeight;
    int layout = gHUDLayout;
    tHUDRider* rider = &Riders[index];
    float alpha;
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    if (cAppMan::TheAppMan->Game->OverlayMan->isInputBlocked() || boarder->FinishTime >= 0) {
        alpha = 0.35f;
    } else {
        alpha = 1.0f;
    }
    graphics->SetDrawLayer(HUD_LAYER_TEXT);
    if (ShownParts & HUD_PLACE) {
        const tHUDEntry& entry = *getEntry(HUD_AT_PLACE);
        const tHUDEntry& suffix = *getEntry(HUD_AT_PLACE_SUFFIX);
        int position = boarder->RaceRanking;
        const int suffixes[4] = {kOvFirst, kOvSecond, kOvThird, kOvFourth};
        int place = position + 1;
        // The first place is yellow.
        if (position == 0) {
            gShapeRenderer.setColour(alpha, 243.0f / 255.0f, 186.0f / 255.0f, 27.0f / 255.0f);
        } else {
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        }
        drawNumber(this, place, entry.Flags, left + entry.X + roomForPlace(place), top + entry.Y, entry.ScaleX, 0.0f);
        float x = left + suffix.X + roomForPlace(place);
        float y = top + suffix.Y;
        if (place >= 5) {
            place = 4;
        }
        font->textShadowed(suffix.ScaleX, x, y, appText(suffixes[place - 1]));
    }
    TimeScale = 0.0f; // ONLINE
    if ((ShownParts & HUD_RACE_TIME) || (gGameData.Roster.Mode == kGameModePracticeTimedRace && gGameData.Roster.TimeToBeat <= 0)) { // ONLINE: there may be no time to beat yet, which would leave none at all
        if (cAppMan::TheAppMan->Game->AI->CurrentAIState != AIS_Countdown) {
            const tHUDEntry& entry = *getEntry(HUD_AT_RACE_TIME);
            if (entry.ScaleX > 0.0f) {
                float fade = alpha;
                int time = boarder->getRaceTime();
                tRect extent;
                unsigned short text[kTextSize];
                formatRaceTime(time, text);
                gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                if (entry.Flags & PICTURE_CENTRED) {
                    font->textExtent(text, &extent, entry.ScaleX);
                    float x = left + entry.X;
                    float y = top + entry.Y;
                    if (entry.Flags & PICTURE_CENTRED_X) {
                        x -= extent.W * 0.5f;
                    }
                    if (entry.Flags & PICTURE_CENTRED_Y) {
                        y -= extent.H * 0.5f;
                    }
                    font->textShadowed(entry.ScaleX, x, y, text);
                } else {
                    font->textShadowed(entry.ScaleX, left + entry.X, top + entry.Y - lineHeight * entry.ScaleX, text);
                    TimeEnd = left + entry.X + font->textExtent(steadyDigits(text), nullptr, entry.ScaleX), TimeTop = top + entry.Y - lineHeight * entry.ScaleX, TimeScale = entry.ScaleX; // ONLINE
                }
            }
        }
    }
    if (gGameData.Roster.TimeToBeat > 0) { // ONLINE: ShownParts & HUD_TIME_TO_BEAT; there may be no time yet, and with others the rest is as in a race
        const tHUDEntry& entry = *getEntry(HUD_AT_TIME_TO_BEAT);
        if (entry.ScaleX > 0.0f && (layout == HUD_LAYOUT_FULL || layout == HUD_LAYOUT_LEFT)) {
            // How much is left of the time to beat: green, and red below zero. The last ten seconds pulse.
            int target = gGameData.Roster.TimeToBeat;
            // ONLINE: there is always one view
            if (boarder->getRaceTime() >= 0) {
                target -= boarder->getRaceTime();
            }
            float fade = 1.0f;
            float scale = entry.ScaleX;
            if (boarder->FinishTime >= 0) {
                fade = alpha;
            }
            if (layout != HUD_LAYOUT_FULL || boarder->FinishTime < 0) {
                float seconds = target / 100.0f;
                if (seconds > 0.0f && seconds < 10.0f) {
                    float part = seconds - static_cast<int>(seconds);
                    if (part < 0.5f) {
                        scale += part * 2.0f * 0.7f;
                    } else {
                        scale += (1.0f - part) * 2.0f * 0.7f;
                    }
                }
                unsigned short text[kTextSize];
                tRect extent;
                formatSignedTime(target, text);
                if (seconds > 0.0f) {
                    gShapeRenderer.setColour(fade, 0.0f, 0.85f, 0.0f);
                } else {
                    gShapeRenderer.setColour(fade, 0.9f, 0.1f, 0.1f);
                }
                if (entry.Flags & PICTURE_CENTRED) {
                    font->textExtent(text, &extent, scale);
                    float x = left + entry.X;
                    float y = top + entry.Y;
                    if (entry.Flags & PICTURE_CENTRED_X) {
                        x -= extent.W * 0.5f;
                    }
                    if (entry.Flags & PICTURE_CENTRED_Y) {
                        y -= extent.H * 0.5f;
                    }
                    font->textShadowed(scale, x, y, text);
                } else {
                    float grown = scale - entry.ScaleX;
                    font->textShadowed(scale, left + entry.X - grown * 65.0f, top + entry.Y - grown * 10.0f - scale,
                        text);
                }
            }
        }
    }
    if (ShownParts & HUD_SPEED) {
        char speedText[16];
        char unit[16];
        // The speed is in cm/s.
        float speed = ~boarder->Velocity;
        if (gGameData.Options.Settings.UseMph) {
            sprintf(speedText, "%d", static_cast<int>(speed * 0.0223693624f));
            sprintf(unit, " mph");
        } else {
            sprintf(speedText, "%d", static_cast<int>(speed * (0.01f * 0.001f * 3600.0f)));
            sprintf(unit, " km/h");
        }
        const tHUDEntry& entry = *getEntry(HUD_AT_SPEED);
        float bounce = getBounceOffset(rider->SpeedBounceTime, 1.5f);
        float textWidth = font->textExtent(speedText, 0, entry.ScaleX + bounce);
        float scale = entry.ScaleX + bounce;
        float x = left + entry.X;
        float y = top + entry.Y;
        float unitHeight = lineHeight * (entry.ScaleY + bounce);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        font->textShadowed(scale, x - textWidth, y - lineHeight * scale, speedText);
        font->textShadowed(entry.ScaleY + bounce, x, y - unitHeight, unit);
    }
    if ((ShownParts & (HUD_PLACE | HUD_MEDAL)) == HUD_PLACE) {
        char text[16];
        sprintf(text, "/%d", cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated); // ONLINE: one digit in the game
        const tHUDEntry& entry = *getEntry(HUD_AT_NUM_RIDERS);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        font->textShadowed(entry.ScaleX, left + entry.X + roomForPlace(boarder->RaceRanking + 1), top + entry.Y, text);
    }
    if (ShownParts & HUD_LAPS_LEFT) {
        for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
            cRiderMetrix& score = boarder->RiderMetrix;
            const tRiderScoreEvent& event = score.Events[i];
            if (event.Type == kHFX_LapsLeft) {
                const tHUDEntry& entry = *getEntry(HUD_AT_LAPS_LEFT);
                float time = event.Time / event.Duration;
                float scale = entry.ScaleY + entry.ScaleX * time;
                float fade = (1.0f - time) * alpha;
                unsigned short text[kTextSize];
                if (event.getValue() - 1 == 1) {
                    copyText(text, appText(kHUD_finallap));
                } else {
                    formatText(text, appText(kHUD_lapstogo), event.getValue() - 1);
                }
                float textWidth = font->textExtent(text, 0, scale);
                gShapeRenderer.setColour(fade, 1.0f, 224.0f / 255.0f, 35.0f / 255.0f);
                font->textShadowed(scale, left + entry.X - textWidth * 0.5f, top + entry.Y, text);
                break;
            }
        }
    }
    if (ShownParts & HUD_POINTS) {
        const tHUDEntry& entry = *getEntry(HUD_AT_POINTS);
        char text[kTextSize];
        sprintf(text, "%d", boarder->RiderMetrix.Totals.TotalPoints);
        float x = left + entry.X;
        float scale = entry.ScaleX * rider->PointsScale;
        if (entry.Flags & PICTURE_FROM_RIGHT) {
            x -= font->textExtent(text, 0, scale);
        }
        // Green for a moment after a landing.
        if (rider->PointsScale != 1.0f) {
            gShapeRenderer.setColour(alpha, 0.0f, 1.0f, 0.0f);
        } else {
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        }
        font->textShadowed(scale, x, top + entry.Y, text);
    }
    if (ShownParts & HUD_MULTIPLIER) {
        for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
            cRiderMetrix& score = boarder->RiderMetrix;
            const tRiderScoreEvent& event = score.Events[i];
            if (event.Type == kHFX_TrickMultiplier) {
                const tHUDEntry& entry = *getEntry(HUD_AT_MULTIPLIER);
                if (event.getValue() == 2) {
                    gShapeRenderer.setColour(alpha, 1.0f, 224.0f / 255.0f, 35.0f / 255.0f);
                } else if (event.getValue() == 3) {
                    gShapeRenderer.setColour(alpha, 1.0f, 120.0f / 255.0f, 10.0f / 255.0f);
                } else if (event.getValue() == 5) {
                    gShapeRenderer.setColour(alpha, 253.0f / 255.0f, 0.0f, 0.0f);
                }
                char text[4];
                text[0] = 'X';
                text[1] = event.getValue() + '0';
                text[2] = 0;
                float textWidth = font->textExtent(text, 0, entry.ScaleX);
                font->textShadowed(entry.ScaleX, left + entry.X - textWidth * 0.5f, top + entry.Y, text);
                break;
            }
        }
    }
    if (ShownParts & HUD_TRICK_NAME) {
        int isRepeat;
        const char* text = boarder->RiderMetrix.getShownTrickName(&isRepeat);
        const tHUDEntry& entry = *getEntry(HUD_AT_TRICK_NAME);
        tARGB colour(alpha, 1.0f, 221.0f / 255.0f, 0.0f);
        if (text) {
            drawWrappedText(text, left + entry.X, top + height - entry.Y, width * 0.4f, entry.ScaleX, colour,
                entry.Flags);
        }
        // ONLINE: how an uber trick is done (cGameTrickInfo) isn't shown yet.
    }
    if (ShownParts & HUD_CHECKPOINT) {
        for (int i = 0; i < cRiderMetrix::kNumHUDfx; i++) {
            cRiderMetrix& score = boarder->RiderMetrix;
            const tRiderScoreEvent& event = score.Events[i];
            unsigned short text[kTextSize];
            // The bonus in seconds, or the time ahead of or behind the others.
            if (event.Type == kHFX_CheckpointTime) {
                const tHUDEntry& entry = *getEntry(HUD_AT_CHECKPOINT);
                float time = event.Time / event.Duration * 2.0f;
                if (time > 1.0f) {
                    int seconds = event.getValue();
                    time -= 1.0f;
                    gShapeRenderer.setColour((1.0f - time) * alpha, 0.0f, 1.0f, 0.0f);
                    formatText(text, appText(kHUD_numseconds), seconds);
                    float x = left + entry.X;
                    float textWidth = font->textExtent(text, 0, entry.ScaleY);
                    font->textShadowed(entry.ScaleY, x - textWidth * 0.5f,
                        top + entry.Y - lineHeight * entry.ScaleY * 0.5f, text);
                }
                break;
            } else if (event.Type == kHFX_CheckpointLead) {
                const tHUDEntry& entry = *getEntry(HUD_AT_CHECKPOINT);
                float time = event.Time / event.Duration * 2.0f;
                if (time > 1.0f) {
                    time -= 1.0f;
                    float fade = (1.0f - time) * alpha;
                    if (event.getValue() < 0) {
                        gShapeRenderer.setColour(fade, 1.0f, 0.0f, 0.0f);
                        text[0] = '-';
                        formatRaceTime(-event.getValue(), text + 1);
                    } else {
                        gShapeRenderer.setColour(fade, 0.0f, 1.0f, 0.0f);
                        text[0] = '+';
                        formatRaceTime(event.getValue(), text + 1);
                    }
                    float x = left + entry.X;
                    float textWidth = font->textExtent(text, 0, entry.ScaleY);
                    font->textShadowed(entry.ScaleY, x - textWidth * 0.5f,
                        top + entry.Y - lineHeight * entry.ScaleY * 0.5f, text);
                }
                break;
            }
        }
    }
    if (ShownParts & HUD_PROGRESS) {
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        const tHUDEntry& bar = *getEntry(HUD_AT_PROGRESS);
        const tHUDEntry& track = *getEntry(HUD_AT_PROGRESS_BAR);
        for (int i = 0; i < NumMarkers; i++) {
            // The names beside the marks that drawPictures draws; they move and fade alike.
            float distance = rider->MarkerDistances[i];
            distance /= 20000.0f;
            if (distance > -1.0f && distance < 1.0f) {
                float offset = distance * 150.0f;
                float fade;
                if (offset > 0.0f) {
                    fade = (EA::Math::fAbs(distance) - 0.25f) * 4.0f;
                } else {
                    fade = (EA::Math::fAbs(distance) - 0.5f) * 2.0f;
                }
                if (fade < 0.0f) {
                    fade = alpha;
                } else if (fade > 1.0f) {
                    fade = 0.0f;
                } else {
                    fade = (1.0f - fade) * alpha;
                }
                float x = left + bar.X + track.X;
                float scale = 0.5f;
                float y = bar.Y + track.Y - lineHeight * scale;
                gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                switch (MarkerTypes[i]) {
                case MARKER_CHECKPOINT:
                case MARKER_FINISH:
                case MARKER_LAP: {
                    int id = kHUD_finish;
                    if (MarkerTypes[i] != MARKER_FINISH) {
                        if (MarkerTypes[i] == MARKER_CHECKPOINT) {
                            id = kHUD_checkpoint;
                        } else if (MarkerTypes[i] == MARKER_LAP) {
                            id = kHUD_lap;
                        }
                    }
                    float textWidth = font->textExtent(appText(id), 0, scale);
                    if (offset > 0.0f && MarkerTypes[i] == MARKER_FINISH) {
                        offset = 0.0f;
                    }
                    if (layout == HUD_LAYOUT_FULL) {
                        x -= 20.0f;
                    } else if (layout == HUD_LAYOUT_LEFT) {
                        x -= textWidth + 3.0f;
                    } else {
                        x += 3.0f;
                    }
                    font->textShadowed(scale, x, y + offset, appText(id));
                    break;
                }
                case MARKER_NONE:
                    break;
                }
            }
        }
    }
    if (ShownParts & HUD_MEDAL) {
        if (cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated == 1) {
            const tHUDEntry& entry = *getEntry(HUD_AT_MEDAL_NAME);
            unsigned short goal[kTextSize];
            unsigned short points[kTextSize];
            unsigned short name[kTextSize];
            unsigned short title[kTextSize];
            // The medal so far right after it is won, else what the next one takes.
            formatText(title, appText(kHUD_medal));
            switch (rider->Medal) {
            case kHUDMedal_Gold:
                formatText(name, appText(kMEDAL_gold_caps_tf));
                break;
            case kHUDMedal_Silver:
                formatText(name, appText(kMEDAL_silver_caps_tf));
                formatText(goal, appText(kHUD_forgold));
                usprintf(points, "%d", MedalPoints[0]);
                break;
            case kHUDMedal_Bronze:
                formatText(name, appText(kMEDAL_bronze_caps_tf));
                formatText(goal, appText(kHUD_forsilver));
                usprintf(points, "%d", MedalPoints[1]);
                break;
            case kHUDMedal_None:
                formatText(goal, appText(kMEDAL_bronze_caps_tf));
                usprintf(points, "%d", MedalPoints[2]);
                break;
            }
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
            if (rider->MedalBounceTime != 0.0f) {
                float bounce = getBounceOffset(rider->MedalBounceTime, 0.7f);
                float nameScale = entry.ScaleX + bounce;
                float titleScale = entry.ScaleY + bounce;
                font->textShadowed(nameScale, left + entry.X, top + entry.Y - lineHeight * nameScale, name);
                font->textShadowed(titleScale, left + entry.X, top + entry.Y, title);
            } else if (rider->Medal < kHUDMedal_Gold) {
                const tHUDEntry& next = rider->Medal == kHUDMedal_None ? *getEntry(HUD_AT_FIRST_GOAL)
                                                                         : *getEntry(HUD_AT_NEXT_GOAL);
                font->textShadowed(next.ScaleX, left + next.X, top + next.Y - lineHeight * next.ScaleX, goal);
                font->textShadowed(next.ScaleY, left + next.X, top + next.Y, points);
            }
        }
    }
}

float cHUDOverlay::getBounceOffset(float time, float scale)
{
    if (time > 0.25f) {
        return 0.0f;
    }
    float angle = time * EA::Math::kPi * 4.0f;
    float amplitude = (1.0f - time) * 0.5f;
    if (amplitude < 0.05f) {
        return 0.0f;
    }
    return fSin(angle) * amplitude * scale;
}

// Descriptive name: the 14 parts of the boost meter, from the bottom. The constructor sets the picture and the y again.
tHUDMeterPart gHUDMeterParts[NUM_HUD_METER_PARTS] = {
    { 0.2f, 1.0f, PICTURE_METER_YELLOW, 0.0f, 288.0f },
    { 0.2f, 1.0f, PICTURE_METER_YELLOW, 0.0f, 270.0f },
    { 0.2f, 1.0f, PICTURE_METER_YELLOW, 0.0f, 252.0f },
    { 0.2f, 1.0f, PICTURE_METER_YELLOW, 0.0f, 234.0f },
    { 0.2f, 1.0f, PICTURE_METER_YELLOW, 0.0f, 216.0f },
    { 0.2f, 1.0f, PICTURE_METER_ORANGE, 0.0f, 188.0f },
    { 0.2f, 1.0f, PICTURE_METER_ORANGE, 0.0f, 170.0f },
    { 0.2f, 1.0f, PICTURE_METER_ORANGE, 0.0f, 152.0f },
    { 0.2f, 1.0f, PICTURE_METER_ORANGE, 0.0f, 134.0f },
    { 0.2f, 1.0f, PICTURE_METER_RED, 0.0f, 106.0f },
    { 0.2f, 1.0f, PICTURE_METER_RED, 0.0f, 88.0f },
    { 0.2f, 1.0f, PICTURE_METER_RED, 0.0f, 70.0f },
    { 0.2f, 1.0f, PICTURE_METER_RED, 0.0f, 52.0f },
    { 0.2f, 1.0f, PICTURE_METER_RED, 0.0f, 34.0f },
};

// Descriptive name: The colours of the scores, and the points each starts at. Alpha first.
tScoreColour kScoreColours[6] = {
    { 0.0f, 0.85f, 120.0f / 255.0f, 220.0f / 255.0f, 0.0f },
    { 1001.0f, 0.7f, 45.0f / 255.0f, 196.0f / 255.0f, 1.0f },
    { 2501.0f, 0.85f, 254.0f / 255.0f, 220.0f / 255.0f, 30.0f / 255.0f },
    { 4001.0f, 0.85f, 253.0f / 255.0f, 150.0f / 255.0f, 37.0f / 255.0f },
    { 7501.0f, 0.85f, 189.0f / 255.0f, 60.0f / 255.0f, 60.0f / 255.0f },
    { 11501.0f, 0.7f, 27.0f / 255.0f, 32.0f / 255.0f, 57.0f / 255.0f },
};

// The letters: the part of the layout, and the pictures of the letter that is off and on.
tHUDLetter kHUDLetters[6] = {
    { HUD_AT_LETTER_T, PICTURE_LETTER_T_OFF, PICTURE_LETTER_T },
    { HUD_AT_LETTER_R, PICTURE_LETTER_R_OFF, PICTURE_LETTER_R },
    { HUD_AT_LETTER_I, PICTURE_LETTER_I_OFF, PICTURE_LETTER_I },
    { HUD_AT_LETTER_C, PICTURE_LETTER_C_OFF, PICTURE_LETTER_C },
    { HUD_AT_LETTER_K, PICTURE_LETTER_K_OFF, PICTURE_LETTER_K },
    { HUD_AT_LETTER_Y, PICTURE_LETTER_Y_OFF, PICTURE_LETTER_Y },
};

} // namespace ssx::online::tricky::hud
