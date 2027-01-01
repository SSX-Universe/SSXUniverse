// Copied from SSX Tricky's decomp (sound/crowdsys.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_CROWDSYS_H
#define TRICKY_SOUND_SOUND_CROWDSYS_H

#include "speechsys.h"

namespace ssx::online::tricky::sound {
class cCrowdSys;
class cSndPlayOpts;

// The strengths of the crowd's reaction (SSX 3's name). The count also stands for none. The others are descriptive
// names.
enum eCrowdIntensity {
    keCrowdIntensity_Low = 0,
    keCrowdIntensity_Medium = 1,
    keCrowdIntensity_High = 2,
    keCrowdIntensity_Num = 3
};

// The first is SSX 3's name, the others are descriptive.
enum {
    kCROWDSYS_MAXVARIATIONS_PER_CATEGORY = 5,
    MAX_CROWD_OBJECTS = 15,
    MAX_CROWD_AMBIENCES = 3
};

// tCrowdInstance::mState. Descriptive names.
enum tCrowdAnticipation {
    CROWD_ANTICIPATE_OFF,
    CROWD_ANTICIPATE_WAITING, // for the rider's trick to be worth it
    CROWD_ANTICIPATE_PLAYING
};

// A list of up to five loaded MIDI files, one of which is picked at random (SSX 3's tCrowdFileList). Size 0x18.
struct tCrowdFileList {
    tCrowdFileList();
    ~tCrowdFileList();
    bool Load(const char* name, int memFlags); // adds a file (SSX 3's name)
    char* GetRandom(); // one of the files, or 0 when there are none
    void Purge(); // frees the files

    int mNumEventData;
    char* mpData[kCROWDSYS_MAXVARIATIONS_PER_CATEGORY];
};

// The data for one intensity level (SSX 3's tCrowdLevelData, filled from CROWD.INF). Size 0x54, the stride
// into cCrowdSys::CrowdData.
struct tCrowdLevelData {
    tCrowdFileList mTrick;
    tCrowdFileList mFall;
    tCrowdFileList mAnticipate;
    float mAttack;
    float mDecay;
    float mMaxBend;
};

// One of an instance's three sounds at 0xE0 (SSX 3's names, for the same offsets). Size 0x30.
struct tCrowdEntry {
    int sampleID;   // the sound id it plays, -1 when free
    int handle;     // the bank monitor handle, -1 when stopped
    int numObjects; // how many slots use it
    t4Vector mPosition;
    int mIndex; // which of the instance's three entries this is
};

// One of an instance's fifteen sound slots (SSX 3's names). Size 0xC.
struct tCrowdSlot {
    const t4Vector* pCrowdObjectPos; // non-null while the slot is in use
    int mVolume;
    tCrowdEntry* pInfo;
};

// One crowd (SSX 3's tCrowdInstance; "CrowdInstances" is the allocation tag of the array). Size 0x190.
struct tCrowdInstance {
    tCrowdInstance();
    ~tCrowdInstance();
    // Descriptive name: Updates the sounds, level and pan of the crowd.
    void Update();
    // Descriptive name: Sets the volume of a crowd slot.
    void SetSlotVolume(int slot, int volume);
    // Descriptive name: Puts a crowd sound into a free slot and returns its index.
    int AddSound(cSndPlayOpts& opts, int sound);
    // Descriptive name: Stops a crowd slot and frees it.
    void StopSlot(int slot, float fadeTime);
    // Descriptive name: Stops every crowd slot.
    void StopAll(float fadeTime);
    // Descriptive name: Plays the crowd's cheer for a trick.
    void PlayTrick(int intensity);
    // Descriptive name: Plays the crowd's reaction to a fall.
    void PlayFall(int intensity);
    // Descriptive name: Marks that the crowd starts to anticipate a trick.
    void StartAnticipate();
    // Descriptive name: Ends the crowd's anticipation.
    void StopAnticipate();
    // Descriptive name: Stops the swell of the crowd sound.
    void StopSwell();
    // Descriptive name: Updates the pitch and volume of the crowd's swell.
    void UpdateSwell(cBankMonitorInstance* monitor, float delta);

    int mViewPort;
    t4Vector mPosition; // the crowd's position vector, given to the play options
    tCrowdSlot mCrowdObjectsInfo[MAX_CROWD_OBJECTS];
    int mNumCrowdObjects;
    int mBank;
    tCrowdEntry mCrowdAmbientInfo[MAX_CROWD_AMBIENCES];
    int mNumCrowdAmbience;
    int mHandle;
    int mVolume;
    float* mVolControl;
    int mState; // a tCrowdAnticipation
    int mAmbientCheerIntensity;
    float mSwellTime;
    int mLevel; // what it does: 1 to 3 cheers (intensity + 1), -1 to -3 reacts to a fall, 0 neither
};

// The crowd sound system, on the speech system (RTTI: cCrowdSys : cSpeechSys). Size 0x382C.
class cCrowdSys : public cSpeechSys {
public:
    cCrowdSys(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode);
    ~cCrowdSys();
    tCrowdLevelData* CROWD_GetData(int intensity) { return &CrowdData[intensity]; } // SSX 3's name
    // Overrides of slots 5 and 6 of cBankMonitor's vtable.
    virtual void BANKMONITOR_DestroyAll();
    virtual void BANKMONITOR_DestroyAll(tSndPlayCallback Callback) { cBankMonitor::BANKMONITOR_DestroyAll(Callback); }
    void CROWD_Update();
    void CROWD_Init(const char* configName, const char* level, int numInstances, int bank); // (SSX 3's name)
    void CROWD_ReadSection(FileParser& file); // (SSX 3's name)
    // Slot 15: the viewport's crowd level, pitch and volume (SSX 3's name).
    virtual int GetCrowdTrickLevel(int viewport, int* pitch, int* volume) = 0;
    // Descriptive name: Stops the crowds and frees their instances and data.
    void CROWD_Free();
    tCrowdInstance* CrowdOf(int view); // ONLINE
    void CROWD_SplitHandle(int handle, int* instance, int* slot);
    void CROWD_Stop(int handle, float fadeTime);
    // Descriptive name: Sets the volume of the crowd sound with this handle.
    void CROWD_SetVolume(int handle, int volume);
    // Descriptive name: Plays a crowd's cheer for a trick.
    void CROWD_PlayTrick(int intensity, int instance);
    // Descriptive name: Plays a crowd's reaction to a fall.
    void CROWD_PlayFall(int intensity, int instance);
    // Descriptive name: Starts a crowd's anticipation.
    void CROWD_StartAnticipate(int instance);
    // Descriptive name: Ends a crowd's anticipation.
    void CROWD_StopAnticipate(int instance);
    void CROWD_Open(); // opens a level of play options (SSX 3's name)
    int CROWD_Play(int sound);
    // Descriptive name: Stops every crowd.
    void CROWD_StopAll();
    // Descriptive name: Passes the monitor's update on to its crowd's swell.
    void UpdateSwellCallback(cBankMonitorInstance* monitor, float delta);
    // Descriptive name: Returns the level of a crowd.
    int GetInstanceIntensity(int instance);

    int mNumInstances;
    tCrowdInstance* mpCrowdInstances;
    tCrowdLevelData CrowdData[keCrowdIntensity_Num];
};

// The crowd system, set by its constructor.
extern cCrowdSys* gpCrowdSys;

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_CROWDSYS_H */
