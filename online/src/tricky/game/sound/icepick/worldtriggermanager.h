// Copied from SSX Tricky's decomp (sound/icepick/worldtriggermanager.h): changed only to run in SSX Online (// ONLINE:).
#ifndef SOUND_ICEPICK_WORLDTRIGGERMANAGER_H
#define SOUND_ICEPICK_WORLDTRIGGERMANAGER_H

#include "common.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {

// Descriptive names: the sounds a track's objects can trigger. Those with a sound bank of their own have its name. The
// others play a patch of the track's bank and are named after the objects that have them in the course files (.map and
// .adl). A number is left out when no object has it or its objects don't show what it is.
enum tAudioTrigger {
    AUDIO_TRIGGER_WOOD_POLE = 4,
    AUDIO_TRIGGER_DIRECTION_SIGN = 5,
    AUDIO_TRIGGER_ROCK = 6,
    AUDIO_TRIGGER_TREE_LEAVES = 7,
    AUDIO_TRIGGER_BUILDING = 8,
    AUDIO_TRIGGER_PINBALL_BUMPER = 10,
    AUDIO_TRIGGER_CAR = 11,
    AUDIO_TRIGGER_TREE_BRANCHES = 12,
    AUDIO_TRIGGER_SNOW_GHOST = 13,
    AUDIO_TRIGGER_CAR_AFTER_HIT = 16,
    AUDIO_TRIGGER_FENCE = 18,
    AUDIO_TRIGGER_CONVEYOR = 20,
    AUDIO_TRIGGER_LIGHT = 23,
    AUDIO_TRIGGER_BALLOON_ANIMAL = 26,
    AUDIO_TRIGGER_HYDRANT_AFTER_HIT = 28,
    AUDIO_TRIGGER_FLAG = 30,
    AUDIO_TRIGGER_METAL_RAIL = 31,
    AUDIO_TRIGGER_PINBALL_FLIPPER = 33,
    AUDIO_TRIGGER_BREAKING_WALL = 34,
    AUDIO_TRIGGER_ICICLE = 36,
    AUDIO_TRIGGER_ICE_ROCK = 37,
    AUDIO_TRIGGER_IRIS_BUTTON = 38,
    AUDIO_TRIGGER_CRASH_BAG = 39,
    AUDIO_TRIGGER_GREEN_SIGN = 40,
    AUDIO_TRIGGER_CONVEYOR_BOOST = 43,
    AUDIO_TRIGGER_PENGUIN_HIT = 52,
    AUDIO_TRIGGER_GLASS_WALL = 56,
    AUDIO_TRIGGER_POLICE_CAR_AFTER_HIT = 57,
    AUDIO_TRIGGER_PYLON = 58,
    AUDIO_TRIGGER_BLUE_ICE_ROCK = 62,
    AUDIO_TRIGGER_GLASS_PANE = 63,
    AUDIO_TRIGGER_SPEAKER = 64,
    AUDIO_TRIGGER_SPINNER = 65,
    AUDIO_TRIGGER_WATER = 66,
    AUDIO_TRIGGER_TREE_TRUNK = 72,
    AUDIO_TRIGGER_TREE_BACKDROP = 74,
    AUDIO_TRIGGER_WOOD_PLANKS = 78,
    AUDIO_TRIGGER_DYNKICKER1 = 79,
    AUDIO_TRIGGER_DYNKICKER2,
    AUDIO_TRIGGER_GO_GO1,
    AUDIO_TRIGGER_GO_GO2,
    AUDIO_TRIGGER_GRAVELPIT,
    AUDIO_TRIGGER_HELICOPTER2,
    AUDIO_TRIGGER_MEGAPLEXFAN,
    AUDIO_TRIGGER_MOVINGRAMP,
    AUDIO_TRIGGER_OCTOCAR1,
    AUDIO_TRIGGER_RIVER,
    AUDIO_TRIGGER_RIVER_SMALL,
    AUDIO_TRIGGER_SNOWMACHINE,
    AUDIO_TRIGGER_SNOWMACHINEMIST,
    AUDIO_TRIGGER_SNOWCAT,
    AUDIO_TRIGGER_STEAM1,
    AUDIO_TRIGGER_STEAM2,
    AUDIO_TRIGGER_TRAFFIC_A,
    AUDIO_TRIGGER_TRUCKIDLE,
    AUDIO_TRIGGER_CROWD_0,
    AUDIO_TRIGGER_CROWD_1,
    AUDIO_TRIGGER_CROWD_2,
    AUDIO_TRIGGER_CHANT = 102,
    AUDIO_TRIGGER_BIRDS1,
    AUDIO_TRIGGER_COWBELL,
    AUDIO_TRIGGER_COWBELLS_WOO,
    AUDIO_TRIGGER_DOG1,
    AUDIO_TRIGGER_TUNNEL1,
    AUDIO_TRIGGER_WOO1,
    AUDIO_TRIGGER_WOO2,
    AUDIO_TRIGGER_BIRD_CROWS,
    AUDIO_TRIGGER_BIRD_EAGLE,
    AUDIO_TRIGGER_BIRD_FLAP,
    AUDIO_TRIGGER_BIRD_OWL,
    AUDIO_TRIGGER_BIRD_WOODPECKER,
    AUDIO_TRIGGER_COYOTE,
    AUDIO_TRIGGER_WIND1,
    AUDIO_TRIGGER_WIND2,
    AUDIO_TRIGGER_WOLF,
    AUDIO_TRIGGER_PLANE_FAR,
    AUDIO_TRIGGER_BIRDS_SUMMER,
    AUDIO_TRIGGER_BIRDS_VULTURE,
    AUDIO_TRIGGER_BIRDS_TROPICAL,
    AUDIO_TRIGGER_BOAT,
    AUDIO_TRIGGER_TV1,
    AUDIO_TRIGGER_TV2,
    AUDIO_TRIGGER_TV3,
    AUDIO_TRIGGER_TV4,
    AUDIO_TRIGGER_DOG2,
    AUDIO_TRIGGER_PARKADE,
    AUDIO_TRIGGER_MINE_SHAFT,
    AUDIO_TRIGGER_RATTLE_SNAKE,
    AUDIO_TRIGGER_SEAGULLS1,
    AUDIO_TRIGGER_SEAGULLS2,
    AUDIO_TRIGGER_TRAFFIC_B,
    AUDIO_TRIGGER_PENGUINS,
    AUDIO_TRIGGER_BIRDS_NIGHTINGALE,
    AUDIO_TRIGGER_DOG3,
    AUDIO_TRIGGER_BIRDS_HAWK,
    AUDIO_TRIGGER_BIRDS_LARK,
    AUDIO_TRIGGER_BIRDS_PIGEON,
    AUDIO_TRIGGER_BIRDS_FALCON,
    AUDIO_TRIGGER_BIRDS_WOODPECKER2,
    AUDIO_TRIGGER_BIRDS_SPARROW,
    AUDIO_TRIGGER_BIRD_CROWS2,
    AUDIO_TRIGGER_BIRD_CROWS3,
    AUDIO_TRIGGER_BIRD_EAGLE2,
    AUDIO_TRIGGER_BIRD_EAGLE3,
    AUDIO_TRIGGER_CHUTE_RING = 149,
    AUDIO_TRIGGER_EXHAUST_FAN = 151,
    AUDIO_TRIGGER_GARBAGE_CAN = 152,
    AUDIO_TRIGGER_NEWS_BOX = 153,
    AUDIO_TRIGGER_SHOP_SIGN = 154,
    AUDIO_TRIGGER_DUMPSTER = 155,
    AUDIO_TRIGGER_AIR_VENT = 158,
    AUDIO_TRIGGER_SKY_TRAIN_OUTDOORS = 159,
    AUDIO_TRIGGER_SKY_TRAIN_STATION,
    AUDIO_TRIGGER_MALL,
    AUDIO_TRIGGER_SEWER,
    AUDIO_TRIGGER_OFFICE,
    AUDIO_TRIGGER_PORT,
    AUDIO_TRIGGER_ALLEYWAY_1,
    AUDIO_TRIGGER_ALLEYWAY_2,
    AUDIO_TRIGGER_ALLEYWAY_3,
    AUDIO_TRIGGER_ALLEYWAY_4,
    AUDIO_TRIGGER_ALLEYWAY_5,
    AUDIO_TRIGGER_ALLEYWAY_6,
    AUDIO_TRIGGER_ALLEYWAY_7,
    AUDIO_TRIGGER_ALLEYWAY_8,
    AUDIO_TRIGGER_ELECTRIC_ROOF,
    AUDIO_TRIGGER_ELECTRIC_ROOF2,
    AUDIO_TRIGGER_MAGNETIC_TURBO_DONUT,
    AUDIO_TRIGGER_SUPER_CONDUCTING_COLLIDER,
    AUDIO_TRIGGER_COP_CAR,
    AUDIO_TRIGGER_WATERFALL,
    AUDIO_TRIGGER_BUMPER_BUTTON = 179,
    AUDIO_TRIGGER_FLIPPER_BUTTON = 180,
    AUDIO_TRIGGER_ENTRANCE_OR_FAN_BUTTON = 181,
    AUDIO_TRIGGER_CONSTRUCTION1 = 183,
    AUDIO_TRIGGER_CONSTRUCTION2,
    AUDIO_TRIGGER_UFO
};

// Descriptive names.
enum {
    NUM_WORLD_TRIGGERS = 40,
    MAX_CHANT_BANKS = 20,
    MAX_HIT_OBJECTS = 200,
    GENERAL_CHANTS = 12 // in ChantBank, after the riders
};

// One world sound trigger: a sound a track object plays while the camera is near it. Size 0x50 (SSX 3's is 0x70:
// Tricky's has no swap string, only the handle of the bank a swap trigger loads). SSX 3's cWorldTriggerInstance;
// the names are its PSP names.
class cWorldTriggerInstance {
public:
    cWorldTriggerInstance();
    ~cWorldTriggerInstance();
    bool SameTriggerInstance(int ObjectRef, int VolNum, int ViewPort);
    void Update();
    void Stop();
    int TriggerToPatch(int trigger, int& bank, int& patch, int viewport);
    bool CrowdTrigger(int trigger);
    // Descriptive name: finds the bank a swap trigger plays, by its file's name.
    bool FindSwapBank(int trigger, int& swapBank);
    void Reset();
    bool InUse() const { return m_bInUse; }
    void SetInUse(bool inUse) { m_bInUse = inUse; }
    bool Touched() const { return m_bTouch; }
    void Touch(bool touched) { m_bTouch = touched; }
    int GetAudioTrigger() const { return m_eAudioTrigger; }

    /* 0x00 */ bool m_bInUse;
    /* 0x04 */ int m_iObjectRef;
    /* 0x08 */ int m_iVolNum;
    /* 0x0C */ int m_eAudioTrigger;
    /* 0x10 */ float m_fVolume;
    /* 0x14 */ bool m_bPositional;
    /* 0x20 */ t4Vector m_vPosition;
    /* 0x30 */ int m_iAudioHandle;
    /* 0x34 */ bool m_bTouch;
    /* 0x38 */ bool m_bCrowdTrigger;
    /* 0x3C */ int m_iViewPort;
    /* 0x40 */ int m_iSwapBank; // handle of the bank a swap trigger loads, -1 for none
};

// Tracks which world sound triggers the camera is in. Size 0x4448 (SSX 3's is 0x344: Tricky's has a table of 0x4108
// bytes of trigger data it reads in place, where SSX 3 loads a settings file).
class cWorldTriggerManager {
public:
    cWorldTriggerManager();
    ~cWorldTriggerManager();
    cWorldTriggerInstance* GetFreeInstance();
    cWorldTriggerInstance* GetTriggerInstance(int ObjectRef, int VolNum, int ViewPort);
    // ONLINE: the name of the bank file a swap trigger plays; 0 for the chant, whose is picked each time, and for others.
    static const char* SwapBankPath(int trigger, bool firstTrafficLoop);
    // SSX 3's HandleTrigger takes the same arguments.
    void HandleTrigger(int ObjectRef, int VolNum, int ViewPort, int AudioTrigger, float Volume, bool Positional,
                       t3Vector Position);
    void Update();
    void StopAllTriggers();
    void StopTrigger(int audioTrigger);
    // Plays a collision sound for an instance; returns its handle, or -1 (SSX 3's name).
    int HandleCollision(int Inst, int AudioTrigger, const t4Vector* Rider, int Vol);
    // Gives the bank (SOUND_BANK_SWAP for a swap trigger) and patch a trigger plays; viewport is not used.
    bool TriggerToPatch(int trigger, int& bank, int& patch, int viewport);
    // Whether a swap bank is loaded for another trigger (SSX 3's returns how many).
    bool SwapTriggerPlaying(int OtherThan);
    bool PlayingTriggerInstance(int ObjectRef, int VolNum, cWorldTriggerInstance* Inst);
    bool HasAfterCollisionTrigger(int pInst);
    int AfterCollisionTrigger(int trigger);
    bool ObjectHit(int Inst);
    void AddHitObject(int Inst);
    void Reset();
    void ResetStates();
    bool SwapTrigger(int trigger);
    // Descriptive name: whether a trigger is the crowd's chant.
    bool ChantTrigger(int trigger);
    // Turns trigger monitoring on or off; turning it on can be delayed (SSX 3's name).
    void MonitorTriggers(bool monitor, bool delayed);
    // Descriptive name: reads the chant bank list file at path.
    void LoadChantBanks(const char* text, int size); // ONLINE: from its text

    /* 0x0000 */ cWorldTriggerInstance m_aWorldTriggerInstances[NUM_WORLD_TRIGGERS]; // ONLINE: its own
    // The file names of the chant banks of 13 characters, 20 each, in the order of the file's sections: Eddie, Kaori,
    // Luther, Mac, Moby, Zoe, JP, Elise, Psymon, Seeiah, Brodi, Marisol, general.
    /* 0x0004 */ char ChantBank[13][MAX_CHANT_BANKS][0x40] = {};
    /* 0x4104 */ int NumCharChantBanks = 0; // the file's CHARCHANTBANKS
    /* 0x4108 */ int NumGenChantBanks = 0; // the file's GENCHANTBANKS
    /* 0x410C */ int mHitObjects[MAX_HIT_OBJECTS];
    /* 0x442C */ int mNumHitObjects;
    /* 0x4430 */ int mLastHitObject;
    /* 0x4434 */ int mLastHitObjectChecked;
    /* 0x4438 */ bool mLastHitObjectResult;
    /* 0x443C */ bool mMonitorTriggers;
    /* 0x4440 */ int FirstTrafficLoopA; // descriptive name: traffic A plays the first of the two loops
    /* 0x4444 */ int FirstTrafficLoopB; // the same for traffic B
};

} // namespace ssx::online::tricky::game

#endif /* SOUND_ICEPICK_WORLDTRIGGERMANAGER_H */
