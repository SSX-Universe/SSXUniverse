// Copied from SSX (2000)'s decomp (sound/speechintros.cpp): changed only to run in SSX Online (// ONLINE:).
#include "bxaudio.h"
#include "bxspeech.h"

namespace ssx::online::ssx1::sound {
// Descriptive file name. A file of its own between sound/bxspeech and sound/asyncsys: bxspeech's static
// initialiser and tail inline end at 0x1F2AB0, and this file's static initialiser is at 0x1F3258. It has seven
// more event functions for the speech library and four members of cBXAudio that send them.

// The game's settings object (see sound/bxaudio.cpp).

// The event functions take their values by address, as generated C code does; they keep C names here.
void addRoundIntroEvent(int* p0, int* p1, int* p2);
void addTrackIntroEvent(int* p0);
void addEventIntroEvent(int* p0, int* p1, int* p2);
void func_001F2BD0(int* p0, int* p1, int* p2, int* p3);
void func_001F2C40(int* p0, int* p1, int* p2);
void addSignOffEvent(int* p0, int* p1);
void addPathRemarkEvent(int* p0, int* p1, int p2, int* p3, int* p4);

int getTrackSpeechBit(int value);

// Descriptive name: the game's replay (as in sound/bxspeech).
static inline cReplay* getReplay()
{
    cGame* game = gApplication.getGame();
    cReplay* replay = game->Replay;
    ASSERT(game != 0);
    return replay;
}

// The announcer's introduction of a round: bits for the course, the pair of rounds and the round.
void addRoundIntroEvent(int* p0, int* p1, int* p2)
{
    tSpeechEvent event;
    event.Data[0] = kSpeechEvent_PAIntro;
    event.Data[1] = *p0;
    event.Data[2] = *p1;
    event.Data[3] = *p2;
    iSPCH_AddEvent(&event);
}

void addTrackIntroEvent(int* p0)
{
    tSpeechEvent event;
    event.Data[0] = kSpeechEvent_PARaceStart;
    event.Data[1] = *p0;
    iSPCH_AddEvent(&event);
}

// The announcer's introduction of a venue: bits for the course and the pair of rounds, and a set of bits that also
// goes by the course.
void addEventIntroEvent(int* p0, int* p1, int* p2)
{
    tSpeechEvent event;
    event.Data[0] = kSpeechEvent_PAVenueIntro;
    event.Data[1] = *p0;
    event.Data[2] = *p1;
    event.Data[3] = *p2;
    iSPCH_AddEvent(&event);
}

// An event of the announcer, 0x4014, with four values; nothing calls it.
void func_001F2BD0(int* p0, int* p1, int* p2, int* p3)
{
    tSpeechEvent event;
    event.Data[0] = 0x4014;
    event.Data[1] = *p0;
    event.Data[2] = *p1;
    event.Data[3] = *p2;
    event.Data[4] = *p3;
    iSPCH_AddEvent(&event);
}

// An event of the announcer, 0x4017, with three values; nothing calls it.
void func_001F2C40(int* p0, int* p1, int* p2)
{
    tSpeechEvent event;
    event.Data[0] = 0x4017;
    event.Data[1] = *p0;
    event.Data[2] = *p1;
    event.Data[3] = *p2;
    iSPCH_AddEvent(&event);
}

void addSignOffEvent(int* p0, int* p1)
{
    tSpeechEvent event;
    event.Data[0] = kSpeechEvent_PASignOff;
    event.Data[1] = *p0;
    event.Data[2] = *p1;
    iSPCH_AddEvent(&event);
}

// The announcer's remark on how a rider is placed: bits for the course, the kind of place, the rider, a set that is
// always 2, and bits for the place.
void addPathRemarkEvent(int* p0, int* p1, int p2, int* p3, int* p4)
{
    tSpeechEvent event;
    event.Data[0] = kSpeechEvent_PACheckpointStatus;
    event.Data[1] = *p0;
    event.Data[2] = *p1;
    event.Data[3] = p2;
    event.Data[4] = *p3;
    event.Data[5] = *p4;
    iSPCH_AddEvent(&event);
}

// The speech library's bit for a track.
int getTrackSpeechBit(int value)
{
    switch (value) {
    case kVenueSnowdream:
        return 0x40;
    case kVenueElysiumAlps:
        return 0x80;
    case kVenueTokyoMegaplex:
        return 0x100;
    case kVenueMesablanca:
        return 1;
    case kVenuePipedream:
    case kVenueAlohaIceJam:
    case kVenueBigAirDome:
    case kVenueUntracked:
    case kVenueWarmUp:
        return 0x10;
    case kVenueMerquryCity:
        return 4;
    }
    return 0;
}

// Introduces the venue, in races only.
void cBXAudio::SayEventIntro()
{
    switch (gGameData.getMode()) {
    case kGameModePracticeKnockdown:
    case kGameModePracticeRace:
    case kGameModeCircuitRace: {
        int tracks = 0;
        int places = 0;
        int events = 0;
        tracks |= getTrackSpeechBit(gGameData.getTrack());
        switch (getCircuitRound(&gGameData)) {
        case 0:
        case 1:
            places |= 1;
            break;
        case 2:
        case 3:
            places |= 2;
            break;
        default:
            places |= 1;
            break;
        }
        switch (gGameData.getTrack()) {
        case kVenueSnowdream:
            events |= 4;
            break;
        case kVenueMesablanca:
            events |= 0x10;
            break;
        case kVenueRamstein:
            events |= 8;
            break;
        case kVenuePipedream:
            events |= 0x800;
            break;
        case kVenueTokyoMegaplex:
            events |= 1;
            break;
        case kVenueElysiumAlps:
            events |= 0x20;
            break;
        case kVenueAlohaIceJam:
            events |= 0x40;
            break;
        case kVenueBigAirDome:
            events |= 0x800;
            break;
        case kVenueMerquryCity:
            events |= 2;
            break;
        case kVenueUntracked:
            events |= 0x800;
            break;
        case kVenueWarmUp:
            events |= 0x200;
            break;
        }
        events |= 0xC00;
        addEventIntroEvent(&tracks, &places, &events);
        break;
    }
    }
}

// Descriptive name. An inline: retail forms the object's address and then the part's.
static inline tRaceRoster& getCourse(cGameData& data)
{
    return data.Roster;
}
void cBXAudio::SayRoundIntro()
{
    if (getCourse(gGameData).getMode() == kGameModeCircuitRace) {
        int tracks = 0;
        int places = 0;
        int position = 0;
        tracks |= getTrackSpeechBit(getCourse(gGameData).getTrack());
        int place = getCircuitRound(&gGameData);
        switch (place) {
        case 0:
        case 1:
            places |= 1;
            break;
        case 2:
        case 3:
            places |= 2;
            break;
        }
        switch (place) {
        case 0:
            position |= 1;
            break;
        case 1:
            position |= 2;
            break;
        case 2:
            position |= 4;
            break;
        case 3:
            position |= 8;
            break;
        }
        addRoundIntroEvent(&tracks, &places, &position);
    }
}

// Announces the start on this course, in races only.
void cBXAudio::SayTrackIntro()
{
    switch (gGameData.getMode()) {
    case kGameModePracticeKnockdown:
    case kGameModePracticeRace:
    case kGameModeCircuitRace: {
        int tracks = 0;
        tracks |= getTrackSpeechBit(gGameData.getTrack());
        addTrackIntroEvent(&tracks);
        break;
    }
    }
}

// Says how the rider in focus is placed, at a mark on the path or at the finish; not in a replay that runs by itself,
// nor when he rides alone. There is no bit for the seventh place.
void cBXAudio::SayPathRemark(int kind)
{
    if (gGameData.getMode() == kGameModePracticeFreeride) { // ONLINE: nobody is placed there, and there can be several
        return;
    }
    if (getReplay() == 0 || getReplay()->AutoReplay == 0) {
        if (gApplication.getGame()->AI->getNumRiders() != 1) {
            int tracks = 0;
            int kinds = 0;
            int events = 0;
            int places = 0;
            tracks |= getTrackSpeechBit(gGameData.Roster.Announcer); // ONLINE: getTrack() in the game
            switch (kind) {
            case PE_StandingRemark:
                kinds |= 9;
                break;
            case PE_FinishLine:
                kinds |= 4;
                break;
            }
            cBoarder* rider = GetFocusRider();
            int character = rider->Entry->Speaker;
            events |= 2;
            const int& ranking = rider->RaceRanking;
            switch (ranking) {
            case 0:
                places |= kSpeechPlace_First;
                break;
            case 1:
                places |= kSpeechPlace_Second;
                break;
            case 2:
                places |= kSpeechPlace_Third;
                break;
            case 3:
                places |= kSpeechPlace_Fourth;
                break;
            case 4:
                places |= kSpeechPlace_Fifth;
                break;
            case 5:
                places |= kSpeechPlace_Sixth;
                break;
            case 7:
                places |= kSpeechPlace_Last;
                break;
            }
            addPathRemarkEvent(&tracks, &kinds, character, &events, &places);
        }
    }
}

// Emitted for the statics of ui/overlaycolours.h (as sound/bxaudio's is: splat leaves the address of the third
// as raw numbers in retail's listing, which the checker can't pair with OverlayYellow).

} // namespace ssx::online::ssx1::sound
