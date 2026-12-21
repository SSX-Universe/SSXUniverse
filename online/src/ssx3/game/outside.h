// What the files copied from SSX 3 ask of the rest of the game, by the game's names. This file is ours: where the real
// thing is needed it is made outside and put into the cSSXApp of the race (../stage.h), and the rest does nothing here.
// There is one cSSXApp for a race with all who are in it; whoever calls into the copies puts theirs into `SSXApp` first.
#ifndef OUTSIDE_H
#define OUTSIDE_H

#include "common.h"
#include "ai/riderstates.h"
#include "bx/bxutil.h"
#include "vector.h"

#include <vector>

namespace ssx::online::ssx3::game {

class cCamera;
class cAIPath;
class cPathSys;
class cRider;
class cWorldIntersectType;
struct tCollideInfo;
struct tIntersectInfo;
struct tRiderStats;
struct tTrickNameDef;

#define PORT_MAX_RIDERS 16 // a party and its computer riders

inline void MEM_fill(void* dest, unsigned int value, int count) { memset(dest, static_cast<int>(value & 0xFF), count); }
inline void MEM_copy(void* dest, const void* source, int count) { memcpy(dest, source, count); }

// A colour, alpha first (argb.h).
struct tARGB {
    tARGB() {}
    tARGB(float a, float r, float g, float b) : A(a), R(r), G(g), B(b) {}
    float A, R, G, B;
};
// Channel-wise scale and sum (argb.h).
inline tARGB operator*(const tARGB& colour, float scale) { return tARGB(colour.A * scale, colour.R * scale, colour.G * scale, colour.B * scale); }
inline tARGB operator+(const tARGB& a, const tARGB& b) { return tARGB(a.A + b.A, a.R + b.R, a.G + b.G, a.B + b.B); }

// ---- The world (wscript/wscriptman.h, world/worldcache.h, world/chunkresolve.h)

// An instance or patch reference.
struct _tResourceID {
    union {
        unsigned int m_ID;
        struct {
            unsigned int m_Section : 8;
            unsigned int m_Index : 24;
        };
    };
};

struct tResourceID : _tResourceID {
    tResourceID() {}
    tResourceID(unsigned int id) { m_ID = id; }
    tResourceID(unsigned int section, unsigned int index) { m_Section = section; m_Index = index; }
    static tResourceID Invalid() { return tResourceID(0xFFFFFFFF); }
    bool operator==(const tResourceID& other) const { return m_ID == other.m_ID; }
    bool operator!=(const tResourceID& other) const { return m_ID != other.m_ID; }
};

struct tInvalidResourceID : tResourceID {
    tInvalidResourceID() { m_ID = 0xFFFFFFFF; }
    tInvalidResourceID& operator=(const tResourceID& id)
    {
        m_ID = id.m_ID;
        return *this;
    }
};

// A patch of the ground, only for what it is like.
struct tPatchRecord {
    short m_sSurfaceType;
    short m_sSurfaceFlags;
    tResourceID m_RID;
};

// Things, their models and paths are in object/worldrecords.h and object/spline3d.h.
class cBucketMan;
class cInstanceNode;
class cRailModifier;
class cWScriptMan;
class cWorld;
struct tInstanceRecord;
struct tSplineRecord;

// The course (intersect/intersect.h). Answered by the online engine's Ground (../stage.cpp).
struct tIntHint;
class cBXNash {
public:
    virtual ~cBXNash() {}
    // All that the shape meets: what is ridden on, and what is bumped into.
    virtual int terrainIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, tIntHint* hint) = 0;
    virtual int staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo* info, int max, bool includeridable) = 0;
    // The place on a spline nearest to the point; 0 if there is none within the radius.
    virtual int splineIntersect(const t4Vector& point, tIntersectInfo* info, unsigned int flags, float radius) = 0;
    // The wind there: km/h, degrees, and the part of a change to it that is made in a tick. False if there is none.
    // A rail that goes along with a thing, from now on and no longer, and one of the course's own off or on.
    virtual void addrail(cRailModifier* rail) = 0;
    virtual void remrail(cRailModifier* rail) = 0;
    virtual void enablespline(tResourceID id, bool enable) = 0;
    // What of a body is in a box that stands straight.
    virtual int boxIntersect(cWorldIntersectType& test, const tBoundBox& box, tIntersectInfo* info, int max) = 0;
    virtual bool wind(float x, float y, float& speed, float& rotation, float& part) = 0;
    // The hit nearest to what the shape wants (defined in intersect/overlaplist.cpp).
    float terrainIntersect(cWorldIntersectType& test, tIntersectInfo& info, tIntHint* hint);
    float staticObjectIntersect(cWorldIntersectType& test, tIntersectInfo& info, bool includeridable);
    unsigned int getdeletecount() const { return 0; }
};

// ---- What the game keeps of players and events (be/)

enum eBE_Interface {
    kInt_Newrace = 0, kInt_Newplayer = 1, kInt_Character = 2, kInt_Stat = 3, kInt_BAGT = 6, kInt_Mission = 10, kInt_Economy = 11, kInt_Reward = 13,
};
enum eBELocationID {
    kLOCATION_ARA1, kLOCATION_BRA2, kLOCATION_CRA3, kLOCATION_DRA4, kLOCATION_ERA5, kLOCATION_ASS1, kLOCATION_DSS2, kLOCATION_ESS3, kLOCATION_ABA1,
    kLOCATION_CBA2, kLOCATION_EBA3, kLOCATION_BHP1, kLOCATION_CHP2, kLOCATION_EHP3, kLOCATION_ABC1, kLOCATION_DBC2, kLOCATION_EBC3,
    kLOCATION_HUB_A, kLOCATION_HUB_B, kLOCATION_HUB_C, kLOCATION_HUB_D, kLOCATION_HUB_E,
};
enum eBEPeakID { kPEAK_1 = 0, kPEAK_2 = 1, kPEAK_3 = 2 };
enum eBEGamePath { kGAMEPATH_WORLDCIRCUIT = 0, kGAMEPATH_SINGLEEVENT = 1, kGAMEPATH_MULTIPLAYER = 2 };
enum eBEGameMode {
    kGAMEMODE_RACE = 0, kGAMEMODE_SLOPESTYLE, kGAMEMODE_BIGAIR, kGAMEMODE_HALFPIPE, kGAMEMODE_FREERIDE, kGAMEMODE_TIMECHALLENGE, kGAMEMODE_PNTSCHALLENGE, kGAMEMODE_NUM,
};
enum eBEGameEvent { kGAMEEVENT_RACE = 0, kGAMEEVENT_SLOPESTYLE = 1, kGAMEEVENT_SUPERPIPE = 2, kGAMEEVENT_BIGAIR = 3, kGAMEEVENT_RIVALTIME = 4, kGAMEEVENT_RIVALPOINTS = 5, kGAMEEVENT_TIME_PEAK1 = 6, kGAMEEVENT_POINTS_PEAK1 = 9, kGAMEEVENT_NUM = 14 };
enum eBESectionID { kSECTION_SKY_F = 49 };
enum { kAGG_NONE = 0, kAGG_MILD = 1, kAGG_MOD = 2, kAGG_HARD = 3, kAGG_CHASE = 4, kAGG_NUMLEVELS = 5 }; // eBEAggLevel
enum { kAGG_FRIEND = 0, kAGG_NEUTRAL = 1, kAGG_RIVAL = 2, kAGG_ENEMY = 3 };                           // eBEAggState
struct tBERelationDB { // how one rider feels about another
    char aggState;
    char aggLevel;
    char tick;
};

class cBEInterface {
public:
    virtual ~cBEInterface() {}
};

struct tBELocationDB {
    eBELocationID locationID;
};

// What is played: set by the stage, and by the race display from what the rider's style tells it.
class cBENewRaceInterface : public cBEInterface {
public:
    struct tRace {
        int cGameMode, cGamePath, cGameEvent;
    };
    static inline tRace newRace = { kGAMEMODE_RACE, kGAMEPATH_SINGLEEVENT, kGAMEEVENT_RACE };
    int getGameMode() const { return newRace.cGameMode; }
    int getGamePath() const { return newRace.cGamePath; }
    int getGameEvent() const { return newRace.cGameEvent; }
    const tBELocationDB* getLocation() const;
    eBELocationID getLocationID() const { return getLocation()->locationID; }
    eBEPeakID getLocationPeak() const;
};

class cBENewPlayerInterface : public cBEInterface {
public:
    bool isFirstTimeWC(int) const { return false; }
    bool getUseDualShock(int) const { return false; }
    int getRiderCharID(int rider) const;
    int getRiderCheatCharID(int rider) const;
    static bool isMissionMan(int) { return false; }
    int getDifficultyLevel(bool) const; // cBEProfileLib::RaceDifficulty: 0 to 2
};

class cBECharacterInterface : public cBEInterface {
public:
    float getScale(int rider) const;
    bool getIsGoofyFoot(int rider) const;
    int getWeight(int rider) const;
};

struct tBEStatDB {
    signed char cSpeed, cAccel, cTrick, cEdging, cSpin, cToughness, cStability;
};

struct tBEStatDefault {
    signed char eCharacterID;
    tBEStatDB start;
    signed char cMaxSpeed, cMaxAccel, cMaxTrick, cMaxEdging, cMaxSpin, cMaxToughness, cMaxStability;
};

// A rider's abilities, each the level over the most there is (be/beintstat.cpp).
class cBEStatInterface : public cBEInterface {
public:
    float getAccelerationAttrib(int rider, int level) const;
    float getStrikingAttrib(int rider, int level) const;
    float getLandingAttrib(int rider, int level) const;
    float getBalanceAttrib(int rider, int level) const;
    float getRecoveryAttrib(int rider, int level) const;
    float getSpeedAttrib(int rider, int level) const;
    float getTrickAttrib(int rider, int level) const;
    float getBrakingAttrib(int rider, int level) const;
    float getEdgingAttrib(int rider, int level) const;
    float getCollisionAttrib(int rider, int level) const;
    float getSpinAttrib(int rider, int level) const;
    bool shouldCelebrateTrick(int rider, int trick) const;
    void setStatLevel(int rider, int level);
};

class cBEMissionInterface : public cBEInterface {
public:
    bool isSessionPoint(int, int) const { return false; }
};
class cBEEconInterface : public cBEInterface {
public:
    int getMoney(int) const { return 0; }
    void addMoney(int, int) {}
};
class cBERewardInterface : public cBEInterface {
public:
    template <class... A> void awardUserBigChallenge(A...) {}
    template <class... A> void awardUserCollectible(A...) {}
    template <class... A> int awardUserCash(A...) { return 0; }
};
class cBE {
public:
    static cBE* getBE();
    cBEInterface* getInterface(eBE_Interface kind);
};

struct cBERules {
    static bool getNoCheckPoints() { return true; }
    static constexpr struct { int MyRules; } mRules = { 0 };
    // Whether the power-ups of each kind are left out.
    static bool getUnknownBit6() { return false; }
    static bool getUnknownBit7() { return false; }
    static bool getUnknownBit8() { return false; }
};

struct tBEBAGTData {
    struct tSlot {
        unsigned char UberVar[2]; // [1] is the second uber's
        unsigned short Unknown2;  // a bit per variant
        unsigned short Unknown4;  // a bit per variant
    } Slots[85];
};

struct tBEGrabPointsDB {
    int pointsPerGrab;
    int pointsPerSec;
};

struct cBELibrary {
    static int getProfileIndex(int) { return 0; }
    static int getCharacterID(int rider);
    static int getCheatCharacterID(int rider); // 0 for the ten who are none
    static tBEGrabPointsDB grabPointsDB[85];
    static tBEStatDefault statDefault[10];
};
void initGrabPoints(tBEGrabPointsDB* grabPointsDB); // tables.cpp

// ---- Pictures and scripts: not from here

class cScriptObjRider {
public:
    virtual ~cScriptObjRider() {}
    virtual cRider* GetAttachedRider() = 0;
};

// The effects riders leave are drawn by the online engine.
template <int Kind> class cRiderFX {
public:
    void reset() {}
    void update() {}
    void render() {}
    void addLanding(const t4Vector&, const t4Vector&, int, float, int) {}
};
struct cBoardTrailFX : cRiderFX<2> {};
struct cSpeedBoostFX : cRiderFX<3> {};
struct cTrickBoostFX : cRiderFX<4> {};
struct cAirStreamerFX : cRiderFX<5> {};
struct cAngerFX : cRiderFX<6> {};
struct cPlayerIndicatorFX : cRiderFX<7> {};
struct cPunchFX : cRiderFX<9> {};
struct cCheatFX : cRiderFX<10> {
    void setCheatInput(int) {}
};
struct cPlayerLights {
    void Clear() {}
};
struct cWorldPainterMan {
    static void reset() {}
};
struct cRenderToggles {
    static constexpr bool m_DisableAIVisualFX = false;
};

enum eRenderStateQueryId : int {};
struct cRenderStateMan {
    static void update(eRenderStateQueryId rider, float x, float y, float z);
    static float PlayerWindIntensity(eRenderStateQueryId rider);
    static float WindRotation(eRenderStateQueryId rider);
};

// The scripts of the course's things (wscript/wscriptman.h).
class cWScriptMan {
public:
    static cWScriptMan* TheWScriptMan;
    void eventTrick(const tTrickNameDef*) {}
    void eventJump() {}
    void eventLand() {}
    void eventWipeout() {}
    void eventReset() {}
    void doOnCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being);
    bool hasOnFocusScript(tInstanceRecord* instance) const;
    void doOnFocusScript(tInstanceRecord* instance);
    bool hasOnLoseFocusScript(tInstanceRecord* instance) const;
    void doOnLoseFocusScript(tInstanceRecord* instance);
    bool hasOnExpireScript(tInstanceRecord* instance) const;
    void doOnExpireScript(tInstanceRecord* instance);
    void doOnInitScript(tInstanceRecord* instance);
    void doOnFrameUpdateScript(tInstanceRecord* instance);
    void upFocusScript(tInstanceRecord* instance);
    void downFocusScript(tInstanceRecord* instance);

    tInstanceRecord* Inst = 0;
    const tCollideInfo* CollideInfo = 0;
    const tIntersectInfo* IntersectInfo = 0;
    int Being = -1;

private:
    void runOf(tInstanceRecord* instance, int which);
};

struct cCamTriggerMan {
    void checkCollisions(cRider& rider); // of the race's own (camera/trigger)
};
inline cCamTriggerMan gCamTriggerMan;

class cPadDevice {
public:
    void clearAllVibrations() {}
    int numActuators() const { return 0; }
    void setActuator(int, float) {}
};

// ---- Sound: what there is to hear is noted down, for ../sounds.cpp to tell the sound system

enum { keCharGruntLength_Short, keCharGruntLength_Long, keCharGruntLength_Cycle };
enum { keIcon_SpeedBoost, keIcon_TrickBoost, keIcon_TrickMultiplier, keIcon_Points };

enum eSoundCall {
    kSC_Lift,
    kSC_Land,
    kSC_Wipeout,
    kSC_WipeoutHit,
    kSC_WipeoutSlideStart,
    kSC_WipeoutSlideEnd,
    kSC_WipeoutTumbleStart,
    kSC_WipeoutTumbleEnd,
    kSC_ResetWipeoutRecoverHit,
    kSC_PlayWipeoutRecoverHit,
    kSC_PlayWipeoutRecoverFull,
    kSC_WallCollision,
    kSC_Punch,
    kSC_RiderCollision,
    kSC_KnockdownSFX,
    kSC_HandPlantSound,
    kSC_PlayerResetEvent,
    kSC_PlayAniTag,
    kSC_PlayGrunt,
    kSC_PlayBumpGrunt,
    kSC_TurboOn,
    kSC_TurboOff,
    kSC_TurboDeny,
    kSC_BoostBar,
    kSC_Tweak,
    kSC_PointsEvent,
    kSC_MaxPowerEvent,
    kSC_LoseMaxPowerEvent,
    kSC_UberRailDeny,
    kSC_StartUberSpin,
    kSC_EndUberSpin,
    kSC_LandedUberTrick,
    kSC_SetRailSurface,
};
// Something the sound system was told of, with what the rider was on just then.
struct tSoundCall {
    eSoundCall What;
    float A; // what came with it
    int B;
    int Motion, Surface; // eMotionState, eSurfaceType
};
void note(eSoundCall what, cRider* rider, float a = 0.0f, int b = 0);

// Stands in for the game's sound system (sound/ssxaudio.h): the ride never waits for what is heard.
class cSoundNotes {
public:
    void Lift(cRider* rider) { note(kSC_Lift, rider); }
    void WipeoutHit(cRider* rider) { note(kSC_WipeoutHit, rider); }
    void WipeoutSlideStart(cRider* rider) { note(kSC_WipeoutSlideStart, rider); }
    void WipeoutSlideEnd(cRider* rider) { note(kSC_WipeoutSlideEnd, rider); }
    void WipeoutTumbleStart(cRider* rider) { note(kSC_WipeoutTumbleStart, rider); }
    void WipeoutTumbleEnd(cRider* rider) { note(kSC_WipeoutTumbleEnd, rider); }
    void ResetWipeoutRecoverHit(cRider* rider) { note(kSC_ResetWipeoutRecoverHit, rider); }
    void PlayWipeoutRecoverFull(cRider* rider) { note(kSC_PlayWipeoutRecoverFull, rider); }
    void Punch(cRider* puncher, cRider* victim)
    {
        note(kSC_Punch, puncher);
        note(kSC_Punch, victim);
    }
    void RiderCollision(cRider* rider, cRider* other);
    void KnockdownSFX(cRider* rider) { note(kSC_KnockdownSFX, rider); }
    // Nothing is said yet, but who is hit can be heard.
    void PlayBumpSpeech(cRider*, cRider* victim, int, int) { note(kSC_PlayGrunt, victim, 0.0f, keCharGruntLength_Short); }
    void WallCollision(cRider* rider) { note(kSC_WallCollision, rider); }
    void HandPlantSound(cRider* rider) { note(kSC_HandPlantSound, rider); }
    void PlayerResetEvent(cRider* rider) { note(kSC_PlayerResetEvent, rider); }
    void TurboOff(cRider* rider) { note(kSC_TurboOff, rider); }
    void TurboDeny(cRider* rider) { note(kSC_TurboDeny, rider); }
    void Tweak(cRider* rider) { note(kSC_Tweak, rider); }
    void MaxPowerEvent(cRider* rider) { note(kSC_MaxPowerEvent, rider); }
    void LoseMaxPowerEvent(cRider* rider) { note(kSC_LoseMaxPowerEvent, rider); }
    void UberRailDeny(cRider* rider) { note(kSC_UberRailDeny, rider); }
    void StartUberSpin(cRider* rider) { note(kSC_StartUberSpin, rider); }
    void EndUberSpin(cRider* rider) { note(kSC_EndUberSpin, rider); }
    void Land(cRider* rider, float speed) { note(kSC_Land, rider, speed); }
    void Wipeout(cRider* rider, float boost) { note(kSC_Wipeout, rider, boost); }
    void PlayWipeoutRecoverHit(cRider* rider, float percent) { note(kSC_PlayWipeoutRecoverHit, rider, percent); }
    void PlayAniTag(cRider* rider, int tag) { note(kSC_PlayAniTag, rider, 0.0f, tag); }
    void PlayGrunt(cRider* rider, int kind, int) { note(kSC_PlayGrunt, rider, 0.0f, kind); }
    void PlayBumpGrunt(cRider* rider, int local) { note(kSC_PlayBumpGrunt, rider, 0.0f, local); }
    void TurboOn(cRider* rider, bool on) { note(kSC_TurboOn, rider, 0.0f, on); }
    void BoostBar(cRider* rider, float bar, float) { note(kSC_BoostBar, rider, bar); }
    void PointsEvent(cRider* rider, int points) { note(kSC_PointsEvent, rider, 0.0f, points); }
    void LandedUberTrick(cRider* rider, int numUbers, int totalUbers) { note(kSC_LandedUberTrick, rider, static_cast<float>(totalUbers), numUbers); }
    void SetRailSurface(int surface) { note(kSC_SetRailSurface, 0, 0.0f, surface); }
    // Nothing to be heard of here yet: other riders, objects, speech, the crowd.
    template <class... A> void CollisionSound(A...) {}
    template <class... A> void LandedMonsterCombo(A...) {}
    template <class... A> void OnFinishEvent(A...) {}
    template <class... A> void PlayBoardPressWipeoutSpeech(A...) {}
    template <class... A> void PlayBoostSpeech(A...) {}
    template <class... A> void ChangePosition(A...) {}
    template <class... A> void PlayCheckpointSpeech(A...) {}
    template <class... A> void PlayFinishSpeech(A...) {}
    template <class... A> void PlayIconSound(A...) {}
    template <class... A> void WorldSound(A...) {}
    template <class... A> void AttachSound(A...) {}
    template <class... A> void DetachSound(A...) {}
    template <class... A> void PlayReactionSpeech(A...) {}
    template <class... A> void PlayWipeoutEndSpeech(A...) {}
    template <class... A> void RiderCreated(A...) {}
    template <class... A> void RiderDeleted(A...) {}
    template <class... A> void SetCurTrickPower(A...) {}
    template <class... A> void UpdateAudioWorldPainter(A...) {}
};
inline cSoundNotes sSoundNotes;
inline cSoundNotes* const gSSXAudio = &sSoundNotes;
struct cAudioInterface {
    static cSoundNotes* bxAudio() { return &sSoundNotes; }
};

// ---- The race (main/ssxapp.h, main/game.h, ai/ai.h)

enum tRaceRankType { AI_RR_None = 0, AI_RR_DistToFinish = 1, AI_RR_TotalPoints = 2 };
enum tAIState { AIS_PreRace = 3, AIS_Countdown = 4, AIS_Race = 5, AIS_EndRace = 6 };

class cDangerMan {
public:
    int GetRiderDangerLevel(int) const { return 0; }
};

class cAI {
public:
    int getAITick() const { return AITick; }
    int getEventTimerTick() const { return EventTimerTick; }
    float getRaceTimeElapsed() const { return EventTimerTick * TICK_DT; }
    tAIState getAIState() const { return State; }
    bool isRaceFinished() const { return State == AIS_EndRace; }
    int getNumRiders() const { return NumberOfRidersAllocated; }
    cRider* getRider(int index) const { return Riders[index]; } // 0 for none
    bool isAILoadedAndReady() const { return true; }
    // ai/aigroup.cpp: the riders among each other.
    void InitGroupAI();
    void RefreshGroupAI();
    void UpdateGroupAI();
    void UpdateAggression();
    void UpdateRankingPlacement();
    int ridersOnPath(cAIPath* path);
    int aiRidersOnPath(cAIPath* path);
    cDangerMan* getDangerMan() { return &DangerMan; }

    int AITick;
    int EventTimerTick;
    tAIState State;
    int CountdownTicksLeft; // to the start
    tRaceRankType RaceRankType;
    int NumberOfRidersAllocated; // all of them
    int NumberOfComputersAllocated;
    static constexpr int NumberOfActorsAllocated = 0;
    cRider* Riders[PORT_MAX_RIDERS];
    cDangerMan DangerMan;
    cRandom Random;
};

class cGameViewMan {
public:
    cCamera* getView(int) { return View; }
    cCamera* View;
};

enum { eTransitionInitiator_Rider = 1 };
class cTransitionMan {
public:
    bool IsTransitionActive() const { return false; }
    int GetTransitionInitiator() const { return 0; }
    void EndTransition() {}
    template <class... A> void StartTransition(A...) {}
};

class cReplayCache {
public:
    template <class T> void updateControlCmd(T&) {}
};
class cReplay {
public:
    bool isPlayback() const { return false; }
    cReplayCache* addCache() { return 0; }
    void removeCache(cReplayCache*) {}
    template <class... A> void eventChapter(A&&...) {}
    template <class... A> void eventJump(A&&...) {}
    template <class... A> void eventLand(A&&...) {}
    template <class... A> void eventReset(A&&...) {}
    template <class... A> void eventWipeout(A&&...) {}
};
class cPlaybackMan {
public:
    bool isActive() const { return false; }
};
class cSectionMan {
public:
    int getBESectionIDFromWorldSectionID(int) const { return Section; }
    int Section; // an eBESectionID; 11 to 13 are the halfpipes'
    int mBELocationID;
};

class cGameModeMan {
public:
    bool isTimed() const { return false; }
    int getTimeLimitSec() const { return 0; }
    void raceFinish(int, const tRiderStats*) {}
    bool riderCheckpointHit(int, int) { return false; }
    bool bIsLastHeat;
    int iHeatNum = 3; // the final, as single events are
};
class cGameComm {
public:
    static constexpr cGameComm* mGameComm = 0;
    bool mLocalFinishedRace, mRemoteFinishedRace;
};

class cSurfPropCache;
class cCameraTriggerMan;
class cGame {
public:
    cAI* getAI() { return AI; }
    cBXNash* getNash() { return Nash; }
    cSurfPropCache* getSurfPropCache() { return SurfProps; }
    cGameViewMan* getViewMan() { return ViewMan; }
    cTransitionMan* getTransitionMan(int) { return &Transition; }
    cReplay* getReplay() { return &Replay; }
    cPlaybackMan* getPlaybackMan() { return &Playback; }
    cSectionMan* getSectionMan() { return &Sections; }
    int getCurrentState() const { return 4; }

    cAI* AI;
    cBXNash* Nash;
    cSurfPropCache* SurfProps;
    cGameViewMan* ViewMan; // 0 when nobody looks
    cCameraTriggerMan* CameraTriggers;
    cTransitionMan Transition;
    cReplay Replay;
    cPlaybackMan Playback;
    cSectionMan Sections;
};

// Who rides (cBECharacterInterface and cBEStatInterface keep it in the game).
struct tRiderBuild {
    int CharacterID;
    float Scale;
    bool IsGoofy;
    int Weight;
    tBEStatDB Stats; // levels, up to 11
    bool Fixed;      // whether these are the abilities instead, for checking against recorded rides
    float Speed, Accel, Braking, Edging;
    // What of their outfit burns, smokes or sparks (tCharBolt's SpecialID and SpecialIDs, visualfx/boltonfx.cpp).
    struct tBolt {
        int SpecialID;
        int SpecialIDs[2];
    };
    std::vector<tBolt> Bolts;
};

// What a rider throws up, drawn by the online engine: pictures that face the eye, and ribbons between pairs of points.
// Moved is how far each came in the last step, and colours are 0 to 1.
struct tRiderEffects {
    struct tPuff {
        int Texture; // an effect texture's number
        t4Vector P, Moved;
        float Size;  // from the middle to an edge
        float Colour[4];
        bool Adds = false; // light on top, as sparks are (blend 7: Cs * As + Cd)
    };
    struct tEdge {
        t4Vector P, Moved;
        float U, V;
        float Colour[4];
    };
    struct tRibbon {
        int Texture, First, Count; // in Edges
    };
    std::vector<tPuff> Puffs;
    std::vector<tEdge> Edges;
    std::vector<tRibbon> Ribbons;
};

class cSSXApp {
public:
    static constexpr int TimerHz = 60;
    int getTimerHz() const { return TimerHz; }
    cGame* getGame() { return Game; }
    cGameModeMan* getGameManager() { return GameModeMan; }

    cGame* Game;
    cGameModeMan* GameModeMan;
    cPathSys* Paths; // gPaths in the game
    cWorld* World;
    cBucketMan* Buckets; // gBucketMan in the game
    eBELocationID Location;
    // Each rider's, by their number in the race (cRider::AIIndex).
    tRiderBuild Build[PORT_MAX_RIDERS];
    tBEBAGTData UberChoices[PORT_MAX_RIDERS];
    tBERelationDB Aggression[PORT_MAX_RIDERS][PORT_MAX_RIDERS]; // how the second feels about the first
    std::vector<tSoundCall> Heard[PORT_MAX_RIDERS];             // in this step
    struct tWind {
        bool Known;
        float Speed, Rotation;
    } Wind[PORT_MAX_RIDERS];
    tARGB GroundColour[PORT_MAX_RIDERS];  // of the ground around them in its light, as it is sent back
    float Temperature[PORT_MAX_RIDERS];   // of the air, degrees
    tRiderEffects Effects[PORT_MAX_RIDERS];
    int Difficulty;
    int Current; // whose turn it is in the step
    // Who was punched in this step and is moved by another machine, which has to be told.
    struct tBlow {
        int From, To;
        float Strength;
        t4Vector Direction;
    };
    std::vector<tBlow> Blows;
    // For the drops on the camera, which the HUD has (visualfx/splashfx.h): where riders landed hard since it last looked
    // (cSplashManager::ReportImpact), and whether the one it films was put back, which wipes them.
    struct tSplash {
        t4Vector At;
        float Speed;
    };
    std::vector<tSplash> Splashes;
    bool LensWiped = false;
};
extern cSSXApp* SSXApp; // the race that is worked on

int AITick();
// The riders' own random numbers. They start the same each time: a ride has to go the same way for everybody.
unsigned int _AIrand();
float AIfrand(float lo, float hi);

} // namespace ssx::online::ssx3::game

#endif // OUTSIDE_H
