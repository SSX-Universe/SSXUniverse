// What the riding asks of the rest of the game, by the game's names. This file is ours: where the real thing is needed it is
// made outside (../../ride_stage.cpp) and put into the cRace of the race, and the rest does nothing here. There is one cRace
// for everybody in it; whoever calls into the copies puts theirs into `cRace::Now` first.
#ifndef RIDE_OUTSIDE_H
#define RIDE_OUTSIDE_H

#include "riding.h"
#include "ai/riderstats.h"
#include "bx/bxutil.h"
#include "intersect/inthint.h"
#include "intersect/intersectinfo.h"
#include "intersect/intersect.h"
#include "main/gamedata.h"
#include "main/raceprogress.h"
#include "camera/bxcamera.h"
#include "sound/speech.h"
#include "math/eamath.h"
#include "intersect/worldconf.h"
#include "path/pathsys.h"
#include "render/graphicsman.h"
#include "render/graphicstypes.h"
#include "render/lightrecord.h"
#include "util/surfprop.h"

#include <vector>

namespace ssx::online::tricky::ride {
class cAnimBankMan;
class cParticleMan;
class cAggressionManager;
class cBoarder;
class cWipeOutMotion;
class cWorldIntersectType;
union tControlCmd;

// ---- The course (world/coursedata.h, intersect/intersect.cpp)

// What the tests against the course are made on. The course is anybody's: this engine answers for it.
class cCourseData {
public:
    virtual ~cCourseData() {}
    virtual float hitTerrain(const cWorldIntersectType& test, tIntersectInfo& info) = 0;
    virtual float hitObject(const cWorldIntersectType& test, tIntersectInfo& info) = 0;
    virtual bool findRail(const t4Vector& position, tIntersectInfo& info) = 0;
    virtual void meetObject(cBoarder& rider, tInstanceRecord& inst, const tCollideInfo& hit) = 0;

    // Where the model of the start or the finish area stands (tCamStageArea), if the course has it.
    virtual bool findStageArea(int area, t4Matrix& place) = 0;

    // The lights that reach a point, for getLightsAt, by the course's own records. On another game's course false, and
    // then the light there is.
    virtual bool findLights(const t4Vector& point, std::vector<const tLightRecord*>& lights, tARGB& ambient, tARGB& colour, t4Vector& direction) = 0;

    // The lowest place of the course, or of another game's, which can go down for kilometres, of what is around position.
    virtual float bottomAt(const t4Vector& position) const = 0;
};

// ---- Sound (sound/bxaudio.h)

enum tTunnelSound { kTunnelSound_Tunnel = 0, kTunnelSound_SmallRiver = 1, kTunnelSound_Track = 2 };
enum { RACE_MUSIC_START, RACE_MUSIC_FINISH };

// What a rider has done that is heard, in the order it was: the sound system's functions by name.
enum eHeard {
    kHeard_CheerFinish, kHeard_Collision, kHeard_Fade, kHeard_Land, kHeard_Lift, kHeard_MaxPower, kHeard_Mute, kHeard_Unmute,
    kHeard_AnimStarted, kHeard_GrabHeld, kHeard_Multiplier, kHeard_Reset, kHeard_Script, kHeard_TimeBonus, kHeard_TrickGoal,
    kHeard_Punch, kHeard_Tunnel, kHeard_TunnelStop, kHeard_MusicEvent, kHeard_Checkpoint, kHeard_BigJump, kHeard_Ranking,
    kHeard_Angry, kHeard_ShortcutComplete, kHeard_ShortcutStart, kHeard_Trick, kHeard_BoostCheck, kHeard_UberBeat,
    kHeard_BoostDeny, kHeard_BoostOff, kHeard_BoostOn, kHeard_Tweak, kHeard_Wall, kHeard_Wipeout, kHeard_WipeoutHit,
    kHeard_SlideEnd, kHeard_SlideStart, kHeard_Music, kHeard_SayPunch, kHeard_SayBump, kHeard_SayKnockdown, kHeard_SayBumped,
    kHeard_SayBad, kHeard_SayGood, kHeard_SayTo, kHeard_SayUber, kHeard_SayRepeated,
    kHeard_SayScore, kHeard_ChangePosition, kHeard_Takeoff, kHeard_Rail,
    kHeard_SpeedBoost, kHeard_TrickBoost, kHeard_Num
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

    void MUSIC_Event(int event) { note(kHeard_Music, 0, 0.0f, event); }
    void ChangePosition(cBoarder* rider, cBoarder* behind, cBoarder* ahead, int previous, int current) { note(kHeard_ChangePosition, rider, static_cast<float>(previous), current, current < previous ? behind : ahead); }
    void CheerFinish(cBoarder* rider) { note(kHeard_CheerFinish, rider); }
    void CollisionSound(cBoarder* rider, tInstanceRecord* inst) { note(kHeard_Collision, rider, 0.0f, inst->Solid); }
    void FadeRiderSound(cBoarder* rider) { note(kHeard_Fade, rider); }
    void Land(cBoarder* rider, float trickPower) { note(kHeard_Land, rider, trickPower); }
    void Lift(cBoarder* rider, int isNaturalAir) { note(kHeard_Lift, rider, 0.0f, isNaturalAir); }
    void MaxPowerEvent(cBoarder* rider) { note(kHeard_MaxPower, rider); }
    void MuteBoardSounds(cBoarder* rider) { note(kHeard_Mute, rider); }
    void UnmuteBoardSounds(cBoarder* rider) { note(kHeard_Unmute, rider); }
    void OnAnimStarted(int category) { note(kHeard_AnimStarted, 0, 0.0f, category); }
    void OnGrabHeld(cBoarder* rider) { note(kHeard_GrabHeld, rider); }
    void PlayMultiplierSound(float multiplier) { note(kHeard_Multiplier, 0, multiplier); }
    void PlayReset(cBoarder* rider) { note(kHeard_Reset, rider); }
    void PlayScriptEvent(cBoarder* rider, int id) { note(kHeard_Script, rider, 0.0f, id); }
    void PlayTimeBonusSound(float seconds) { note(kHeard_TimeBonus, 0, seconds); }
    void PlayTrickGoalSound() { note(kHeard_TrickGoal, 0); }
    void Punch(cBoarder* puncher, cBoarder* victim) { note(kHeard_Punch, puncher, 0.0f, 0, victim); }
    void RequestTunnelAmbience(int kind) { note(kHeard_Tunnel, 0, 0.0f, kind); }
    void StopTunnelAmbience() { note(kHeard_TunnelStop, 0); }
    void RiderMusicEvent(cBoarder* rider, int* event, int start) { note(kHeard_MusicEvent, rider, static_cast<float>(start), *event); }
    void SayCheckpoint(cBoarder* rider) { note(kHeard_Checkpoint, rider); }
    void SayPathBigJump(cBoarder* rider) { note(kHeard_BigJump, rider); }
    void SayRankingChange(cBoarder* rider, int previous, int current) { note(kHeard_Ranking, rider, static_cast<float>(previous), current); }
    void SayRiderAngry(cBoarder* rider, cBoarder* opponent) { note(kHeard_Angry, rider, 0.0f, 0, opponent); }
    void SayShortcutComplete(cBoarder* rider, int shortcut) { note(kHeard_ShortcutComplete, rider, 0.0f, shortcut); }
    void SayShortcutStart(cBoarder* rider, int shortcut) { note(kHeard_ShortcutStart, rider, 0.0f, shortcut); }
    void SayTrick(cBoarder* rider, const tTrickNameDef* trick, int points);
    void StartTurboUseCheck(cBoarder* rider) { note(kHeard_BoostCheck, rider); }
    void StartUberBeat(cBoarder* rider) { note(kHeard_UberBeat, rider); }
    void TurboDeny(cBoarder* rider) { note(kHeard_BoostDeny, rider); }
    void TurboOff(cBoarder* rider) { note(kHeard_BoostOff, rider); }
    void TurboOn(cBoarder* rider, int isPressed) { note(kHeard_BoostOn, rider, 0.0f, isPressed); }
    void Tweak(cBoarder* rider) { note(kHeard_Tweak, rider); }
    void WallCollision(cBoarder* rider) { note(kHeard_Wall, rider); }
    void Wipeout(cBoarder* rider, float trickPower) { note(kHeard_Wipeout, rider, trickPower); }
    void WipeoutHit(cBoarder* rider) { note(kHeard_WipeoutHit, rider); }
    void WipeoutSlideEnd(cBoarder* rider) { note(kHeard_SlideEnd, rider); }
    void WipeoutSlideStart(cWipeOutMotion* wipeout);

    int TrickSpeechAccepted = 0;
    int RailSurface = -1; // what the rail under a rider is made of
    int NumTrickNamesSaid = 0;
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
// A lesson of the tutorial (main/lessonman.h).
class cLessonMan {
public:
    void onEvent(int) {}
    void onFinishLine() {}
    void showPose() {}
    void stepTrickInput(tControlCmd*) {}
    void restorePad() {}
    void markTrickDone() {}
    void onWrongTrick() {}
    int TrickDone = 0;
    int Trick = 0;
};
// The displays over the picture (ui/overlayman.h).
enum { kOverlayHUD, kOverlayPopFinish, kOverlayBlackFade, kNumOverlays };
class cOverlayMan {
public:
    void showOverlay(int overlay, int) { IsShown[overlay] = true; }
    void hideOverlay(int overlay, int) { IsShown[overlay] = false; }
    bool isInputBlocked() const { return false; }
    bool IsShown[kNumOverlays] = {};
};

// ---- The race (ai/aistate.h, ai/aimanager.h, main/game.h)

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
    float EventTimer = 0.0f; // the seconds since the start, or in showoff those left; below 0 in the countdown
    int Tick = 0;
    tAIState CurrentAIState = AIS_PreRace;
    int NumberOfPlayersAllocated = 0;
    int NumberOfRidersAllocated = 0;
    cBoarder* Boarders[kMaxRiders] = {}; // players and computer riders, in the order of the roster
};

struct tGameView {
    cBxCamera* Camera = 0;
    int Rider = -1; // ONLINE: of the player whose view it is
};

class cGame {
public:
    bool isPaused() const { return false; }
    cBoarder* getRider(int index) { return AI->Boarders[index]; }
    tGameView* getView(int index) { return &Views[index]; }
    cBxCamera* getViewCamera(int index) { return Views[index].Camera; }
    // Whether the rider with this id is the one to follow.
    bool isFocusRider(int id) const { return id == FocusRider; }

    cAI* AI = 0;
    cSurfPropCache* SnowCache = 0;
    cLessonMan* LessonMan = 0; // 0 outside the lessons
    cReplay* Replay = 0;
    cOverlayMan* OverlayMan = 0;
    cParticleMan* ParticleMan = 0;
    cCourseConf* CourseConf = 0;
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
    cGraphicsMan* GraphicsMan = 0;
    cEffectsLoader* EffectsLoader = 0;
    static cAppMan* TheAppMan;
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
    cBxCamera* Camera = 0;
    tCameraWorld Cameras;
    cBXAudio Audio;
    cGameData GameData;
    cPathSys* Paths = 0;
    cCourseData* Course = 0;
    cAnimBankMan* Banks = 0;
    cAggressionManager* Aggression = 0;
    // Punches of riders whom another machine moves, for that one to let them feel.
    struct tBlow {
        int From, To;
        float Impulse;
        t4Vector Direction;
    };
    std::vector<tBlow> Blows;
    bool NoContact = false; // ONLINE: riders go through each other and don't punch, as the event has it
    bool Mirrored = false; // the port's mirror_mode, as the event has it
    // What players can choose about a race (the event's modifiers), for everybody in it.
    struct {
        int Boost = 0; // 1 always full, 2 never any
        bool Speed = false; // no top speed
        float AirGravity = 1.0f; // times the game's, for riders in the air
        float Size = 1.0f; // times the riders' own
    } Rules;
    cRandom Random, AIRandom; // of its own, as the course's things have theirs
    // What riders throw up. It has random numbers of its own: nothing of it may change how anybody rides.
    cGraphicsMan Graphics;
    cEffectsLoader Effects;
    cParticleMan* Particles = 0;
    cCourseConf CourseConf{};
    cRandom FXRandom;
};

// The race's random numbers, not the course's things' (bx/bxutil.h).
bool port_rule_boost(const cBoarder* rider);
bool port_rule_speed(const cBoarder* rider);
inline unsigned int BXrand() { return cRace::Now->Random.random(); }
inline unsigned int _AIrand() { return cRace::Now->AIRandom.random(); }
float AIfrand(float lo, float hi);
float AIrangernd(float centre, float range);
float frand(float range);
inline unsigned int FXrand() { return cRace::Now->FXRandom.random(); }
float FXfrand(float range);
float FXfrand(float lo, float hi);

#define gpBXAudio (&cRace::Now->Audio)
#define gGameData (cRace::Now->GameData)
#define gPaths (*cRace::Now->Paths)
#define gCourseData (*cRace::Now->Course)
#define gAnimBankMan (*cRace::Now->Banks)
#define gpAggressionManager (cRace::Now->Aggression)

} // namespace ssx::online::tricky::ride

#endif /* RIDE_OUTSIDE_H */
