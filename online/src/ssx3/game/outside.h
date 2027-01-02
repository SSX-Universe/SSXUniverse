// What the files copied from SSX 3 ask of the rest of the game, by the game's names. This file is ours: where the real
// thing is needed it is made outside and put into the cSSXApp of the race (../stage.h), and the rest does nothing here.
// There is one cSSXApp for a race with all who are in it; whoever calls into the copies puts theirs into `SSXApp` first.
#ifndef OUTSIDE_H
#define OUTSIDE_H

#include "cheats.h"
#include "common.h"
#include "render/rendertoggles.h"
#include "render/irradiance.h"
#include "render/screentint.h"
#include "ai/riderstates.h"
#include "bx/bxutil.h"
#include "vector.h"
#include "argb.h"
#include "core/arena.h"

#include <algorithm>
#include <functional>
#include <iterator>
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


inline void MEM_fill(void* dest, unsigned int value, int count) { memset(dest, static_cast<int>(value & 0xFF), count); }
inline void MEM_copy(void* dest, const void* source, int count) { memcpy(dest, source, count); }


// ---- The world (wscript/wscriptman.h, world/worldcache.h, world/chunkresolve.h)


struct tPatchRecord; // world/worldcache.h
class cSectionMan;  // main/sectionman.h
class cWorld;       // world/world.h

// Things, their models and paths are in object/worldrecords.h and object/spline3d.h.
class cBucketMan;
class cInstanceNode;
class cRailModifier;
class cWScriptMan;
class cWorld;
struct tInstanceRecord;
struct tSplineRecord;

class cBXNash;
class t4Vector;
// ONLINE: the colour of the ground under a place there, as calculatePatchColour gives it for the game's own (../stage.cpp).
bool onlineGroundColour(const t4Vector& at, tARGB& colour);
// ONLINE: the wind at a place on a course that isn't the game's own world, which has no world painter (km/h, degrees, and
// the part of a change to it made in a tick), from the course (../stage.cpp). False where there is none.
bool onlineWind(float x, float y, float& speed, float& rotation, float& part);
// ONLINE: a rider's wind there, kept as cRenderStateMan::update keeps it from the world painter (outside.cpp).
void onlineUpdateWind(int rider, float x, float y);
float onlineWindSpeed(int rider);
float onlineWindRotation(int rider);

// ---- What the game keeps of players and events (be/)

enum eBE_Interface {
    kInt_Newrace = 0, kInt_Newplayer = 1, kInt_Character = 2, kInt_Stat = 3, kInt_BAGT = 6, kInt_Network = 7, kInt_Mission = 10, kInt_Economy = 11, kInt_Reward = 13,
};
enum eBELocationID {
    kLOCATION_ARA1, kLOCATION_BRA2, kLOCATION_CRA3, kLOCATION_DRA4, kLOCATION_ERA5, kLOCATION_ASS1, kLOCATION_DSS2, kLOCATION_ESS3, kLOCATION_ABA1,
    kLOCATION_CBA2, kLOCATION_EBA3, kLOCATION_BHP1, kLOCATION_CHP2, kLOCATION_EHP3, kLOCATION_ABC1, kLOCATION_DBC2, kLOCATION_EBC3,
    kLOCATION_HUB_A, kLOCATION_HUB_B, kLOCATION_HUB_C, kLOCATION_HUB_D, kLOCATION_HUB_E, kLOCATION_DEBUG, kMAX_LOCATIONS,
};
enum eBEPeakID { kPEAK_1 = 0, kPEAK_2 = 1, kPEAK_3 = 2 };
enum eBEGamePath { kGAMEPATH_WORLDCIRCUIT = 0, kGAMEPATH_SINGLEEVENT = 1, kGAMEPATH_MULTIPLAYER = 2 };
enum eBEGameMode {
    kGAMEMODE_RACE = 0, kGAMEMODE_SLOPESTYLE, kGAMEMODE_BIGAIR, kGAMEMODE_HALFPIPE, kGAMEMODE_FREERIDE, kGAMEMODE_TIMECHALLENGE, kGAMEMODE_PNTSCHALLENGE, kGAMEMODE_NUM,
};
enum eBEGameEvent { kGAMEEVENT_RACE = 0, kGAMEEVENT_SLOPESTYLE = 1, kGAMEEVENT_SUPERPIPE = 2, kGAMEEVENT_BIGAIR = 3, kGAMEEVENT_RIVALTIME = 4, kGAMEEVENT_RIVALPOINTS = 5, kGAMEEVENT_TIME_PEAK1 = 6, kGAMEEVENT_POINTS_PEAK1 = 9, kGAMEEVENT_FREERIDE = 12, kGAMEEVENT_NUM = 14 };
enum eBESectionType {
    kSECTIONTYPE_COURSE = 0, kSECTIONTYPE_HUB = 1, kSECTIONTYPE_SPOKE = 2, kSECTIONTYPE_TRANSPORT = 3, kSECTIONTYPE_SKY = 4, kSECTIONTYPE_NUM = 5,
};
// World sections (be/belibrary.h).
enum eBESectionID {
    kSECTION_ARA1 = 0,
    kSECTION_BRA2 = 1,
    kSECTION_CRA3 = 2,
    kSECTION_DRA4 = 3,
    kSECTION_ERA5 = 4,
    kSECTION_ASS1 = 5,
    kSECTION_DSS2 = 6,
    kSECTION_ESS3 = 7,
    kSECTION_ABA1 = 8,
    kSECTION_CBA2 = 9,
    kSECTION_EBA3 = 10,
    kSECTION_BHP1 = 11,
    kSECTION_CHP2 = 12,
    kSECTION_EHP3 = 13,
    kSECTION_ABC1 = 14,
    kSECTION_DBC2 = 15,
    kSECTION_EBC3 = 16,
    kSECTION_HUB_A = 17,
    kSECTION_HUB_B = 18,
    kSECTION_HUB_C = 19,
    kSECTION_HUB_D = 20,
    kSECTION_HUB_E = 21,
    kSECTION_EBC3_E = 22,
    kSECTION_E_ERA5 = 23,
    kSECTION_E_ESS3 = 24,
    kSECTION_E_EHP3 = 25,
    kSECTION_E_EBA3 = 26,
    kSECTION_ERA5_C = 27,
    kSECTION_C_CRA3 = 28,
    kSECTION_C_CHP2 = 29,
    kSECTION_C_CBA2 = 30,
    kSECTION_CRA3_D = 31,
    kSECTION_DBC2_D = 32,
    kSECTION_D_DRA4 = 33,
    kSECTION_D_DSS2 = 34,
    kSECTION_DRA4_A = 35,
    kSECTION_ABC1_A = 36,
    kSECTION_A_ARA1 = 37,
    kSECTION_A_ASS1 = 38,
    kSECTION_A_ABA1 = 39,
    kSECTION_ARA1_B = 40,
    kSECTION_B_BRA2 = 41,
    kSECTION_B_BHP1 = 42,
    kSECTION_TRANSPORT = 43,
    kSECTION_SKY_A = 44,
    kSECTION_SKY_B = 45,
    kSECTION_SKY_C = 46,
    kSECTION_SKY_D = 47,
    kSECTION_SKY_E = 48,
    kSECTION_SKY_F = 49,
    kSECTION_SKY_G = 50,
    kSECTION_SKY_H = 51,
    kSECTION_SKY_I = 52,
    kSECTION_SKY_J = 53,
    kSECTION_SKY_K = 54,
    kSECTION_SKY_L = 55,
    kSECTION_SKY_M = 56,
    kSECTION_SKY_N = 57,
    kSECTION_SKY_O = 58,
    kSECTION_DEBUG = 59,
    kMAX_SECTIONS = 60,
};
// One world section (be/belibrary.h). Size 0x18.
struct tBESectionDB {
    /* 0x00 */ int sectionID; // eBESectionID
    /* 0x04 */ char fileName[16];
    /* 0x14 */ eBESectionType type;
};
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

// A medal (be/be.h).
enum eBEMedalID { kMEDAL_NONE = -1, kMEDAL_PLATINUM = 0, kMEDAL_GOLD = 1, kMEDAL_SILVER = 2, kMEDAL_BRONZE = 3, kMEDAL_NUM = 4 };

enum eBELocationType { kLOCATIONTYPE_COURSE = 0, kLOCATIONTYPE_HUB = 1, kLOCATIONTYPE_NUM = 2 };
// One location (course or hub; be/belibrary.h). Size 0x64.
struct tBELocationDB {
    /* 0x00 */ eBELocationID locationID;
    /* 0x04 */ char locationName[32];
    /* 0x24 */ char shortName[16];
    /* 0x34 */ char fileName[16];
    /* 0x44 */ char bigfileName[16];
    /* 0x54 */ eBEPeakID segmentID;
    /* 0x58 */ eBELocationType type;
    /* 0x5C */ int scriptID;
    /* 0x60 */ int difficulty; // eLocationDifficulty
};

eBEPeakID PeakOfLocation(eBELocationID location);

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
    const char* getSectionFile(int section) const;
    eBELocationID getLocationIDFromScript(int script) const;
    eBESectionType getSectionType(int section) const;
};

class cBENewPlayerInterface : public cBEInterface {
public:
    bool isFirstTimeWC(int) const { return false; }
    bool getUseDualShock(int) const { return true; } // whether to is the app's business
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

// The mountain's challenges and collectables (be/beintmission.h), which are never on in SSX Online: none is open.
class cBEMissionInterface : public cBEInterface {
public:
    bool isSessionPoint(int, int) const { return false; }
    void setIsShowIcon(unsigned int, bool) {}
    void setIsReady(unsigned int, bool) {}
    void setIsLocked(unsigned int, bool) {}
    void setIsCompleted(unsigned int, bool) {}
    void setIsAvailable(unsigned int, bool) {}
    bool isMissionLocked(unsigned int) const { return true; }
    bool isMissionCompleted(unsigned int) const { return false; }
    bool isMissionAvailable(unsigned int) const { return false; }
    unsigned int getNextMissionID(unsigned int) const { return 0xFFFFFFFF; }
    int getDiffLevel(unsigned int) const { return 0; }
    void setBit(int, int, unsigned int) {}
    bool isMissionShowIcon(unsigned int) const { return false; }
    bool isMissionReady(unsigned int) const { return false; }
    bool isBitSet(int, int, unsigned int) const { return false; }
    int getCurrentCollectByType(int, unsigned int) const { return 0; }
};
class cBEEconInterface : public cBEInterface {
public:
    int getMoney(int) const { return 0; }
    void addMoney(int, int) {}
    int getCollectableCash(eBEPeakID) const { return 0; }
    int getMissionCash(int) const { return 0; }
};
// The network game's settings (be/beintnetwork.h): SSX Online is always one, so nothing posts the front end's messages.
class cBENetworkInterface : public cBEInterface {
public:
    bool getIsNetworkGame() const { return true; }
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
    static tBESectionDB sectionDB[50]; // be/besections.cpp
    static tBELocationDB locationDB[kMAX_LOCATIONS]; // be/besections.cpp
};
void initGrabPoints(tBEGrabPointsDB* grabPointsDB); // tables.cpp

// ---- Pictures and scripts: not from here

class cScriptObjRider {
public:
    virtual ~cScriptObjRider() {}
    virtual cRider* GetAttachedRider() = 0;
};

// The effect of riders that isn't here: the beam over the other player of a split screen, in place of which SSX Online
// shows names.
template <int Kind> class cRiderFX {
public:
    void reset() {}
    void update() {}
    void render() {}
};
struct cPlayerIndicatorFX : cRiderFX<7> {};
struct cCamTriggerMan {
    void checkCollisions(cRider& rider); // of the race's own (camera/trigger)
};
inline cCamTriggerMan gCamTriggerMan;

class cPadDevice {
public:
    void clearAllVibrations() { SmallMotor = LargeMotor = 0; }
    int numActuators() const { return 2; }
    void setActuator(int actuator, float strength) // cPS2PadDevice's (input/ps2pad.cpp)
    {
        if (actuator == 1) {
            SmallMotor = strength != 0.0f ? 1 : 0;
        } else {
            LargeMotor = 0;
            if (strength != 0.0f) {
                float speed = strength * 205.0f + 50.0f;
                LargeMotor = static_cast<int>(speed < 50.0f ? 50.0f : speed > 255.0f ? 255.0f : speed);
            }
        }
    }
    int SmallMotor = 0; // on or off
    int LargeMotor = 0; // off, or 50 to 255
};

// ---- Sound: what there is to hear is noted down, for ../sounds.cpp to tell the sound system

enum { keCharGruntLength_Short, keCharGruntLength_Long, keCharGruntLength_Cycle };
enum { keIcon_SpeedBoost, keIcon_TrickBoost, keIcon_TrickMultiplier, keIcon_Points, keIcon_Collectable };

struct tInstanceRecord;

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
    kSC_Avalanche, // B: started (1) or ended (0)
    kSC_PlayThunder, // some time after a flash of lightning (render/screentint)
    // What the announcer says (sound/ssxSpeech.cpp): B is what it is told.
    kSC_PlayBoostSpeech,
    kSC_PlayFinishSpeech,
    kSC_PlayCheckpointSpeech,
    kSC_LandedMonsterCombo,
    kSC_PlayIconSound, // A: the multiplier, B: the icon (eIconType)
    kSC_ChangePosition, // A: the rider's ranking, B: their new place from 0
    // The course's things (Id: the thing's resource id; At: where it is).
    kSC_WorldSound,   // B: the sound
    kSC_AttachSound,  // B: the sound
    kSC_MoveAttached, // B: the sound, which goes where the thing went
    kSC_DetachSound,  // B: the sound
    kSC_CollisionSound, // a rider hit it; B: the mesh
    kSC_AttachAudioBank,   // a section's bank came (Id: the bank's resource id)
    kSC_UnAttachAudioBank, // and went
    kSC_Painted, // what the course's world painter asks for here changed; Id: the mix, A: the music's type, B: its value
    kSC_Section, // the first rider is on another section of the world (Id), B: its eBESectionID
    // What riders say (With: the other rider's AIIndex).
    kSC_PlayReactionSpeech,         // B: the flag
    kSC_PlayWipeoutEndSpeech,
    kSC_PlayBoardPressWipeoutSpeech,
    kSC_PlayBumpSpeech, // to the victim, by With; B: arg3, and 2 for a knockdown
};
// Something the sound system was told of, with what the rider was on just then.
struct tSoundCall {
    eSoundCall What;
    float A; // what came with it
    int B;
    int Motion, Surface; // eMotionState, eSurfaceType
    int Uber;            // eUberState
    unsigned int Id;     // of a thing on the course
    float X, Y, Z;       // where it is
    int With = -1, With2 = -1; // other riders it concerns, by AIIndex
};
void note(eSoundCall what, cRider* rider, float a = 0.0f, int b = 0);
// What the course does, which this machine's player hears (as kSC_Avalanche).
void noteWorld(eSoundCall what, unsigned int id, int b, const t4Vector* at);
// A thing's resource id, of those the world has; -1 for another.
unsigned int onlineInstanceId(const struct tInstanceRecord* instance);

// Stands in for the game's sound system (sound/ssxaudio.h): the ride never waits for what is heard.
class cSoundNotes {
public:
    void StartSpeechCooldown() {}
    // How loud the crowd cheers (sound/crowdsys), which its pictures follow. The sounds say it after each step; nothing
    // that rides goes by it.
    int GetInstanceIntensity(int) { return CrowdLevel; }
    int CrowdLevel = 0;
    // An avalanche began or ended; this machine's player hears its rumble (cSSXAudio::Avalanche), as the game's focus rider.
    void Avalanche(bool start);
    void AvalancheGroundHit(const t4Vector&) {} // empty in the game, too
    void BigChallengeBegin(unsigned int) {} // the mountain's challenges: none online
    void BigChallengeFailed(bool) {}
    void BigChallengeComplete() {}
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
    void LandedMonsterCombo(cRider* rider) { note(kSC_LandedMonsterCombo, rider); }
    void PlayBoostSpeech(cRider* rider, int value) { note(kSC_PlayBoostSpeech, rider, 0.0f, value); }
    void PlayCheckpointSpeech(cRider* rider, int value) { note(kSC_PlayCheckpointSpeech, rider, 0.0f, value); }
    void PlayFinishSpeech(cRider* rider, int value) { note(kSC_PlayFinishSpeech, rider, 0.0f, value); }
    void PlayIconSound(int type, cRider* rider, float multiplier) { note(kSC_PlayIconSound, rider, multiplier, type); }
    void ChangePosition(cRider* rider, cRider* behind, cRider* ahead, int ranking, int place);
    void PlayBumpSpeech(cRider* attacker, cRider* victim, int arg3, int knockdown);
    void PlayReactionSpeech(cRider* rider, int flag) { note(kSC_PlayReactionSpeech, rider, 0.0f, flag); }
    void PlayWipeoutEndSpeech(cRider* rider) { note(kSC_PlayWipeoutEndSpeech, rider); }
    void PlayBoardPressWipeoutSpeech(cRider* rider) { note(kSC_PlayBoardPressWipeoutSpeech, rider); }
    // The course's things (wscript/wscriptfunc.cpp, ai/ridercollide.cpp), in course_world.cpp.
    void WorldSound(struct tInstanceRecord* inst, int sound);
    void AttachSound(struct tInstanceRecord* inst, int sound, int mesh);
    void DetachSound(struct tInstanceRecord* inst, int sound, int mesh);
    void CollisionSound(const cRider* rider, struct tInstanceRecord* inst, int mesh);
    // Each step, where the things that have sounds attached are now (cSSXAudio::UpdateAttachedSounds's part).
    void UpdateAttachedSounds();
    struct tAttached {
        struct tInstanceRecord* Inst;
        int Sound, Mesh;
    };
    std::vector<tAttached> Attached;
    // Nothing to be heard of here yet: what riders say.
    template <class... A> void OnFinishEvent(A...) {}
    template <class... A> void RiderCreated(A...) {}
    template <class... A> void RiderDeleted(A...) {}
    template <class... A> void SetCurTrickPower(A...) {}
    // Asks the world painter for the music and mix where this machine's player is, and says when they change.
    void UpdateAudioWorldPainter(cRider* rider);
    class cWorldPainterQuery *MusicQuery = 0, *MixQuery = 0; // of the world that is there (CourseWorld::Use)
    int PaintedMix = -2, PaintedType = -2, PaintedValue = -2;
    void PaintAnew(); // somebody else is listened to: what is asked for there is said at once, whatever it was before
};
inline cSoundNotes sSoundNotes;
inline cSoundNotes* const gSSXAudio = &sSoundNotes;
struct cAudioInterface {
    static cSoundNotes* bxAudio() { return &sSoundNotes; }
};

// ---- The race (main/ssxapp.h, main/game.h, ai/ai.h)

enum tRaceRankType { AI_RR_None = 0, AI_RR_DistToFinish = 1, AI_RR_TotalPoints = 2, AI_RR_Knocks = 3 /* ONLINE */ };
enum tAIState { AIS_PreRace = 3, AIS_Countdown = 4, AIS_Race = 5, AIS_EndRace = 6 };

class cDangerMan;

class cAI {
public:
    int getAITick() const { return AITick; }
    int getEventTimerTick() const { return EventTimerTick; }
    float getRaceTimeElapsed() const { return EventTimerTick * TICK_DT; }
    tAIState getAIState() const { return State; }
    bool isRaceFinished() const { return State == AIS_EndRace; }
    int getNumRiders() const { return NumberOfRidersAllocated; }
    cRider* getRider(int index) const { return Riders[index]; } // 0 for none
    int getNumPlayers() const { return NumPlayers; }
    bool isAILoadedAndReady() const { return true; }
    // ai/aigroup.cpp: the riders among each other.
    void InitGroupAI();
    void RefreshGroupAI();
    void UpdateGroupAI();
    void UpdateAggression();
    void UpdateRankingPlacement();
    int ridersOnPath(cAIPath* path);
    int aiRidersOnPath(cAIPath* path);
    cDangerMan* getDangerMan() { return DangerMan; }

    int AITick;
    int EventTimerTick;
    tAIState State;
    int CountdownTicksLeft; // to the start
    tRaceRankType RaceRankType;
    int NumberOfRidersAllocated; // all of them
    int NumPlayers = 1;          // that people ride (ai/ai.h): the mountain's free-ride challenges are for one
    int NumberOfComputersAllocated;
    static constexpr int NumberOfActorsAllocated = 0;
    cRider* Riders[PORT_MAX_RIDERS];
    cDangerMan* DangerMan = 0; // ai/dangerman.h
    // The players (ai/ai.h): online everybody in the race counts, since each machine works the course out from all of them.
    cRider* getPlayer(int index) const { return Riders[index]; }
    int& NumberOfPlayersAllocated = NumberOfRidersAllocated;
    cRider** const Players = Riders;
    static constexpr int NumberOfMissionRidersLoaded = 0;
    cRider* MissionRiders[1] = {};
    class cFocusMan* FocusMan = 0; // what is live near the riders (ai/focusbox.h)
    class cFocusMan* getFocusMan() { return FocusMan; }
    cRandom Random;
};

class cGameViewMan {
public:
    static constexpr int kMostViews = 4; // ONLINE: as many as play at one window
    cCamera* getView(int view) { return view >= 0 && view < NumViews ? Views[view] : View; }
    unsigned int getNumView() const { return NumViews > 1 ? static_cast<unsigned int>(NumViews) : 1; }
    cCamera* getCurrentView() { return View; }
    unsigned int getCurrentViewNum() const { return m_uiCurrentView; }
    cCamera* Views[kMostViews] = {};
    int NumViews = 0;
    cCamera* View = 0; // the one that is drawn now, and the first between pictures
    unsigned int m_uiCurrentView = 0;
};

enum { eTransitionInitiator_Rider = 1 };
// visualfx/transitionman.h: a grabbed copy of the screen (PSP layout). Size 0x8.
struct tScreenGrabHandle {
    tScreenGrabHandle()
    {
        mMemory = 0;
        mTextureId = -1;
    }
    bool initialized() { return mTextureId != -1; }

    /* 0x0 */ char* mMemory;
    /* 0x4 */ int mTextureId;
};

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
    bool isRecordingOrGamePlayback() const { return true; }  // a race is recorded in the game
    void reset() {}
    void startRace() {}
    cReplayCache* addCache() { return 0; }
    void removeCache(cReplayCache*) {}
    template <class... A> void eventChapter(A&&...) {}
    template <class... A> void eventWScript(A&&...) {}
    cReplay* operator->() { return this; } // cGame keeps one, where the game has a pointer
    template <class... A> void eventJump(A&&...) {}
    template <class... A> void eventLand(A&&...) {}
    template <class... A> void eventReset(A&&...) {}
    template <class... A> void eventWipeout(A&&...) {}
};
// Replays and the challenges' previews (replay/playbackman.h): SSX Online has none.
class cPlaybackMan {
public:
    bool isActive() const { return false; }
    void stop() {}
    void reset() {}
    void purgeLocation() {}
    void initLocation(const char*) {}
    bool setupPreview(unsigned int) { return false; }
    void startPreview() {}
};

class cGameModeMan {
public:
    bool isTimed() const { return false; }
    int getTimeLimitSec() const { return 0; }
    void raceFinish(int, const tRiderStats*) {}
    bool riderCheckpointHit(int, int) { return true; } // the event has counted it by then, and knows whether it was in time
    void riderGateHit(int, int) {} // the mountain's slaloms, which aren't online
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
class cSkyBox;

// What the course's scripts may ask of the parts of the game that aren't copied yet, which there are none of here:
// the cutscenes (scripter/ssxscriptengine.h), the flat crowds (main/crowdman2d.h), the lightning (render/screentint.h)
// and the front end's messages (fe/messagecenter.h).
enum eSSXScriptCategory { keSSXScriptCategory_Num = 28 };
enum eNISList { keNISList_Main = 0, keNISList_AuxTransition = 1, keNISList_Num = 2 };
class cSSXScriptEngine {
public:
    void AddToNISListByScriptHashID(eNISList, unsigned int, int, int, int, int) {}
    void AddToNISListByScriptCategory(eNISList, eSSXScriptCategory, int, bool, int, int, int) {}
    int ReadyNISList(eNISList) { return 0; }
    int PlayNISList(eNISList, bool, bool) { return 0; }
    void AttachAnchorDataTable(int, const char*) {}
    void DetachAnchorDataTable(int) {}
    int mPlayingNISList = keNISList_Num;
};
inline cSSXScriptEngine sScriptEngine;
inline cSSXScriptEngine* const ScriptEngine = &sScriptEngine;
inline void addMessage(unsigned int, unsigned int) {}
inline bool canPostMessage(int, int) { return false; }

class FrustumIntersector;

class cGame {
public:
    cAI* getAI() { return AI; }
    cBXNash* getNash() { return Nash; }
    cSurfPropCache* getSurfPropCache() { return SurfProps; }
    cGameViewMan* getViewMan() { return ViewMan; }
    cTransitionMan* getTransitionMan(int) { return &Transition; }
    cReplay* getReplay() { return &Replay; }
    cPlaybackMan* getPlaybackMan() { return &Playback; }
    cSectionMan* getSectionMan() { return SectionMan; }
    cSkyBox* getSkyBox() { return SkyBox; }
    // ONLINE: the BE section (eBESectionID) of the world's section `worldSection`; on a course that isn't the game's own
    // world, the section it is played as (CourseSection).
    int sectionOfWorld(int worldSection);
    // main/gamerender.cpp: the frustum's models and patches (course_world.cpp draws the course as cGame::render does).
    void renderModels(const FrustumIntersector& frustum);
    void renderPatches(const FrustumIntersector& frustum);
    void renderFogVolumes(const FrustumIntersector& frustum);
    void renderLightHalos(const FrustumIntersector& frustum, int view);
    // ONLINE: the course from a camera (main/gamerender.cpp).
    void renderView(const t4Matrix& camMat, float view, float nearPlane, float farPlane);
    int CourseSection = 0;
    // ONLINE: what game.cpp does when a section comes or goes (the rails, particles and scripts of it).
    void sectionLoaded(unsigned int section);
    void sectionUnloading(unsigned int section);
    cWorld* getWorld() { return World; }
    int getCurrentState() const { return 4; }

    cAI* AI;
    cBXNash* Nash;
    cSurfPropCache* SurfProps;
    cGameViewMan* ViewMan; // 0 when nobody looks
    cCameraTriggerMan* CameraTriggers;
    cTransitionMan Transition;
    cReplay Replay;
    cPlaybackMan Playback;
    cSectionMan* SectionMan; // ONLINE: the copies' own (main/sectionman.h)
    cWorld* World;           // and the world they load (world/world.h)
    cSkyBox* SkyBox = 0;     // object/skybox.h
    void setState(int, int, bool) {} // the front end's states: a race online has none to go to
    // This machine's views (main/game.h): the cameras the course is drawn from.
    unsigned int getCurrentRenderViewNum() { return ViewMan ? ViewMan->m_uiCurrentView : 0; }
    cCamera* getGameView(unsigned int view) { return ViewMan->getView(static_cast<int>(view)); }
    unsigned int getNumGameView() { return ViewMan && ViewMan->View ? ViewMan->getNumView() : 0; }
    class cInstanceMan* InstanceMan = 0; // object/instancenode.h
    class cFlagManager* FlagManager = 0; // object/flagnode.h
    class cInstanceMan* getInstanceMan() const { return InstanceMan; }
    class cFlagManager* getFlagManager() { return FlagManager; }
    class cOcclusionMan* OcclusionMan = 0; // the courses' vis curtains (main/occlude.h)
    class cOcclusionMan* getOcclusionMan() { return OcclusionMan; }
    class cWorldLightMan* WorldLightMan = 0; // the lights on the course (visualfx/worldlightman.h)
    class cWorldLightMan* getWorldLightMan() { return WorldLightMan; }
    class cFogParticleMan* FogMan = 0;  // the fog volumes (visualfx/fogparticleman.h)
    class cLensFxMan* LensFxMan = 0;    // the light halos and lens flares (visualfx/lensfx.h)
    class cSnowFall* SnowFall = 0;      // the falling snow (visualfx/snowfall.h), a node in bucket 2
    cSnowFall* getSnowFall() { return SnowFall; }
};

// Who rides (cBECharacterInterface and cBEStatInterface keep it in the game).
struct tRiderBuild {
    int CharacterID;
    int Voice; // whose, by the same numbers: a rider's from another game can be one of these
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
        bool Adds = false;  // light on top
        bool Wraps = false; // the texture goes on past its ends, both ways
        bool OnGround = false; // lies on the snow, under whoever stands there
    };
    std::vector<tPuff> Puffs;
    std::vector<tEdge> Edges;
    std::vector<tRibbon> Ribbons;
};

// How the glow over an angry computer rider pulses, by its three counters (visualfx/angerfx.cpp): from the player's install.
struct tAngerPulses {
    float AA[41], BA[41], AB[31], BB[31], AC[24], BC[24];
    tAngerPulses()
    {
        for (float& v : AA) v = 1.0f;
        for (float& v : BA) v = 1.0f;
        for (float& v : AB) v = 1.0f;
        for (float& v : BB) v = 1.0f;
        for (float& v : AC) v = 1.0f;
        for (float& v : BC) v = 1.0f;
    }
};

// Somebody who stands in a menu (fe/ferider.cpp): what they wear that burns, smokes or sparks, and what comes of it.
class cFERider {
public:
    std::vector<tRiderBuild::tBolt> Bolts;
    tRiderEffects Effects;
};

class cSSXApp {
public:
    static constexpr int TimerHz = 60;
    static constexpr float TimerPeriod = 1.0f / 60.0f;
    cBE* getBE() { return cBE::getBE(); }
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
    std::vector<cRailModifier*> MovedRails; // ONLINE: those there are, for riders of other games (../course_life.cpp)
    struct tWind {
        bool Known;
        float Speed, Rotation;
    } Wind[PORT_MAX_RIDERS]; // ONLINE: on a course that isn't the game's world (onlineUpdateWind)
    tRiderEffects Effects[PORT_MAX_RIDERS];
    tAngerPulses AngerPulses;
    int Difficulty;
    tModifiers Modifiers; // ONLINE: the port's Cheats page, as what an event changes (cheats.h)
    std::function<void(const class cRider&, const t4Vector&)> OnStartOver; // ONLINE: somebody is about to be put back there (cRider::StartsOver)
    bool Knockdown = false; // ONLINE: the event is a knockdown, which this game never had: the rules are SSX (2000)'s
    bool NoContact = false; // ONLINE: riders go through each other and don't punch, as the event has it
    bool OwnCollectables = false; // ONLINE: each rider has their own things to take (cWScriptMan::howTaken)
    bool OnlyGives = false; // ONLINE: a script does nothing but what it gives its rider
    bool Mirrored = false; // ONLINE: the port's mirror_mode, as the event has it (the picture is turned round by the engine)
    float RenderDistance = 1.0f; // ONLINE: the port's port_render_distance(), from SSX Online's own settings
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
    bool LensWiped[cGameViewMan::kMostViews] = {};
    // ONLINE: the part of the mountain that each rider was last on (visualfx/renderstateman.cpp); -1 for none.
    int PaintedSection[PORT_MAX_RIDERS]; // set by Stage: a constructor here would leave all the rest of this unset
    // ONLINE: with one view, the rider it goes by while that isn't its own player (Stage::Followed), for the course's colours,
    // weather and music; -1 for its own. Nobody's ride may ask for it.
    int Followed = -1;
};
extern cSSXApp* SSXApp; // the race that is worked on

int AITick();
// The riders' own random numbers. They start the same each time: a ride has to go the same way for everybody.
unsigned int _AIrand();
float AIfrand(float lo, float hi);

// ONLINE: the course's things' own random numbers (in place of AIfrand there): the same for everybody, apart from the
// riders', and started again with each course (outside.cpp).
cRandom& worldRandom();
inline float worldFrand(float lo, float hi) { return lo + (hi - lo) * static_cast<float>(worldRandom().random() & 0x7FFFFF) / 8388608.0f; }
inline float worldRangernd(float value, float range) { return value + worldFrand(-1.0f, 1.0f) * range; }
inline float worldFrand(float range) { return worldFrand(0.0f, range); }
inline float worldFrandScaled(float range) { return worldFrand(0.0f, 1.0f) * range; }
inline unsigned int worldRand() { return worldRandom().random() >> 8; }

// ---- What the world's loading asks of the rest of the game (world/, main/sectionman)

// The app's clocks (bx/appman.h): ticks of the race, and of the timer.
class cAppMan {
public:
    static cAppMan* TheAppMan;
    static cAppMan* getAppMan() { return TheAppMan; }
    int getTick() const { return Tick; }
    int getTimerHz() const { return TimerHz; }
    float getTimerPeriod() const { return TimerPeriod; }
    int Tick = 0;
    int TimerTick = 0;
    int TimerHz = 60;
    float TimerPeriod = 1.0f / 60.0f;
};

// Files, over the install's DATA/WORLDS/BAM.BIG (../world_stream.cpp): "|name" names a member of it. What is loaded is
// in the world's arena (core/arena.h), as the game's 32-bit references into it need.
char* FILE_load(const char* name, int memFlags);
void* FILE_loadz(const char* name, int memFlags);
int STREAM_overhead(int, int, int);
int STREAM_create(int, int, int, void* buffer, int bufferSize);
void STREAM_destroy(int handle);
int STREAM_queuefile(int handle, const char* fileName, int offset, int id);
void STREAM_cancelrequest(int handle, int request);
unsigned char* STREAM_get(int handle);
void STREAM_release(int handle, void* chunk);
int STREAM_isendofstream(int handle);
int ASYNCFILE_load(const char* name, int memtype);
int ASYNCFILE_getstatus(int handle);
int ASYNCFILE_release(int handle, void** address, int* size);
int unpacksizez(const void* src);
// ONLINE: what the world reads in, in the game's arena (core/arena.h), and what FILE_load and ASYNCFILE_release give.
inline char* onlineNew(size_t size) { return static_cast<char*>(port::arena_alloc(size)); }
template <class T> inline void onlineDelete(T* p) { port::arena_free(const_cast<void*>(static_cast<const void*>(p))); }
inline int MEM_free(void* ptr) { port::arena_free(ptr); return 0; }
// ONLINE: what the world's loader (world/chunkresolve.cpp) has for the parts of the game that aren't copied yet: a
// resource of a kind (eBxStreamDataType) it has just read, or is about to free.
void onlineResolve(int type, tResourceID id, char* data);
void onlineUnresolve(int type, tResourceID id, char* data);
// ONLINE: in place of unpack, which trusts what it is given: how much was unpacked, or -1 for what isn't whole.
int onlineUnpack(const void* src, int srcSize, void* dst, int dstSize);

// The courses' avalanches (visualfx/avalanche.h): to be copied, with what the loader hands them.

// The sky's lighting (render/irradiance.h): to be copied with the drawing.
} // namespace ssx::online::ssx3::game

#endif // OUTSIDE_H
