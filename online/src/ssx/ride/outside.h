// What the riding asks of the rest of the game, by the game's names. This file is ours, after SSX Tricky's
// (../../tricky/ride/outside.h): where the real thing is needed it is made in race_stage.cpp and put into the cRace of the
// race, and the rest does nothing here. There is one cRace for everybody in it; whoever calls into the copies puts theirs into
// `cRace::Now` first.
#ifndef RIDE1_OUTSIDE_H
#define RIDE1_OUTSIDE_H

#include "riding.h"
#include "ai/trickname.h"
#include "animation/animbank.h"
#include "bx/bxutil.h"
#include "camera/camera.h"
#include "intersect/intersect.h"
#include "intersect/worldinttypes.h"
#include "main/gametable.h"
#include "path/pathsys.h"
#include "render/graphicsman.h"
#include "util/surfprop.h"

#include <vector>

namespace ssx::online::ssx1::game {
struct tLightRecord;
}

namespace ssx::online::ssx1::ride {
class cParticleMan;
class cBoarder;
class cWorldIntersectType;
struct tBoarderRenderVector;

// ---- The course (world/coursedata.h, intersect/intersect.cpp)

// What the tests against the course are made on. The course is anybody's: this engine answers for it.
class cCourseData {
public:
    virtual ~cCourseData() {}
    virtual float hitTerrain(const cWorldIntersectType& test, tIntersectInfo& info) = 0;
    virtual float hitObject(const cWorldIntersectType& test, tIntersectInfo& info) = 0;
    virtual bool findRail(const t4Vector& position, tIntersectInfo& info) = 0;
    virtual void meetObject(cBoarder& rider, tInstanceRecord& inst, const tCollideInfo& hit) = 0;

    // The lights that reach a point, for getCourseLight, by the course's own records. On another game's course false, and
    // then the light there is.
    virtual bool findLights(const t4Vector& point, std::vector<const tLightRecord*>& lights, tBoarderRenderVector& ambient, tBoarderRenderVector& colour, t4Vector& direction) = 0;

    // The lowest place of the course, or of another game's, which can go down for kilometres, of what is around position.
    virtual float bottomAt(const t4Vector& position) const = 0;
};

// ---- Sound (sound/bxaudio.h, sound/bxspeech)

// What a rider has done that is heard, in the order it was: the sound system's functions by name.
enum eHeard {
    kHeard_CameraChange, kHeard_CheerFinish, kHeard_Collision, kHeard_PreraceEnd, kHeard_Prerace, kHeard_Fade, kHeard_Music,
    kHeard_AnimStarted, kHeard_FlipWindUp, kHeard_SpinWindUp, kHeard_Multiplier, kHeard_Reset, kHeard_Patch,
    kHeard_TimeBonus, kHeard_TookLead, kHeard_TrickGoal, kHeard_Punch, kHeard_RiderCollision, kHeard_SayBumped,
    kHeard_SayCheckpoint, kHeard_SayCombo, kHeard_SayPath, kHeard_SayPostWipeout, kHeard_SayPunch, kHeard_SayRanking,
    kHeard_SayRepeated, kHeard_SayWipeout, kHeard_SaySuccess, kHeard_SayTrick, kHeard_BoostCheck, kHeard_BoostDeny,
    kHeard_BoostOff, kHeard_BoostOn, kHeard_Tweak, kHeard_Wall, kHeard_SayTimeUp, kHeard_Takeoff, kHeard_Rail,
    kHeard_SaySpeedBoost, kHeard_SayTrickBoost, kHeard_Num
};
struct tHeard {
    eHeard What;
    int Rider; // -1 for nobody's own
    float Amount;
    int Number;
    int Other; // another rider in it, -1 for none
    int Trick = -1; // which of the Tricks that were noted
};

class cBXAudio {
public:
    void note(eHeard what, const cBoarder* rider, float amount = 0.0f, int number = 0, const cBoarder* other = 0);

    void BANKMONITOR_CameraChange() { note(kHeard_CameraChange, 0); }
    void CheerFinish(cBoarder* rider) { note(kHeard_CheerFinish, rider); }
    void CollisionSound(cBoarder* rider, tInstanceRecord* inst) { note(kHeard_Collision, rider, 0.0f, inst ? inst->Solid : -1); }
    void EndPreraceAmbience() { note(kHeard_PreraceEnd, 0); }
    void StartPreraceAmbience() { note(kHeard_Prerace, 0); }
    void FadeRiderSound(cBoarder* rider) { note(kHeard_Fade, rider); }
    void MUSIC_Event(int event) { note(kHeard_Music, 0, 0.0f, event); }
    void OnAnimStarted(int category) { note(kHeard_AnimStarted, 0, 0.0f, category); }
    void PlayFlipWindUp(cBoarder* rider) { note(kHeard_FlipWindUp, rider); }
    void PlaySpinWindUp(cBoarder* rider) { note(kHeard_SpinWindUp, rider); }
    void PlayMultiplierSound(float value) { note(kHeard_Multiplier, 0, value); }
    void PlayReset() { note(kHeard_Reset, 0); }
    void PlayRiderPatch(cBoarder* rider, unsigned char sound) { note(kHeard_Patch, rider, 0.0f, sound); }
    void PlayTimeBonusSound(float value) { note(kHeard_TimeBonus, 0, value); }
    void PlayTookLeadSound(cBoarder* rider) { note(kHeard_TookLead, rider); }
    void PlayTrickGoalSound() { note(kHeard_TrickGoal, 0); }
    void Punch(cBoarder* puncher, cBoarder* victim) { note(kHeard_Punch, puncher, 0.0f, 0, victim); }
    void RiderCollision(cBoarder* rider, cBoarder* other) { note(kHeard_RiderCollision, rider, 0.0f, 0, other); }
    void SayBumped(cBoarder* rider, float value) { note(kHeard_SayBumped, rider, value); }
    void SayCheckpoint() { note(kHeard_SayCheckpoint, 0); }
    void SayCombo() { note(kHeard_SayCombo, 0); }
    void SayPathRemark(int kind) { note(kHeard_SayPath, 0, 0.0f, kind); }
    void SayPostWipeout(cBoarder* rider) { note(kHeard_SayPostWipeout, rider); }
    void SayPunch(cBoarder* rider) { note(kHeard_SayPunch, rider); }
    void SayRankingChange(cBoarder* rider, int previous, int current) { note(kHeard_SayRanking, rider, static_cast<float>(previous), current); }
    void SaySpeedBoost(cBoarder* rider) { note(kHeard_SaySpeedBoost, rider); }
    void SayTrickBoost(cBoarder* rider) { note(kHeard_SayTrickBoost, rider); }
    void SayTimeUp() { note(kHeard_SayTimeUp, 0); }
    void SayRepeatedTrick() { note(kHeard_SayRepeated, 0); }
    void SayRiderWipeout(cBoarder* rider) { note(kHeard_SayWipeout, rider); }
    void SaySuccessfulTrick(cBoarder* rider) { note(kHeard_SaySuccess, rider); }
    void SayTrick(const tTrickNameDef* trick, int points);
    void StartTurboUseCheck(cBoarder* rider) { note(kHeard_BoostCheck, rider); }
    void TurboDeny(cBoarder* rider) { note(kHeard_BoostDeny, rider); }
    void TurboOff(cBoarder* rider) { note(kHeard_BoostOff, rider); }
    void TurboOn(cBoarder* rider, int flag) { note(kHeard_BoostOn, rider, 0.0f, flag); }
    void allowTrickSpeech() { note(kHeard_Takeoff, 0); }
    void SetRailSurface(int surface)
    {
        if (RailSurface != surface) {
            RailSurface = surface;
            note(kHeard_Rail, 0, 0.0f, surface);
        }
    }
    void Tweak(cBoarder* rider) { note(kHeard_Tweak, rider); }
    void WallCollision(cBoarder* rider) { note(kHeard_Wall, rider); }

    int RailSurface = -1; // what the last rail that anybody was over is made of
    std::vector<tHeard> Heard; // since whoever listens last emptied it
    std::vector<tTrickNameDef> Tricks; // and those spoken of in it
};

// ---- What a race has and this one doesn't, or not here

// The replay (replay/replay.h).
class cReplay {
public:
    bool isPlayback() const { return false; }
    bool AutoReplay = false;
};
inline bool isLive(const cReplay* replay) { return true; }
// A lesson (main/lessonman.h).
class cLessonMan {
public:
    void playCue(int) {}
    void onFinishLine() {}
};
// The displays over the picture (ui/overlayman.h).
enum { kOverlayHUD, kOverlayPopFinish, kOverlayBlackFade, kNumOverlays };
class cOverlayMan {
public:
    void showOverlay(int overlay, int) { IsShown[overlay] = true; }
    void hideOverlay(int overlay, int) { IsShown[overlay] = false; }
    bool isInputBlocked() const { return false; }
    bool isGamePaused() const { return false; }
    bool IsShown[kNumOverlays] = {};
};

// ---- The race (ai/aimanager.h, main/game.h)

enum tAIState {
    AIS_Null = 0,
    AIS_PreRace = 1,
    AIS_StartRace = 2,
    AIS_Countdown = 3,
    AIS_Race = 4,
    AIS_EndRace = 5
};

class cAI {
public:
    int getNumRiders() const { return NumberOfRidersAllocated; }
    float EventTimer = 0.0f; // the seconds since the start, or in showoff those left; below 0 in the countdown
    int Tick = 0;
    tAIState CurrentAIState = AIS_PreRace;
    int NumberOfPlayersAllocated = 0;
    int NumberOfComputersAllocated = 0;
    int NumberOfRidersAllocated = 0;
    cBoarder* Boarders[kMaxRiders] = {}; // players and computer riders, in the order of the roster
};
// ai/aistate.cpp
void UpdateRankingPlacement(cAI& ai);
void UpdateGroupAI(cAI& ai);

struct tGameView {
    cBxCamera* Camera = 0;
    int Rider = -1; // ONLINE: of the player whose view it is
};

class cGame {
public:
    bool isPaused() const { return false; }
    cBoarder* getRider(int index) { return AI->Boarders[index]; }
    tGameView* getView(int index) { return &Views[index]; }
    // Whether the rider with this id is the one to follow.
    bool isFocusRider(int id) const { return id == FocusRider; }

    cAI* AI = 0;
    cSurfPropCache* SnowCache = 0;
    cEffectsLoader* EffectsLoader = 0;
    cLessonMan* LessonMan = 0; // 0 outside the lessons
    cReplay* Replay = 0;
    cOverlayMan* OverlayMan = 0;
    cParticleMan* ParticleMan = 0;
    float SnowDensity = 0.0f;
    int NumViews = 1; // ONLINE: always, as what the game leaves out with more is seen here
    enum { kMostViews = 4 };
    tGameView Views[kMostViews];
    int NumPlayers = 0; // ONLINE: how many of them are of players
    bool isOfPlayer(int rider) const
    {
        for (int i = 0; i < NumPlayers; i++) {
            if (Views[i].Rider == rider) {
                return true;
            }
        }
        return false;
    }
    int FocusRider = 0;
};

class cAppMan {
public:
    cGame* getGame() { return Game; }
    cGame* Game = 0;
};

// Everything of one race.
struct cRace {
    cRace();
    ~cRace();
    cRace(const cRace&) = delete;
    void operator=(const cRace&) = delete;
    // From here on the copies work on this race.
    void enter();
    void addView(int index); // a camera for another player here

    static cRace* Now;

    cAppMan AppMan;
    cGame Game;
    cAI AI;
    cSurfPropCache Surfaces;
    cOverlayMan Overlays;
    tCameraWorld Cameras;
    cBxCamera* Camera = 0;
    cBXAudio Audio;
    cGameData GameData;
    cPathSys* Paths = 0;
    cCourseData* Course = 0;
    cAnimBankMan* Banks = 0;
    // Punches of riders whom another machine moves, for that one to let them feel.
    struct tBlow {
        int From, To;
        float Impulse;
        t4Vector Direction;
    };
    std::vector<tBlow> Blows;
    bool NoContact = false; // ONLINE: riders go through each other and don't punch, as the event has it
    bool Mirrored = false; // the port's mirror_mode, as the event has it
    // The port's rules that players can choose (port/game/race_rules.h).
    struct {
        int Difficulty = 0; // 0 the event's own, 1 easy, 2 medium, 3 hard
        bool NoCatchUp = false; // computer riders neither catch up with the others nor wait for them
        // ONLINE: for everybody in the race.
        int Boost = 0; // 1 always full, 2 never any
        bool Speed = false; // no top speed
        float AirGravity = 1.0f; // times the game's, for riders in the air
        float Size = 1.0f; // times the riders' own
    } Rules;
    int MedalPoints[3] = { 0, 0, 0 }; // what gold, silver and bronze take in a showoff on this course
    cRandom Random, AIRandom; // of its own, as the course's things have theirs
    // What riders throw up. It has random numbers of its own: nothing of it may change how anybody rides.
    cGraphicsMan Graphics;
    cEffectsLoader Effects;
    cParticleMan* Particles = 0;
    cRandom FXRandom;
};

// The race's random numbers, not the course's things' (bx/bxutil.h).
inline unsigned int BXrand() { return cRace::Now->Random.random(); }
inline unsigned int _AIrand() { return cRace::Now->AIRandom.random(); }
float AIfrand(float lo, float hi);
float AIrangernd(float centre, float range);
float frand(float range);
float frand(float lo, float hi);
inline unsigned int FXrand() { return cRace::Now->FXRandom.random(); }
float FXfrand(float range);
float FXfrand(float lo, float hi);

// main/raceprogress.cpp: 0 for gold; ONLINE: the course's own points, whichever it is.
enum { kMedalNone = 3 };
int getShowoffMedal(int points, int track);

inline int port_rule_difficulty() { return cRace::Now->Rules.Difficulty; }
inline bool port_rule_no_catch_up() { return cRace::Now->Rules.NoCatchUp; }
bool port_rule_boost(const cBoarder* rider);
bool port_rule_speed(const cBoarder* rider);
inline float airGravity() { return cRace::Now->Rules.AirGravity; } // ONLINE
inline bool noBoost() { return cRace::Now->Rules.Boost == 2; } // ONLINE

#define gApplication (cRace::Now->AppMan)
#define gpBXAudio (&cRace::Now->Audio)
#define gGameData (cRace::Now->GameData)
#define gRoster (cRace::Now->GameData.Roster)
#define gPaths (*cRace::Now->Paths)
#define gCourseData (*cRace::Now->Course)
#define gAnimBankMan (*cRace::Now->Banks)
#define gGraphicsMan (cRace::Now->Graphics)

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_OUTSIDE_H */
