// Copied from SSX (2000)'s decomp (ui/hudoverlay.cpp): changed only to run in SSX Online (// ONLINE:).
#include "hudoverlay.h"

namespace ssx::online::ssx1::hud {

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
// A piece of the boost meter (descriptive names, Tricky's).
struct tHUDMeterPart {
    /* 0x00 */ float EmptyScale;
    /* 0x04 */ float FullScale;
    /* 0x08 */ int Picture; // when it is lit
    /* 0x0C */ float X;     // from the meter's place
    /* 0x10 */ float Y;
};

// Descriptive names (header inlines of the original, inferred).
// ONLINE: how far the place's suffix and the number of riders move aside for a place of more than the game's one digit,
// which would go off the picture's left side otherwise.
static float roomForPlace(int place)
{
    return place > 99 ? 60.0f : place > 9 ? 26.0f : 0.0f;
}

static inline int slideTo(int current, int target, int rate)
{
    if (target + rate < current) {
        return current - rate;
    }
    if (current < target - rate) {
        return current + rate;
    }
    return target;
}
// The pieces of the boost meter.
const tHUDMeterPart gHUDMeterParts[NUM_HUD_METER_PARTS] = {
    { 0.2f, 0.75f, PICTURE_METER_LOW, 0.0f, 288.0f },
    { 0.2f, 0.75f, PICTURE_METER_LOW, 0.0f, 270.0f },
    { 0.2f, 0.75f, PICTURE_METER_LOW, 0.0f, 252.0f },
    { 0.2f, 0.75f, PICTURE_METER_LOW, 0.0f, 234.0f },
    { 0.2f, 0.75f, PICTURE_METER_LOW, 0.0f, 216.0f },
    { 0.2f, 0.75f, PICTURE_METER_LOW, 0.0f, 198.0f },
    { 0.2f, 0.75f, PICTURE_METER_MEDIUM, 0.0f, 170.0f },
    { 0.2f, 0.75f, PICTURE_METER_MEDIUM, 0.0f, 152.0f },
    { 0.2f, 0.75f, PICTURE_METER_MEDIUM, 0.0f, 134.0f },
    { 0.2f, 0.75f, PICTURE_METER_MEDIUM, 0.0f, 116.0f },
    { 0.2f, 0.75f, PICTURE_METER_MEDIUM, 0.0f, 98.0f },
    { 0.2f, 0.75f, PICTURE_METER_HIGH, 0.0f, 68.0f },
    { 0.2f, 0.75f, PICTURE_METER_HIGH, 0.0f, 50.0f },
    { 0.2f, 0.75f, PICTURE_METER_HIGH, 0.0f, 32.0f },
};

// PORT: which way an entry of the layout in use goes in a picture wider than 4:3, as a share of how far the picture goes
// on past each side: what stands at a side stays at the picture's side, and what is in the middle of one half of a split
// screen in the middle of that half.
static float portEntrySide(int n, float x)
{
    if (n >= 9 && n <= 19) {
        return 0.0f; // the boost meter's pieces count from the meter
    }
    return x < 160.0f ? -1.0f : x > 480.0f ? 1.0f : 0.0f;
}
// Descriptive name: an entry of the layout in use.
tHUDEntry cHUDOverlay::hudEntry(int n) const
{
    tHUDEntry moved = gHUDLayouts[gHUDLayout].Entries[n];
    moved.X += portEntrySide(n, moved.X) * port_ui_margin();
    return moved;
}

// Descriptive name: where a layout has a part of the display.
#define LAYOUT_ENTRY(layout, place) gHUDLayouts[HUD_LAYOUT_##layout].Entries[HUD_AT_##place]

// Fills the three layouts, the points for the medals and the parts that each detail shows in this mode.
cHUDOverlay::cHUDOverlay()
{
    findTrackMarkers();
    LastTime = gApplication.getGame()->AI->EventTimer;
    ShownParts = 0;
    MediumDetailParts = 0;
    HighDetailParts = 0;
    LowDetailParts = 0;
    if (gGameData.getRoster()->Laps > 1) {
        HighDetailParts = MediumDetailParts = HUD_LAPS_LEFT;
    }
    if (gGameData.getRoster()->NumPlayers >= 2) {
        MediumDetailParts |= HUD_PLACE;
        HighDetailParts |= HUD_PROGRESS | HUD_PLACE;
    }
    MediumDetailParts |= HUD_METER;
    HighDetailParts |= HUD_FAKIE | HUD_PROGRESS | HUD_SPEED | HUD_METER | HUD_TRICK_NAME | 0x40;
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[0] = tHUDEntry{320.0f, 240.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, PLACE) = tHUDEntry{66.0f, 24.0f, PICTURE_FROM_RIGHT, 1.1f, 1.1f};
    LAYOUT_ENTRY(FULL, PLACE_SUFFIX) = tHUDEntry{71.0f, 24.0f, 0, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, NUM_RIDERS) = tHUDEntry{66.0f, 42.0f, 0, 1.3f, 1.0f};
    LAYOUT_ENTRY(FULL, PROGRESS_LINE) = tHUDEntry{66.0f, 100.0f, 0, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, PROGRESS_OTHER_LINE) = tHUDEntry{66.0f, 250.0f, PICTURE_UPSIDE_DOWN, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, PROGRESS) = tHUDEntry{66.0f, 250.0f, PICTURE_FROM_RIGHT, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, FAKIE) = tHUDEntry{588.0f, 430.0f, PICTURE_CENTRED, 0.8f, 0.8f};
    LAYOUT_ENTRY(FULL, CHECKPOINT) = tHUDEntry{320.0f, 38.0f, PICTURE_CENTRED | PICTURE_EVEN_DIGITS, 1.0f, 1.5f};
    LAYOUT_ENTRY(FULL, METER_SECTION_LOW) = tHUDEntry{0.0f, 306.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, METER_SECTION_MEDIUM) = tHUDEntry{0.0f, 184.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, METER_SECTION_HIGH) = tHUDEntry{0.0f, 83.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, METER_TOP) = tHUDEntry{0.0f, 2.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, METER_LINE) = tHUDEntry{-3.0f, 0.0f, 0, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, METER_OTHER_LINE) = tHUDEntry{-3.0f, 150.0f, PICTURE_UPSIDE_DOWN, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, SPARK_0) = tHUDEntry{0.0f, 40.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, SPARK_1) = tHUDEntry{0.0f, 98.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, SPARK_2) = tHUDEntry{0.0f, 156.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, SPARK_3) = tHUDEntry{0.0f, 214.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, SPARK_4) = tHUDEntry{0.0f, 272.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, METER) = tHUDEntry{588.0f, 100.0f, 0, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, TRICK_POINTS) = tHUDEntry{320.0f, 80.0f, PICTURE_CENTRED | PICTURE_EVEN_DIGITS, 1.0f, 2.0f};
    LAYOUT_ENTRY(FULL, MULTIPLIER) = tHUDEntry{320.0f, 110.0f, PICTURE_CENTRED, 2.5f, 2.5f};
    LAYOUT_ENTRY(FULL, POINTS) = tHUDEntry{620.0f, 20.0f, PICTURE_FROM_RIGHT, 1.2f, 1.5f};
    LAYOUT_ENTRY(FULL, TRICK_NAME) = tHUDEntry{320.0f, 38.0f, WRAPPED_CENTRE_SHORT | WRAPPED_UP_TO_Y, 1.0f, 1.0f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[25] =
        tHUDEntry{320.0f, 38.0f, PICTURE_CENTRED | PICTURE_EVEN_DIGITS, 1.0f, 1.3f};
    LAYOUT_ENTRY(FULL, RACE_TIME) = tHUDEntry{26.0f, 440.0f, 0, 1.5f, 1.2f};
    LAYOUT_ENTRY(FULL, SPEED) = tHUDEntry{542.0f, 440.0f, PICTURE_FROM_RIGHT, 1.5f, 1.2f};
    gHUDLayouts[HUD_LAYOUT_FULL].Entries[28] = tHUDEntry{320.0f, 240.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, LAPS_LEFT) = tHUDEntry{320.0f, 160.0f, PICTURE_CENTRED, 1.3f, 1.3f};
    LAYOUT_ENTRY(FULL, MEDAL) = tHUDEntry{46.0f, 46.0f, PICTURE_CENTRED, 1.0f, 1.0f};
    LAYOUT_ENTRY(FULL, MEDAL_NAME) = tHUDEntry{70.0f, 50.0f, PICTURE_CENTRED, 1.5f, 1.1f};
    LAYOUT_ENTRY(FULL, FIRST_GOAL) = tHUDEntry{30.0f, 46.0f, 0, 1.0f, 1.8f};
    LAYOUT_ENTRY(FULL, NEXT_GOAL) = tHUDEntry{70.0f, 46.0f, 0, 1.0f, 1.8f};
    LAYOUT_ENTRY(FULL, LAST_SECONDS) = tHUDEntry{320.0f, 240.0f, PICTURE_CENTRED | PICTURE_EVEN_DIGITS, 2.0f, 1.8f};
    LAYOUT_ENTRY(FULL, TRICK_PICTURE) = tHUDEntry{320.0f, 240.0f, PICTURE_CENTRED | PICTURE_EVEN_DIGITS, 1.0f, 1.0f};

    int track = gGameData.getRoster()->Track;
    if (track == kVenueSnowdream) {
        MedalScores[0] = 100000;
        MedalScores[1] = 50000;
        MedalScores[2] = 10000;
    }
    if (track == kVenueElysiumAlps) {
        MedalScores[0] = 150000;
        MedalScores[1] = 100000;
        MedalScores[2] = 50000;
    }
    if (track == kVenueMerquryCity) {
        MedalScores[0] = 90000;
        MedalScores[1] = 60000;
        MedalScores[2] = 40000;
    }
    if (track == kVenueMesablanca) {
        MedalScores[0] = 90000;
        MedalScores[1] = 60000;
        MedalScores[2] = 30000;
    }
    if (track == kVenueTokyoMegaplex) {
        MedalScores[0] = 120000;
        MedalScores[1] = 80000;
        MedalScores[2] = 50000;
    }
    if (track == kVenuePipedream) {
        MedalScores[0] = 150000;
        MedalScores[1] = 100000;
        MedalScores[2] = 75000;
    }
    switch (gGameData.getRoster()->Mode) {
    case kGameModePracticeFreeride:
        LowDetailParts &= ~(HUD_PROGRESS | HUD_PLACE);
        MediumDetailParts &= ~(HUD_PROGRESS | HUD_PLACE);
        HighDetailParts &= ~(HUD_PROGRESS | HUD_PLACE);
        break;
    case kGameModePracticeTimedRace: // ONLINE: nothing is left of what the game showed of one
    case kGameModePracticeRace:
        MediumDetailParts |= HUD_RACE_PARTS;
        HighDetailParts |= HUD_RACE_PARTS;
        break;
    case kGameModePracticeKnockdown: // ONLINE: counts down, as a showoff does
        LowDetailParts |= HUD_RACE_TIME | HUD_LAST_SECONDS;
        MediumDetailParts |= HUD_RACE_TIME | HUD_CHECKPOINT | HUD_LAST_SECONDS;
        HighDetailParts |= HUD_RACE_TIME | HUD_CHECKPOINT | HUD_LAST_SECONDS;
        break;
    case kGameModePracticeShowoff:
        LowDetailParts |= HUD_CHECKPOINT | HUD_LAST_SECONDS;
        MediumDetailParts |= HUD_SHOWOFF_PARTS;
        HighDetailParts |= HUD_SHOWOFF_PARTS;
        if (MedalScores[0] > 0 && gGameData.getRoster()->NumPlayers < 2) { // ONLINE: other courses have no medals; with others it goes by the place
            HighDetailParts |= HUD_MEDAL;
        }
        break;
    }
    if (gGameData.getRoster()->NoPoints) { // ONLINE: as in SSX Tricky's timed race
        MediumDetailParts &= ~(HUD_POINTS | HUD_TRICK_POINTS);
        HighDetailParts &= ~(HUD_POINTS | HUD_TRICK_POINTS);
    }
}

// Looks again for the places on the course that the progress bar marks.
void cHUDOverlay::onShow(int arg)
{
    findTrackMarkers();
}

// Finds the marks on the bar with the progress: the finish, and the checkpoints and laps from the paths' events. On
// Tokyo Megaplex each counts for all laps. Then clears the riders' part of the display.
void cHUDOverlay::findTrackMarkers()
{
    NumMarkers = 0;
    for (int i = 0; i < MAX_HUD_MARKERS; i++) {
        MarkerPositions[i] = 0.0f;
        MarkerTypes[i] = MARKER_NONE;
    }
    MarkerTypes[0] = NumMarkers = MARKER_FINISH; // 1 for both
    MarkerPositions[0] = 0.0f;
    int count = 1;
    for (int i = 0; i < gPaths.NumTrackPaths; i++) {
        ASSERT(count >= 0);
        ASSERT(i >= 0 && i < gPaths.NumTrackPaths);
        cEventPath* path = &gPaths.TrackPaths[i];
        float length = path->BaseDistanceLeft;
        tPathEventNode* event = path->Events;
        for (int j = 0; j < path->NumEvents; j++, event++) {
            switch (event->Type) {
            case PE_Checkpoint:
                if (gGameData.getRoster()->Laps > 1) {
                    float lapLength = gPaths.getMainPath()->BaseDistanceLeft;
                    for (int lap = 0; lap < gGameData.getRoster()->Laps; lap++) {
                        float position = length - event->ParamStart + lap * lapLength;
                        if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_CHECKPOINT)) {
                            MarkerTypes[count] = MARKER_CHECKPOINT;
                            MarkerPositions[count] = position;
                            count++;
                        }
                    }
                } else {
                    float position = length - event->ParamStart;
                    if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_CHECKPOINT)) {
                        MarkerTypes[count] = MARKER_CHECKPOINT;
                        MarkerPositions[count] = position;
                        count++;
                    }
                }
                break;
            case PE_Lap:
                if (gGameData.getRoster()->Laps > 1) {
                    float lapLength = gPaths.getMainPath()->BaseDistanceLeft;
                    for (int lap = 1; lap < gGameData.getRoster()->Laps; lap++) {
                        float position = length - event->ParamStart + lap * lapLength;
                        if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_LAP)) {
                            MarkerTypes[count] = MARKER_LAP;
                            MarkerPositions[count] = position;
                            count++;
                        }
                    }
                } else {
                    float position = length - event->ParamStart;
                    if (count < MAX_HUD_MARKERS && !hasMarkerNear(position, MARKER_LAP)) {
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
    for (int i = 0; i < 1; i++) {
        tHUDRider* rider = &Riders[i];
        cBoarder* boarder = gApplication.getGame()->getView(i)->Boarder;
        if (boarder) {
            rider->Boost = 0.0f;
            rider->TrickPower = 0.0f;
            for (int j = 0; j < NUM_HUD_METER_PARTS; j++) {
                rider->MeterParts[j].IsLit = 0;
                rider->MeterParts[j].Scale = gHUDMeterParts[j].EmptyScale;
            }
            rider->WipeoutFrames = 0;
            rider->WipeoutBlink = 0;
            rider->LeadTime = 1.0f;
            rider->PointsScale = 1.0f;
            rider->IsFast = 0;
            rider->SpeedBounceTime = 0.0f;
            rider->Medal = kHUDMedal_None;
            rider->MedalBounceTime = 0.0f;
            rider->LandingTime = 0.0f;
            rider->IsFakie = 0;
            for (int j = 0; j < gApplication.getGame()->AI->NumberOfRidersAllocated; j++) {
                rider->RiderDistances[j] = 0.0f;
            }
            for (int j = 0; j < MAX_HUD_MARKERS; j++) {
                rider->MarkerDistances[j] = MarkerPositions[j] - boarder->getTotalPathDistance();
            }
        }
    }
}

// Whether a marker of this type is within 500 units.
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

// Takes the parts for the detail that the pause menu offers.
void cHUDOverlay::chooseShownParts()
{
    if (gApplication.getGame()->getHUDDetail() == HUD_DETAIL_HIGH) {
        ShownParts = HighDetailParts;
    } else if (gApplication.getGame()->getHUDDetail() == HUD_DETAIL_MEDIUM) {
        ShownParts = MediumDetailParts;
    } else {
        ShownParts = LowDetailParts;
    }
}

// Counts the last ten seconds aloud and moves what the display shows of each rider: the points, the meter, the
// bounces, the distances on the bar and the medal.
void cHUDOverlay::updateOverlay()
{
    chooseShownParts();
    if (gApplication.getGame()->OverlayMan->isGamePaused()) {
        return;
    }
    switch (gGameData.getRoster()->Mode) {
    case kGameModePracticeFreeride:
    case kGameModePracticeTimedRace: // ONLINE: nothing is left of what the game showed of one
    case kGameModePracticeRace:
        break;
    case kGameModePracticeKnockdown: // ONLINE
    case kGameModePracticeShowoff: {
        int last = EA::Math::floatToInt(LastTime);
        int time = EA::Math::floatToInt(gApplication.getGame()->AI->EventTimer);
        if (time >= 1 && time <= 10 && time == last - 1) {
            for (int i = 0; i < 1; i++) {
                cBoarder* boarder = gApplication.getGame()->getView(i)->Boarder;
                if (boarder && boarder->FinishTime < 0) {
                    if (time == 10) {
                        gpBXAudio->SayTenSecondsLeft();
                    }
                    gpBXAudio->CountdownBeep();
                    break;
                }
            }
        }
        break;
    }
    }
    LastTime = EA::Math::floatToInt(gApplication.getGame()->AI->EventTimer);
    for (int i = 0; i < 1; i++) {
        cBoarder* boarder = gApplication.getGame()->getView(i)->Boarder;
        if (boarder) {
            tHUDRider* rider = &Riders[i];
            int state = boarder->ControlState;
            rider->WipeoutFrames = (rider->WipeoutFrames + 1) % 54;
            rider->WipeoutBlink = 0;
            rider->IsFakie = 0;
            if (state == CS_Wipeout || boarder->SurfaceType == eST_Reset) {
                if (rider->WipeoutFrames >= 0x13) {
                    rider->WipeoutBlink = 1;
                }
            } else {
                rider->WipeoutFrames = 0;
            }
            int points = boarder->getScoring()->getCurTrickPointsWithMult();
            if (points > 0 && points >= rider->CountedPoints) {
                float previous = rider->CountedPoints;
                rider->CountedPoints = slideTo(rider->CountedPoints, points, 50);
                rider->TrickPoints = boarder->getScoring()->getCurTrickPoints();
                if (ShownParts & HUD_TRICK_POINTS) {
                    if (rider->CountedPoints % 100 < EA::Math::floatToInt(previous) % 100) {
                        gpBXAudio->PlayPointsCount();
                    }
                }
            } else {
                rider->CountedPoints = 0;
                rider->TrickPoints = 0;
            }
            float shown = rateslide(rider->Boost, boarder->BoostPowerBar, 0.3f * (1.0f / 60.0f));
            if ((rider->Boost < 1.0f / 3.0f && shown >= 1.0f / 3.0f)
                || (rider->Boost < 2.0f / 3.0f && shown >= 2.0f / 3.0f)
                || (rider->Boost < 1.0f && shown >= 1.0f)) {
                gpBXAudio->PlayBoostSectionFull();
            }
            rider->Boost = shown;
            rider->TrickPower = rateslide(rider->TrickPower, boarder->getScoring()->getCurTrickPower(),
                                        0.3f * (1.0f / 60.0f));
            float first = rider->Boost;
            float second = rider->TrickPower;
            for (int j = 0; j < NUM_HUD_METER_PARTS; j++) {
                float part;
                if (first > 0.0f) {
                    if (!rider->MeterParts[j].IsLit) {
                        gpBXAudio->PlayMeterPart(j);
                    }
                    rider->MeterParts[j].IsLit = 1;
                    part = first / (1.0f / 14.0f);
                } else {
                    rider->MeterParts[j].IsLit = 0;
                    part = (second + first) / (1.0f / 14.0f);
                }
                part = bracket(0.0f, part, 1.0f);
                rider->MeterParts[j].Scale =
                    part * gHUDMeterParts[j].FullScale + (1.0f - part) * gHUDMeterParts[j].EmptyScale;
                first -= 1.0f / 14.0f;
            }
            rider->PointsScale = 1.0f;
            rider->LandingTime = 0.0f;
            const tScoreMessage* events = boarder->RiderMetrix.Messages;
            for (int j = 0; j < 10; j++) {
                const tScoreMessage& event = events[j];
                if (event.getType() == kHFX_EarnPoints || event.getType() == kHFX_EarnRepeatPoints) {
                    rider->PointsScale = getBounceOffset(event.Time / event.Duration, 0.6f) + 1.0f;
                    rider->LandingTime = event.Time / event.Duration;
                }
            }
            if (rider->SpeedBounceTime > 0.0f) {
                rider->SpeedBounceTime += 1.0f / 120.0f;
                if (rider->SpeedBounceTime > 1.0f) {
                    rider->SpeedBounceTime = 0.0f;
                }
            }
            if (boarder->Speed >= 3319.4443f) {
                if (!rider->IsFast) {
                    rider->SpeedBounceTime = 1.0f / 120.0f;
                    rider->IsFast = 1;
                }
            } else {
                rider->IsFast = 0;
            }
            float position = boarder->getDistanceLeft();
            if (boarder->FinishTime >= 0) {
                position = 0.0f;
            }
            for (int j = 0; j < gApplication.getGame()->AI->NumberOfRidersAllocated; j++) {
                float distance = gApplication.getGame()->getRider(j)->getDistanceLeft() - position;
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
            if (boarder->IsRidingFakie != boarder->Entry->Goofy) {
                rider->IsFakie = 1;
            }
            if (gGameData.getRoster()->Mode == kGameModePracticeShowoff) {
                const tRiderResult& stats = boarder->getRaceStats();
                if (rider->MedalBounceTime > 0.0f) {
                    rider->MedalBounceTime += 1.0f / 120.0f;
                    if (rider->MedalBounceTime > 1.0f) {
                        rider->MedalBounceTime = 0.0f;
                    }
                } else {
                    int score = stats.Score;
                    if (score >= (MedalScores[0]) && rider->Medal == kHUDMedal_Silver) {
                        rider->Medal = kHUDMedal_Gold;
                        rider->MedalBounceTime += 1.0f / 120.0f;
                    } else if (stats.Score >= (MedalScores[1]) && rider->Medal == kHUDMedal_Bronze) {
                        rider->Medal = kHUDMedal_Silver;
                        rider->MedalBounceTime += 1.0f / 120.0f;
                    } else if (stats.Score >= (MedalScores[2]) && rider->Medal == kHUDMedal_None) {
                        rider->Medal = kHUDMedal_Bronze;
                        rider->MedalBounceTime += 1.0f / 120.0f;
                    }
                }
            }
        }
    }
}

// The pictures of each view, unless the replay, the results, the pause menu or a lesson hides the display.
void cHUDOverlay::renderBack()
{
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    for (int i = 0; i < gApplication.getGame()->NumViews; i++) {
        tGameView* view = &gApplication.getGame()->Views[i];
        drawPictures(i, view->Window.Y * scaleY, view->Window.X * scaleX, view->Window.W * scaleX,
                      view->Window.H * scaleY);
    }
}

// The texts of each view, under the same conditions.
void cHUDOverlay::renderFront()
{
    gGraphicsMan.SetDrawLayer(HUD_LAYER_TEXT);
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    for (int i = 0; i < gApplication.getGame()->NumViews; i++) {
        tGameView* view = &gApplication.getGame()->Views[i];
        drawText(i, view->Window.Y * scaleY, view->Window.X * scaleX, view->Window.W * scaleX,
                      view->Window.H * scaleY);
    }
}

// The HUD's first layer: one view's pictures. The place, the medal so far, the boost meter with its top and its
// sparks, the fakie sign, the progress bar with the riders and the markers, the points of the trick being done and
// those just earned or lost, the words at a checkpoint and the count of the last ten seconds.
void cHUDOverlay::drawPictures(int index, float top, float left, float width, float height)
{
    cBoarder* boarder = gApplication.getGame()->getView(index)->Boarder;
    tHUDRider* rider = &Riders[index];
    float alpha;
    if (gApplication.getGame()->OverlayMan->isInputBlocked() || boarder->FinishTime >= 0) {
        alpha = 0.5f;
    } else {
        alpha = 1.0f;
    }
    float scaleY, scaleX;
    scaleX = width / 640.0f;
    scaleY = height / 480.0f;
    gGraphicsMan.SetBlendMode(GM_BLEND_ALPHA);
    gGraphicsMan.SetTextureClamp(GM_CLAMP_EDGE);
    if (ShownParts & HUD_PLACE) {
        const tHUDEntry entry = hudEntry(HUD_AT_PLACE);
        const tHUDEntry suffix = hudEntry(HUD_AT_PLACE_SUFFIX);
        float bounce = getBounceOffset(rider->LeadTime, 0.8f);
        float scale = entry.ScaleX + bounce;
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        int place = boarder->RaceRanking + 1;
        if (boarder->RaceRanking == 0) {
            drawPicture(this, PICTURE_DIGIT_1, left + entry.X, top + entry.Y, entry.Flags, scale, scale);
            drawPicture(this, PICTURE_ST, left + suffix.X, top + suffix.Y, suffix.Flags, suffix.ScaleX, suffix.ScaleX);
        } else {
            // only first place bounces
            if (place > 9) { // ONLINE: more ride than the game's six
                drawNumber(this, 0, place, entry.Flags, left + entry.X + roomForPlace(place), top + entry.Y, entry.ScaleX, entry.ScaleX, 0.0f);
            } else {
                drawPicture(this, boarder->RaceRanking + PICTURE_ALT_DIGIT_1, left + entry.X, top + entry.Y, entry.Flags,
                            entry.ScaleX, entry.ScaleX);
            }
            const float aside = roomForPlace(place); // ONLINE
            if (place >= 4) {
                place = 4;
            }
            drawPicture(this, place + PICTURE_ALT_ND - 2, left + suffix.X + aside, top + suffix.Y, suffix.Flags, suffix.ScaleX,
                        suffix.ScaleX);
        }
    }
    if (ShownParts & HUD_MEDAL) {
        int medal = rider->Medal;
        if (medal) {
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
            const tHUDEntry entry = hudEntry(HUD_AT_MEDAL);
            int shape = medal + PICTURE_MEDAL_BRONZE - kHUDMedal_Bronze;
            float scale = entry.ScaleX + getBounceOffset(rider->MedalBounceTime, 0.7f);
            // ONLINE: with others, the place has its corner, and the medal stands to the right of that
            const float aside = ShownParts & HUD_PLACE ? 100.0f : 0.0f;
            drawPicture(this, shape, left + entry.X + aside, top + entry.Y, entry.Flags, scale, scale);
        }
    }
    if (ShownParts & HUD_METER) {
        float meterAlpha = alpha;
        if (rider->MeterParts[0].Scale == gHUDMeterParts[0].EmptyScale) {
            meterAlpha = 0.5f;
        }
        const tHUDEntry meter = hudEntry(HUD_AT_METER);
        int last = -1;
        float x = meter.X + left;
        float y = meter.Y + top;
        gGraphicsMan.SetDrawLayer(HUD_LAYER_METER);
        for (int i = 0; i < NUM_HUD_METER_PARTS; i++) {
            float scale = meter.ScaleX;
            int shape = PICTURE_METER_EMPTY;
            if (rider->MeterParts[i].IsLit) {
                gShapeRenderer.setColour(meterAlpha, 1.0f, 1.0f, 1.0f);
                last = i;
                shape = gHUDMeterParts[i].Picture;
                scale *= rider->PointsScale;
            } else {
                gShapeRenderer.setColour(meterAlpha, 1.0f, 1.0f, 1.0f);
            }
            float size = rider->MeterParts[i].Scale;
            drawPicture(this, shape, x + gHUDMeterParts[i].X, y + gHUDMeterParts[i].Y, PICTURE_CENTRED, scale * size,
                        size);
        }
        gGraphicsMan.SetDrawLayer(HUD_LAYER_LINES);
        gShapeRenderer.setColour(meterAlpha, 1.0f, 1.0f, 1.0f);
        {
            const tHUDEntry part = hudEntry(HUD_AT_METER_LINE);
            drawPicture(this, PICTURE_LONG_LINE, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
        }
        {
            const tHUDEntry part = hudEntry(HUD_AT_METER_OTHER_LINE);
            drawPicture(this, PICTURE_LONG_LINE, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
        }
        gGraphicsMan.SetDrawLayer(HUD_LAYER_PICTURES);
        {
            const tHUDEntry part = hudEntry(HUD_AT_METER_SECTION_LOW);
            drawPicture(this, PICTURE_METER_SECTION_LOW, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
        }
        {
            const tHUDEntry part = hudEntry(HUD_AT_METER_SECTION_MEDIUM);
            drawPicture(this, PICTURE_METER_SECTION_MEDIUM, x + part.X, y + part.Y, part.Flags, part.ScaleX,
                        part.ScaleY);
        }
        {
            const tHUDEntry part = hudEntry(HUD_AT_METER_SECTION_HIGH);
            drawPicture(this, PICTURE_METER_SECTION_HIGH, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
        }
        const tHUDEntry icon = hudEntry(HUD_AT_METER_TOP);
        float iconScale = icon.ScaleX * rider->PointsScale;
        drawPicture(this, PICTURE_METER_TOP, x + icon.X, y + icon.Y, icon.Flags, iconScale, iconScale);
        int shape = PICTURE_METER_TOP_EMPTY;
        if (last != -1) {
            shape = PICTURE_METER_TOP_LOW;
            if (last >= 6) {
                shape = PICTURE_METER_TOP_HIGH;
                if (!(10 < last)) {
                    shape = PICTURE_METER_TOP_MEDIUM;
                }
            }
        }
        gShapeRenderer.setColour(meterAlpha, 1.0f, 1.0f, 1.0f);
        drawPicture(this, shape, x + icon.X, y + icon.Y, icon.Flags, iconScale, iconScale);
        if (0.0f < rider->LandingTime) {
            int frame = static_cast<int>(rider->LandingTime * 14.0f) % 7;
            gGraphicsMan.SetDrawLayer(HUD_LAYER_SPARKS);
            switch (frame) {
            case 6:
            case 5: {
                const tHUDEntry part = hudEntry(HUD_AT_SPARK_4);
                drawPicture(this, PICTURE_SPARK_3, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
            }
            case 4: {
                const tHUDEntry part = hudEntry(HUD_AT_SPARK_3);
                drawPicture(this, PICTURE_SPARK_2, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
            }
            case 3: {
                const tHUDEntry part = hudEntry(HUD_AT_SPARK_2);
                drawPicture(this, PICTURE_SPARK_1, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
            }
            case 2: {
                const tHUDEntry part = hudEntry(HUD_AT_SPARK_1);
                drawPicture(this, PICTURE_SPARK_1, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
            }
            case 1: {
                const tHUDEntry part = hudEntry(HUD_AT_SPARK_0);
                drawPicture(this, PICTURE_SPARK_0, x + part.X, y + part.Y, part.Flags, part.ScaleX, part.ScaleY);
            }
            case 0:
                break;
            }
        }
    }
    if ((ShownParts & HUD_FAKIE) && rider->IsFakie) {
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        const tHUDEntry entry = hudEntry(HUD_AT_FAKIE);
        drawPicture(this, PICTURE_FAKIE, left + entry.X, top + entry.Y, entry.Flags, entry.ScaleX, entry.ScaleY);
    }
    if (ShownParts & HUD_PROGRESS) {
        int side = 0;
        float lapLength = gPaths.getMainPath()->BaseDistanceLeft;
            const tHUDEntry bar = hudEntry(HUD_AT_PROGRESS);
        gGraphicsMan.SetDrawLayer(HUD_LAYER_OWN_MARKER);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        if (!side) {
            drawPicture(this, PICTURE_OWN_MARKER_LEFT, bar.X, bar.Y - 14.0f, bar.Flags, bar.ScaleX, bar.ScaleY);
        } else {
            drawPicture(this, PICTURE_OWN_MARKER_RIGHT, bar.X, bar.Y - 14.0f, bar.Flags, bar.ScaleX, bar.ScaleY);
        }
        for (int i = 0; i < gApplication.getGame()->AI->NumberOfRidersAllocated; i++) {
            cBoarder* other = gApplication.getGame()->getRider(i);
            if (other != boarder && 0.0f < lapLength) {
                float distance = rider->RiderDistances[i];
                distance /= 20000.0f;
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
                    if (other->Entry->Rider >= 0) {
                        gGraphicsMan.SetDrawLayer(HUD_LAYER_PLAYERS);
                        drawPicture(this, side + PICTURE_PLAYER_MARKER_LEFT, bar.X, bar.Y + offset - 14.0f, bar.Flags,
                                    bar.ScaleX, bar.ScaleY);
                    } else {
                        gGraphicsMan.SetDrawLayer(HUD_LAYER_COMPUTERS);
                        drawPicture(this, side + PICTURE_COMPUTER_MARKER_LEFT, bar.X, bar.Y + offset - 10.0f, bar.Flags,
                                    bar.ScaleX, bar.ScaleY);
                    }
                }
            }
        }
        gGraphicsMan.SetDrawLayer(HUD_LAYER_MARKERS);
        for (int j = 0; j < NumMarkers; j++) {
            float distance = rider->MarkerDistances[j];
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
                } else if (1.0f < fade) {
                    fade = 0.0f;
                } else {
                    fade = (1.0f - fade) * alpha;
                }
                gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                int shape = 0;
                switch (MarkerTypes[j]) {
                case MARKER_FINISH:
                    if (0.0f < offset) {
                        offset = 0.0f;
                    }
                    shape = PICTURE_FINISH_MARKER;
                    break;
                case MARKER_CHECKPOINT:
                case MARKER_LAP:
                    shape = PICTURE_CHECKPOINT_MARKER;
                    break;
                }
                switch (gHUDLayout) {
                case HUD_LAYOUT_FULL:
                    drawPicture(this, shape, bar.X, bar.Y + offset, PICTURE_FROM_RIGHT, bar.ScaleX, bar.ScaleY);
                    drawPicture(this, shape, bar.X, bar.Y + offset, 0, bar.ScaleX, bar.ScaleY);
                    break;
                case HUD_LAYOUT_LEFT:
                    drawPicture(this, shape, bar.X, bar.Y + offset, PICTURE_FROM_RIGHT, bar.ScaleX, bar.ScaleY);
                    break;
                case HUD_LAYOUT_RIGHT:
                    drawPicture(this, shape, bar.X, bar.Y + offset, 0, bar.ScaleX, bar.ScaleY);
                    break;
                default:
                    shape = 0;
                    break;
                }
            }
        }
        gGraphicsMan.SetDrawLayer(HUD_LAYER_LINES);
        gGraphicsMan.SetPixelTest(GM_DEPTHTEST_GEQUAL, GM_ALPHATEST_NONE, 0.08f);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        const tHUDEntry icon = hudEntry(HUD_AT_PROGRESS_LINE);
        if (0.0f < icon.ScaleX) {
            drawPicture(this, PICTURE_LONG_LINE, left + icon.X, top + icon.Y, icon.Flags, icon.ScaleX, icon.ScaleY);
            const tHUDEntry second = hudEntry(HUD_AT_PROGRESS_OTHER_LINE);
            drawPicture(this, PICTURE_LONG_LINE, left + second.X, top + second.Y, second.Flags, second.ScaleX,
                        second.ScaleY);
        }
        gGraphicsMan.SetPixelTest(GM_DEPTHTEST_GEQUAL, GM_ALPHATEST_GREATER, 0.08f);
    }
    if (gApplication.getGame()->OverlayMan->isGamePaused()) {
        return;
    }
    if (ShownParts & HUD_TRICK_POINTS) {
        const tHUDEntry total = hudEntry(HUD_AT_TRICK_POINTS);
        if (rider->TrickPoints > 0) {
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
            drawNumber(this, 0, rider->TrickPoints, total.Flags, left + total.X, top + total.Y, total.ScaleX,
                       total.ScaleX, 0.0f);
        }
        if (boarder->FinishTime < 0) {
            for (int i = 0; i < 10; i++) {
                const tScoreMessage* events = boarder->getScoring()->Messages;
                const tScoreMessage& event = events[i];
                int type = event.Type;
                if (event.getType() == kHFX_EarnPoints || event.getType() == kHFX_EarnRepeatPoints) {
                    const tHUDEntry target = hudEntry(HUD_AT_POINTS);
                    float time = event.Time / event.Duration;
                    float x = left + total.X + (target.X - total.X) * time;
                    float y = top + total.Y + (target.Y - total.Y) * time;
                    float scale = 1.0f - time * 0.5f;
                    scale *= rider->PointsScale * total.ScaleY;
                    float fade = (1.0f - time) * alpha;
                    if (type == kHFX_EarnRepeatPoints) {
                        gShapeRenderer.setColour(fade, 1.0f, 0.5f, 0.5f);
                    } else {
                        gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                    }
                    drawNumber(this, 1, event.Value, total.Flags, x, y, scale * total.ScaleX, scale * total.ScaleX,
                               0.0f);
                } else if (type == kHFX_LosePoints) {
                    float time = event.Time / event.Duration;
                    gShapeRenderer.setColour((1.0f - time) * alpha, 1.0f, 1.0f, 1.0f);
                    drawNumber(this, 0, event.Value, total.Flags, left + total.X, top + total.Y, total.ScaleX,
                               total.ScaleX, time);
                } else if (type == 14) {
                    float time = event.Time / event.Duration;
                    const tHUDEntry target = hudEntry(HUD_AT_TRICK_PICTURE);
                    gShapeRenderer.setColour((1.0f - time) * alpha, 1.0f, 1.0f, 1.0f);
                    float scale = target.ScaleX + time * 0.75f;
                    drawPicture(this, 36, left + target.X, top + target.Y, target.Flags, scale, scale);
                }
            }
        }
    }
    if (ShownParts & HUD_CHECKPOINT) {
        for (int i = 0; i < 10; i++) {
            const tScoreMessage* events = boarder->getScoring()->Messages;
            const tHUDEntry entry = hudEntry(HUD_AT_CHECKPOINT);
            if (events[i].Type == kHFX_CheckpointTime) {
                float time = events[i].Time / events[i].Duration * 2.0f;
                float x = left + entry.X;
                float y = top + entry.Y;
                if (time < 1.0f) {
                    gShapeRenderer.setColour((1.0f - time) * alpha, 1.0f, 1.0f, 1.0f);
                    drawPicture(this, PICTURE_CHECKPOINT_TIME, x, y, entry.Flags, scaleX, scaleY);
                }
            } else if (events[i].Type == kHFX_CheckpointLead) {
                float time = events[i].Time / events[i].Duration * 2.0f;
                float x = left + entry.X;
                float y = top + entry.Y;
                if (time < 1.0f) {
                    gShapeRenderer.setColour((1.0f - time) * alpha, 1.0f, 1.0f, 1.0f);
                    drawPicture(this, PICTURE_CHECKPOINT_LEAD, x, y, entry.Flags, scaleX, scaleY);
                }
            }
        }
    }
    if (ShownParts & HUD_LAST_SECONDS) {
        if (!boarder->hasFinishedWaiting() && boarder->FinishTime < 0) {
            float time = gApplication.getGame()->AI->EventTimer;
            if (time < 11.0f && 1.0f < time) {
                const tHUDEntry entry = hudEntry(HUD_AT_LAST_SECONDS);
                int seconds = EA::Math::floatToInt(time);
                float part = time - static_cast<float>(seconds);
                gShapeRenderer.setColour(part * alpha, 230.0f / 255.0f, 24.0f / 255.0f, 24.0f / 255.0f);
                float scale = entry.ScaleX + (1.0f - part);
                drawNumber(this, 0, seconds, entry.Flags, left + entry.X, top + entry.Y, scale, scale, 0.0f);
            }
        }
    }
}

// The HUD's second layer: one view's texts (time, speed, rider count, laps, score, combo, trick name, score
// events, the progress bar's captions, the medal to beat) and the replay error.
void cHUDOverlay::drawText(int index, float top, float left, float width, float height)
{
    cFont* font = gApplication.getGame()->TitleFont;
    cBoarder* boarder = gApplication.getGame()->getView(index)->Boarder;
    tHUDRider* rider = &Riders[index];
    float alpha;
    if (gApplication.getGame()->OverlayMan->isInputBlocked() || boarder->FinishTime >= 0) {
        alpha = 0.5f;
    } else {
        alpha = 1.0f;
    }
    gGraphicsMan.SetDrawLayer(HUD_LAYER_TEXT);
    TimeScale = 0.0f; // ONLINE
    if (ShownParts & HUD_RACE_TIME) {
        const tHUDEntry entry = hudEntry(HUD_AT_RACE_TIME);
        float fade = alpha;
        int time = boarder->getRaceTime();
        unsigned short text[kTextSize];
        formatTime(time, text);
        float x = left + entry.X;
        float timeX = x;
        if (entry.Flags & PICTURE_CENTRED) {
            int textWidth = font->textExtent("TIME", 0, entry.ScaleX);
            timeX = x - 50.0f;
            x -= textWidth * 0.5f;
        }
        gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
        font->textShadowed(entry.ScaleX, timeX, top + entry.Y, text);
        TimeEnd = timeX + font->textExtent(steadyDigits(text), 0, entry.ScaleX), TimeTop = top + entry.Y, TimeScale = entry.ScaleX; // ONLINE
        font->textShadowed(entry.ScaleY, x, top + entry.Y - 24.0f, "TIME");
    }
    if (ShownParts & HUD_SPEED) {
        char speedText[32];
        char unit[32];
        float speed;
        if (gGameData.IsMetric) {
            speed = boarder->Speed * (0.01f * 0.001f * 3600.0f);
            sprintf(speedText, "%d", static_cast<int>(speed));
            sprintf(unit, " km/h");
        } else {
            speed = boarder->Speed * (0.022369362f);
            sprintf(speedText, "%d", static_cast<int>(speed));
            sprintf(unit, " mph");
        }
        const tHUDEntry entry = hudEntry(HUD_AT_SPEED);
        float bounce = getBounceOffset(rider->SpeedBounceTime, 1.5f);
        float x = left + entry.X;
        float textWidth = font->textExtent(speedText, 0, entry.ScaleX + bounce);
        float drop = font->MaxCharHeight * (entry.ScaleY + bounce) - font->MaxCharHeight;
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        font->textShadowed(entry.ScaleX + bounce, x - textWidth, top + entry.Y - drop, speedText);
        font->textShadowed(entry.ScaleY + bounce, left + entry.X, top + entry.Y - drop + 4.0f, unit);
    }
    if ((ShownParts & (HUD_PLACE | HUD_MEDAL)) == HUD_PLACE) {
        char count[16]; // ONLINE: more ride than the game's six
        sprintf(count, "/%d", gApplication.getGame()->AI->NumberOfRidersAllocated);
        const tHUDEntry entry = hudEntry(HUD_AT_NUM_RIDERS);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        font->textShadowed(entry.ScaleX, left + entry.X + roomForPlace(boarder->RaceRanking + 1), top + entry.Y, count);
    }
    if (ShownParts & HUD_LAPS_LEFT) {
        for (int i = 0; i < 10; i++) {
            const tScoreMessage& event = boarder->getScoring()->Messages[i];
            if (event.Type == kHFX_LapsLeft) {
                float time = event.Time / event.Duration;
                const tHUDEntry entry = hudEntry(HUD_AT_LAPS_LEFT);
                int left_ = event.Value - 1;
                float scale = entry.ScaleY + time * 2.0f;
                float fade = (1.0f - time) * alpha;
                char text[64];
                if (left_ == 1) {
                    sprintf(text, "FINAL LAP");
                } else {
                    sprintf(text, "%d LAPS TO GO", left_);
                }
                int textWidth = font->textExtent(text, 0, scale);
                gShapeRenderer.setColour(fade, 1.0f, 224.0f / 255.0f, 35.0f / 255.0f);
                font->textShadowed(scale, left + entry.X - textWidth * 0.5f, top + entry.Y, text);
                break;
            }
        }
    }
    if (ShownParts & HUD_POINTS) {
        const tHUDEntry entry = hudEntry(HUD_AT_POINTS);
        char score[32];
        sprintf(score, "%d", boarder->getRaceStats().Score);
        float x = left + entry.X;
        if (entry.Flags & PICTURE_FROM_RIGHT) {
            x -= font->textExtent("SCORE", 0, entry.ScaleX);
        }
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        font->textShadowed(entry.ScaleX, x, top + entry.Y, "SCORE");
        float scale = entry.ScaleY * rider->PointsScale;
        float scoreX = left + entry.X;
        if (entry.Flags & PICTURE_FROM_RIGHT) {
            scoreX -= font->textExtent(score, 0, scale);
        }
        if (rider->PointsScale != 1.0f) {
            gShapeRenderer.setColour(alpha, 0.0f, 1.0f, 0.0f);
        } else {
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        }
        font->textShadowed(scale, scoreX, top + entry.Y + 18.0f, score);
    }
    if (ShownParts & HUD_MULTIPLIER) {
        for (int i = 0; i < 10; i++) {
            const tScoreMessage& event = boarder->getScoring()->Messages[i];
            if (event.Type == kHFX_TrickMultiplier) {
                const tHUDEntry entry = hudEntry(HUD_AT_MULTIPLIER);
                if (event.Value == 2) {
                    gShapeRenderer.setColour(alpha, 1.0f, 224.0f / 255.0f, 35.0f / 255.0f);
                } else if (event.Value == 3) {
                    gShapeRenderer.setColour(alpha, 1.0f, 120.0f / 255.0f, 10.0f / 255.0f);
                } else if (event.Value == 5) {
                    gShapeRenderer.setColour(alpha, 253.0f / 255.0f, 0.0f, 0.0f);
                }
                char combo[4];
                combo[0] = 'X';
                int value = event.Value;
                combo[1] = value + '0';
                combo[2] = 0;
                int textWidth = font->textExtent(combo, 0, entry.ScaleX);
                font->textShadowed(entry.ScaleX, left + entry.X - textWidth * 0.5f, top + entry.Y, combo);
                break;
            }
        }
    }
    if (ShownParts & HUD_TRICK_NAME) {
        int flags;
        const char* trick = boarder->getScoring()->getShownTrickName(&flags);
        tARGB colour(alpha, 1.0f, 221.0f / 255.0f, 0.0f);
        const tHUDEntry entry = hudEntry(HUD_AT_TRICK_NAME);
        if (trick) {
            drawWrappedText(trick, left + entry.X, top + height - entry.Y, width * 0.5f, entry.ScaleX, colour,
                            entry.Flags);
        }
    }
    if (ShownParts & HUD_CHECKPOINT) {
        for (int i = 0; i < 10; i++) {
            const tScoreMessage& event = boarder->getScoring()->Messages[i];
            unsigned short text[kTextSize];
            if (event.Type == kHFX_CheckpointTime) {
                const tHUDEntry entry = hudEntry(HUD_AT_CHECKPOINT);
                float time = event.Time / event.Duration * 2.0f;
                if (time > 1.0f) {
                    usprintf(text, "%d seconds", event.Value);
                    float x = left + entry.X;
                    float textWidth = font->textExtent(text, 0, entry.ScaleY);
                    font->textShadowed(entry.ScaleY, x - textWidth * 0.5f,
                                       top + entry.Y - font->MaxCharHeight * entry.ScaleY * 0.5f, text);
                }
                break;
            } else if (event.Type == kHFX_CheckpointLead) {
                const tHUDEntry entry = hudEntry(HUD_AT_CHECKPOINT);
                float time = event.Time / event.Duration * 2.0f;
                if (time > 1.0f) {
                    time -= 1.0f;
                    float fade = (1.0f - time) * alpha;
                    if (event.Value < 0) {
                        gShapeRenderer.setColour(fade, 1.0f, 0.0f, 0.0f);
                        text[0] = '-';
                        formatTime(-event.Value, text + 1);
                    } else {
                        gShapeRenderer.setColour(fade, 0.0f, 1.0f, 0.0f);
                        text[0] = '+';
                        formatTime(event.Value, text + 1);
                    }
                    float x = left + entry.X;
                    float textWidth = font->textExtent(text, 0, entry.ScaleY);
                    font->textShadowed(entry.ScaleY, x - textWidth * 0.5f,
                                       top + entry.Y - font->MaxCharHeight * entry.ScaleY * 0.5f, text);
                }
                break;
            }
        }
    }
    if (ShownParts & HUD_PROGRESS) {
        const tHUDEntry entry = hudEntry(HUD_AT_PROGRESS);
        gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
        // The view's index is used again as the counter.
        for (index = 0; index < NumMarkers; index++) {
            float distance = rider->MarkerDistances[index];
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
                } else if (1.0f < fade) {
                    fade = 0.0f;
                } else {
                    fade = (1.0f - fade) * alpha;
                }
                gShapeRenderer.setColour(fade, 1.0f, 1.0f, 1.0f);
                float y = entry.Y - font->MaxCharHeight;
                float x = entry.X;
                switch (MarkerTypes[index]) {
                case MARKER_FINISH: {
                    float textWidth = font->textExtent("FINISH", 0, 1.0f);
                    if (0.0f < offset) {
                        offset = 0.0f;
                    }
                    switch (gHUDLayout) {
                    case HUD_LAYOUT_FULL:
                        x -= textWidth * 0.5f;
                        break;
                    case HUD_LAYOUT_LEFT:
                        x -= textWidth + 3.0f;
                        break;
                    case HUD_LAYOUT_RIGHT:
                        x += 3.0f;
                        break;
                    default:
                        ASSERT(0);
                        break;
                    }
                    font->textShadowed(1.0f, x, y + offset, "FINISH");
                    break;
                }
                case MARKER_CHECKPOINT: {
                    float textWidth = font->textExtent("CHECKPOINT", 0, 1.0f);
                    switch (gHUDLayout) {
                    case HUD_LAYOUT_FULL:
                        x -= textWidth * 0.5f;
                        break;
                    case HUD_LAYOUT_LEFT:
                        x -= textWidth + 3.0f;
                        break;
                    case HUD_LAYOUT_RIGHT:
                        x += 3.0f;
                        break;
                    default:
                        ASSERT(0);
                        break;
                    }
                    font->textShadowed(1.0f, x, y + offset, "CHECKPOINT");
                    break;
                }
                case MARKER_LAP: {
                    float textWidth = font->textExtent("LAP", 0, 1.0f);
                    switch (gHUDLayout) {
                    case HUD_LAYOUT_FULL:
                        x -= textWidth * 0.5f;
                        break;
                    case HUD_LAYOUT_LEFT:
                        x -= textWidth + 3.0f;
                        break;
                    case HUD_LAYOUT_RIGHT:
                        x += 3.0f;
                        break;
                    default:
                        ASSERT(0);
                        break;
                    }
                    font->textShadowed(1.0f, x, y + offset, "LAP");
                    break;
                }
                case MARKER_NONE:
                default:
                    ASSERT(0);
                    break;
                }
            }
        }
    }
    if (ShownParts & HUD_MEDAL) {
        if (gApplication.getGame()->AI->NumberOfRidersAllocated == 1) {
            const tHUDEntry entry = hudEntry(HUD_AT_MEDAL_NAME);
            char reason[48];
            char needed[16];
            char name[16];
            char heading[16];
            sprintf(heading, "MEDAL");
            switch (rider->Medal) {
            case kHUDMedal_Gold:
                sprintf(name, "GOLD");
                break;
            case kHUDMedal_Silver:
                sprintf(name, "SILVER");
                sprintf(reason, "FOR GOLD");
                sprintf(needed, "%d", MedalScores[0]);
                break;
            case kHUDMedal_Bronze:
                sprintf(name, "BRONZE");
                sprintf(reason, "FOR SILVER");
                sprintf(needed, "%d", MedalScores[1]);
                break;
            case kHUDMedal_None:
                sprintf(reason, "FOR BRONZE");
                sprintf(needed, "%d", MedalScores[2]);
                break;
            default:
                ASSERT(0);
                break;
            }
            gShapeRenderer.setColour(alpha, 1.0f, 1.0f, 1.0f);
            if (rider->MedalBounceTime != 0.0f) {
                float bounce = getBounceOffset(rider->MedalBounceTime, 0.7f);
                float nameScale = entry.ScaleX + bounce;
                float headingScale = entry.ScaleY + bounce;
                font->textShadowed(nameScale, left + entry.X, top + entry.Y - font->MaxCharHeight * nameScale, name);
                font->textShadowed(headingScale, left + entry.X, top + entry.Y, heading);
            } else if (rider->Medal < kHUDMedal_Gold) {
                const tHUDEntry next =
                    rider->Medal == kHUDMedal_None ? hudEntry(HUD_AT_FIRST_GOAL) : hudEntry(HUD_AT_NEXT_GOAL);
                float scale = next.ScaleX;
                float height = font->MaxCharHeight * scale;
                font->textShadowed(scale, left + next.X, top + next.Y - height, reason);
                font->textShadowed(next.ScaleY, left + next.X, top + next.Y, needed);
            }
        }
    }
}

// A swing that dies out, for the first quarter of the time.
float cHUDOverlay::getBounceOffset(float time, float scale)
{
    if (time > 0.25f) {
        return 0.0f;
    }
    float angle = time * EA::Math::kPi * 4.0f;
    float size = (1.0f - time) * 0.5f;
    if (size < 0.05f) {
        return 0.0f;
    }
    return fSin(angle) * size * scale;
}
} // namespace ssx::online::ssx1::hud
