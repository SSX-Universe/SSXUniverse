#pragma once

// What stands in for the game and its sound library around the copies in this folder: what they ask of a rider, of the race and of
// its settings, and the library's functions by their names, which soundlib.cpp has over the online engine's stage. This file is
// ours. All of it is for one race at a time (../sounds.cpp).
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

inline constexpr int kMaxSoundRiders = kMaxRiders;

// ---- Memory and files (soundlib.cpp). Where a block goes means nothing here.

enum { MEMF_FROMTOP = 0 };
void* _MEM_allocz(const char* name, int size, int flags);
void* REAL__MEM_alloc(const char* name, int size, int flags);
void REAL__MEM_free(void* block); // of these, or of FILE_loadz
inline void MEM_clear(void* block, int size) { memset(block, 0, static_cast<size_t>(size)); }

// "|name" is in the game's archives, anything else a file of the install.
int FILE_exists(const char* name);
int FILE_size(const char* name);
int FILE_loadat(const char* name, void* address, int maxsize);
char* FILE_loadz(const char* name, int memflags);
void* FILE_loadbigheader(const char* name, int memflags);
// ONLINE: how much is left from here to the end of the block this is in, 0 in none; whether so much is there.
int FILE_datasize(const void* data);
inline bool FILE_holds(const void* data, int size) { return size >= 0 && FILE_datasize(data) >= size; }
// The files in a loaded archive, or in the one a header is of.
int BIG_count(const void* archive);
int BIG_locateentry(const void* header, const char* name, int index, int* offset, int* size);
const char* BIG_locateentryz(const void* archive, const char* name, int index, int* offset, int* size); // the entry's name
char* BIG_locatez(const void* archive, const char* name);

inline int stricmp_(const char* a, const char* b)
{
    for (;; a++, b++) {
        const int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y || !x) {
            return x - y;
        }
    }
}
inline void bxLogPrint(const char*, ...) {}

// ---- Time

inline constexpr int TIMERhz = 100;
int TIMER_gettick(void);
inline void TIMER_waitticks(int) {}
void SYNCTASK_add(int (*func)(void), int interval, int delay);
void SYNCTASK_del(int (*func)(void));
inline int SYNCTASK_run(int) { return 0; }

// ---- The sound library (snd.h)

typedef struct SNDPLAYOPTS {
    signed char vol;
    signed char bend;
    signed char fxlevel0;
    signed char keynum;
    signed char velocity;
    char Unknown05[3]; // nothing uses it
    unsigned short azimuth;
    short elevation;
    unsigned short pitchmult; // these three are 4.12 fixed point
    unsigned short timemult;
    unsigned short tempomult;
    unsigned short pad2;
    unsigned short lowpasscutoff;
    unsigned short highpasscutoff;
} SNDPLAYOPTS;
int SNDplaysetdef(SNDPLAYOPTS* opts);

#define REQUESTSTATE_WAITING 0 // none of it has been read yet
#define REQUESTSTATE_QUEUED 1
#define REQUESTSTATE_PLAYING 2
#define REQUESTSTATE_FINISHED 3
typedef struct SNDREQUESTSTATUS { // in ms
    int state;
    int currenttime;
    int timetoend;
    int timebuffered;
} SNDREQUESTSTATUS;
typedef struct SNDSTREAMSTATUS {
    int outstandingrequests; // zero while there is no current request
    int currentrequest;
    int timebuffered;
} SNDSTREAMSTATUS;
enum { SNDERR_NOMEMORY = -6, SNDERR_BADPARAM = -8, SNDERR_NONEFREE = -9, SNDERR_QUEUEFULL = -13, SNDERR_BANKLOCKED = -18 };

inline void SNDSYS_entercritical(void) {} // everything is on one thread
inline void SNDSYS_leavecritical(void) {}
void SNDSYS_add100hzclient(void (*callback)(void));
void SNDSYS_remove100hzclient(void (*callback)(void));
int SNDmastervol(int volume);

// The banks: ONLINE, loaded by name. SNDbankready is 1 once a bank is there, 0 while it is being read, -1 if it can't be.
int SNDbankload(const char* name);
int SNDbankready(int bank);
int SNDbankremove(int bank);
int SNDbankinuse(int bank);
int SNDBANK_play(int bank, int patch, SNDPLAYOPTS* opts);
int SNDBANK_patchinfo(int bank, int patch, void* format, void* info, unsigned int* samples);

int SNDover(int handle);
int SNDstop(int handle);
int SNDrelease(int handle);
int SNDvol(int handle, int volume);
int SNDautovol(int handle, int fadetime, int volume); // in hundredths of a second; -1: until it stops
int SND3dpos(int handle, int azimuth, int elevation);
int SNDpitchmult(int handle, int pitch);
int SNDpitchbend(int handle, int bend);
int SNDtimeremaining(int handle); // in hundredths of a second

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

inline int SNDSTRM_overhead(int, int) { return 0; }
int SNDSTRM_create(SNDPLAYOPTS* opts, int requests, int packets, void* buffer, int size);
int SNDSTRM_destroy(int stream);
int SNDSTRM_queuefile(int stream, int holdtime, const char* name, int offset); // held while the time is below 0
int SNDSTRM_modifyhold(int request, int holdtime);
int SNDSTRM_purge(int stream);
int SNDSTRM_status(int stream, SNDSTREAMSTATUS* status);
int SNDSTRM_requeststatus(int request, SNDREQUESTSTATUS* status);
int SNDSTRM_vol(int stream, int volume);
int SNDSTRM_autovol(int stream, int fadetime, int volume); // in ms
int SNDSTRM_setazimuth(int stream, int azimuth, int elevation);
int SNDSTRM_pitchmult(int stream, int pitch);

unsigned int BXrand(); // each player's own: what is heard decides nothing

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
    int RaceRanking = 1, FinishTime = -1, AIIndex = 0, ViewIndex = -1;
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
struct cSoundGame {
    cSoundBoarder* getRider(int index) { return &Riders[index]; }
    tSoundView* getView(int) { return &View; }
    bool isFocusRider(int id) const { return id == 0; }

    cSoundAI* AI = 0;
    cSoundReplay* Replay = 0;
    int NumViews = 1, CourseIndex = 0;
    tSoundView View;
    cSoundBoarder Riders[kMaxSoundRiders]; // the first is this player's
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
    int countPlayers() const { return 1; }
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
