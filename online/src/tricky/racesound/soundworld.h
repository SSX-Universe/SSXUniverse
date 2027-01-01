#pragma once

// What stands in for the game and its sound library around the copies in this folder: what they ask of a rider, of the race and of
// its settings, with the library itself in ../../ea/sound. This file is
// ours. All of it is for one race at a time (../sounds.cpp).
#include "../../ea/sound/sndlib.h"
#include "../ride/show.h"

#include "riding.h"
#include "outside.h"
#include "ai/boarder.h"
#include "ai/trickname.h"
#include "main/raceprogress.h"
#include "bx/math3d.h"
#include "math/eamath.h"
#include "util/surfprop.h"

#include <math.h>
#include <new>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace ssx::online::tricky::sound {
using namespace ride;
using namespace ea::snd;
using ea::snd::BXrand; // not the course's, which is the same for everybody

inline constexpr int kMaxSoundRiders = kMaxRiders;

// ---- The rest of the sound library (../../ea/sound/sndlib.h): the MIDI player, which only this game has (smidi.cpp)

int SNDmidiinit(void);
int SNDmidirestore(void);
int SNDMIDI_play(SNDPLAYOPTS* opts, const char* song, int bank, int drumbank);
int SNDMIDI_azimuth(int handle, int azimuth);
int SNDMIDI_pitchmult(int handle, int pitch);
int SNDseqstop(int handle);
int SNDseqvol(int handle, int volume);
int SNDseqautovol(int handle, int fadetime, int volume);
int SNDseqpause(int handle);
int SNDseqresume(int handle);
int SNDseqstatus(int handle);
#define SEQSTATUS_FREE 0
#define SEQSTATUS_STOPPED 2
#define SEQSTATUS_PLAYING 3
#define SEQSTATUS_PAUSED 5

// ---- Who rides

struct tSoundEntry {
    int Speaker = 0, Rider = 0, Rank = 0;
    int SlotId = -1; // a player's number, or -1
};
class cSoundBoarder {
public:
    // As cBoarder's: no board sounds during a wipeout, and they come back in a few steps.
    void setBoardSoundsMuted(int isMuted)
    {
        if (BoardSoundsMuted != isMuted) {
            BoardSoundsMuted = isMuted;
            if (!isMuted) {
                BoardSoundSteps = 5;
            }
        }
    }
    int takeBoardSoundStep() { return BoardSoundSteps > 0 ? BoardSoundSteps-- : 0; }

    t4Vector Position = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    t3Vector Velocity = t3Vector(0.0f, 0.0f, 0.0f), SlipDir = t3Vector(1.0f, 0.0f, 0.0f), PathHeading = t3Vector(1.0f, 0.0f, 0.0f);
    struct {
        float X = 0.0f;
    } Lean;
    float DigForce = 0.0f, LastLandSpeed = 0.0f, InAirSec = 0.0f, BoostPowerBar = 0.0f, UberStateSec = 0.0f;
    int Driver = kDriver_Computer;
    int MotionState = MS_None, SurfaceType = -1, WipeoutSurfaceType = -1;
    int RaceRanking = 0, FinishTime = -1, AIIndex = 0, ViewIndex = -1;
    int PissedOff = 0, PissedAIIndex = -1;
    cAirPredictor AirPredictor;
    cRiderMetrix RiderMetrix;
    tOpponentInfo Slots[kMaxRiders];
    tSoundEntry* Entry = 0;

    // The sound system's own.
    int BoardSoundsMuted = 0, BoardSoundSteps = 0, SoundMotionState = 0, GlideSurface = -1, CarveSurface = -1;
    int mWipeoutSlideHandle = -1;
    float WipeoutSlideVol = 0.0f;
};

struct cSoundAI {
    int NumberOfRidersAllocated = 1, Tick = 0;
};
// What a camera sees: a place as it is from there, in cm to the right, up and ahead.
struct tSoundMatrix {
    t3Vector Right = t3Vector(0.0f, 0.0f, 0.0f), Up = Right, Ahead = Right, From = Right;
};
inline t4Vector operator*(const tSoundMatrix& m, const t4Vector& p)
{
    const t3Vector to(p.x() - m.From.x(), p.y() - m.From.y(), p.z() - m.From.z());
    const auto along = [&](const t3Vector& a) { return to.x() * a.x() + to.y() * a.y() + to.z() * a.z(); };
    return t4Vector(along(m.Right), along(m.Up), along(m.Ahead), 1.0f);
}
struct tSoundView {
    cSoundBoarder* Boarder = 0;
    struct {
        tSoundMatrix Matrix;
        t4Vector Position = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    } View;
};
struct cSoundReplay {
    bool isCameraTarget(cSoundBoarder*) const { return false; }
    int Loaded = 0;
};
enum { kMostViews = 4 }; // ONLINE: as many as play at one window, where the game has two
struct cSoundGame {
    cSoundBoarder* getRider(int index) { return &Riders[index]; }
    tSoundView* getView(int index) { return &Views[index]; }
    int Watched = 0; // ONLINE: who is watched instead of the only player here, by their number; 0 for nobody
    // The leader of those whose views there are.
    bool isFocusRider(int id) const
    {
        if (Watched > 0) {
            return id == Watched;
        }
        int leader = 0, best = 30000;
        for (int i = 0; i < NumViews; i++) {
            const cSoundBoarder* rider = Views[i].Boarder;
            if (rider && rider->RaceRanking < best) {
                leader = rider->AIIndex;
                best = rider->RaceRanking;
            }
        }
        return id == leader;
    }

    cSoundAI* AI = 0;
    cSoundReplay* Replay = 0;
    int NumViews = 1, CourseIndex = 0;
    tSoundView Views[kMostViews];
    cSoundBoarder Riders[kMaxSoundRiders]; // the first are the players' here
};

// ---- What is raced, and how it went

struct tSoundRoster {
    int Mode = kGameModePracticeRace, Course = kVenueNone, Count = 1;
    tSoundEntry Entries[kMaxSoundRiders];
};
struct tSoundRecord {
    int SumTick = 0, NumResets = 0, NumWipeouts = 0, NumFrags = 0, TotalPoints = 0, AttackPoints[1] = {};
};
struct tEventResults {
    int Order[kMaxSoundRiders] = {}; // who came in first, second and so on
    tSoundRecord Records[kMaxSoundRiders];
};
struct cSoundGameData {
    tSoundRoster* getRoster() { return &Roster; }
    int getHeat() const { return 0; }
    int* getSlotIdPointer(int) { return &NoSlot; }
    tSoundRoster Roster;
    tEventResults Results;
    struct {
        struct {
            int SoundMode = 1;
        } Settings;
    } Options;
    int NoSlot = 0;
};
// The records that riders of the race have beaten, up to one without a rider.
struct tBeatenRecord {
    int Rider = -1;
};
struct cSoundAggression {
    tRelation getRelation(int rider, int other) const // characters
    {
        const bool known = rider >= 0 && rider < kNum && other >= 0 && other < kNum;
        return known ? Relations[rider][other] : RELATION_NEUTRAL;
    }
    enum { kNum = 32 }; // more than there are characters
    tRelation Relations[kNum][kNum] = {};
};
struct cSoundAppMan {
    cSoundAppMan() { Race.AI = &AI; }
    cSoundAppMan(const cSoundAppMan&) = delete;
    void operator=(const cSoundAppMan&) = delete;
    cSoundGame* getGame() { return Game; }

    cSoundGame Race;
    cSoundAI AI;
    cSoundGameData GameData;
    cSoundAggression Aggression;
    cSoundGame* Game = &Race;
    char ModelNames[0x40] = {}; // ONLINE: only the course's own, the word that the sound lists' sections go by
    tBeatenRecord Beaten[2];
    float TimerTick = 0.0f;
    int Language = 0;

    static cSoundAppMan* TheAppMan;
};
inline const char* getModelEntryName(char (*names)[0x40], int) { return *names; }

enum tLanguage { kLanguageAmerican = 0, kLanguageBritish = 1, kLanguageGerman = 2, kLanguageFrench = 3, kLanguageJapanese = 4 };

// The copies' names for these.
#define tRaceRoster tSoundRoster
#define tRaceResults tEventResults
#define tRiderStats tSoundRecord
#define cGameData cSoundGameData
#define tHiScoreRecord tBeatenRecord
#define gBeatenRecords (cAppMan::TheAppMan->Beaten)
#define cAppMan cSoundAppMan
#define cBoarder cSoundBoarder
#define cWipeOutMotion cSoundBoarder
#define cGame cSoundGame
#undef gGameData
#undef gPaths
#undef gpBXAudio
#undef gpAggressionManager
#define gGameData (cAppMan::TheAppMan->GameData)
#define gpAggressionManager (&cAppMan::TheAppMan->Aggression)

} // namespace ssx::online::tricky::sound
