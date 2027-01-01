#pragma once

// What stands in for the game and its sound library around the copies in this folder: what they ask of a rider, of the race and of
// its settings, with the library itself in ../../ea/sound. This file is ours. All of it is for one race at a time (race_sounds.cpp).
#include "../../ea/sound/sndlib.h"
#include "../ride/show.h"

#include "riding.h"
#include "outside.h"
#include "ai/boarder.h"
#include "ai/riderscore.h"
#include "ai/trickname.h"
#include "main/gametable.h"
#include "math/eamath.h"
#include "path/pathsys.h"
#include "util/surfprop.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace ssx::online::ssx1::sound {
using namespace ride;
using namespace ea::snd;
using ea::snd::BXrand; // not the race's, which is the same for everybody

inline constexpr int kMaxSoundRiders = kMaxRiders;

// ---- Who rides

struct tSoundEntry {
    int Speaker = 0, Rider = 0;
    int SlotId = -1; // a player's number, or -1
};
class cSoundBoarder {
public:
    t4Vector Position = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    t3Vector Velocity = t3Vector(0.0f, 0.0f, 0.0f), SlipDir = t3Vector(1.0f, 0.0f, 0.0f);
    struct {
        float X = 0.0f;
    } Lean;
    float DigForce = 0.0f, LastLandSpeed = 0.0f, Speed = 0.0f, BoostPowerBar = 0.0f;
    int Driver = kDriver_Computer;
    int MotionState = MS_None, ControlState = 0, SurfaceType = -1;
    int RaceRanking = 0, FinishTime = -1, AIIndex = 0, ViewIndex = -1;
    cAirPredictor AirPredictor;
    tSoundEntry* Entry = 0;

    // The sound system's own.
    int SoundMotionState = 0, Unknown78C = 0, GlideSurface = -1, CarveSurface = -1;
};

struct cSoundAI {
    int getNumRiders() const { return NumberOfRiders; }
    int NumberOfRiders = 1;
    tAIState CurrentAIState = AIS_PreRace;
};
// What a camera sees: a place as it is from there, in cm to the right, up and ahead.
struct tSoundMatrix {
    t3Vector Right = t3Vector(0.0f, 0.0f, 0.0f), Up = Right, Ahead = Right, From = Right;
};
inline t3Vector operator*(const tSoundMatrix& m, const t4Vector& p)
{
    const t3Vector to(p.x() - m.From.Vector.X, p.y() - m.From.Vector.Y, p.z() - m.From.Vector.Z);
    return t3Vector(to * m.Right, to * m.Up, to * m.Ahead);
}
struct tSoundView {
    cSoundBoarder* Boarder = 0;
    struct {
        tSoundMatrix Matrix;
        t4Vector Position = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    } View;
};
struct cSoundReplay {
    bool isPlayback() const { return false; }
    bool isCameraTarget(cSoundBoarder*) const { return false; }
    bool AutoReplay = false;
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

// ---- What is raced

struct tSoundRoster {
    int getMode() const { return Mode; }
    int getTrack() const { return Track; }
    int Mode = kGameModePracticeRace, Track = -1;
    int Announcer = -1; // ONLINE: the course whose announcer speaks, on another game's course too
};
struct cSoundGameData {
    int getMode() const { return Roster.Mode; }
    int getTrack() const { return Roster.Track; }
    tSoundRoster Roster;
    int IsMono = 0;
};
struct cSoundAppMan {
    cSoundAppMan() { Race.AI = &AI; }
    cSoundAppMan(const cSoundAppMan&) = delete;
    void operator=(const cSoundAppMan&) = delete;
    cSoundGame* getGame() { return Game; }

    cSoundGame Race;
    cSoundAI AI;
    cSoundGameData GameData;
    cSoundGame* Game = &Race;
    char ModelNames[0x40] = {}; // ONLINE: only the course's own, the word that the sound lists' sections go by
    float TimerTick = 0.0f; // 60 a second
    int Language = 0;

    static cSoundAppMan* TheAppMan;
};
enum tCircuitRound { kRoundTimeTrial = 0, kRoundQuarterFinal = 1, kRoundSemiFinal = 2, kRoundFinal = 3 };
inline int getCircuitRound(cSoundGameData*) { return kRoundQuarterFinal; } // ONLINE: as in the game for a race that is no part of a circuit
inline const char* getModelEntryName(char (*names)[0x40], int) { return *names; }

enum tLanguage { kLanguageAmerican = 0, kLanguageBritish = 1, kLanguageGerman = 2, kLanguageFrench = 3, kLanguageJapanese = 4 };

// The copies' names for these.
#define tRaceRoster tSoundRoster
#define cGameData cSoundGameData
#define cAppMan cSoundAppMan
#define cBoarder cSoundBoarder
#define cGame cSoundGame
#define cReplay cSoundReplay
#undef gApplication
#undef gGameData
#undef gRoster
#undef gPaths
#undef gpBXAudio
#define gApplication (*cAppMan::TheAppMan)
#define gGameData (cAppMan::TheAppMan->GameData)

} // namespace ssx::online::ssx1::sound
