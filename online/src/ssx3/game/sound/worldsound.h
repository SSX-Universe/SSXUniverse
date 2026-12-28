// The course's own sounds: places on it that sound while the camera is in them (sound/icepick/worldsound.h and
// worldtriggermanager.h). This file is ours, like soundworld.h: the records are the game's, as its course files have them;
// the octree the game finds them with is a plain list here (cWorldSound::Areas), as a course has a few hundred at most.
// The copies of the code are worldsound.cpp and worldtriggermanager.cpp.
#ifndef SOUND_WORLDSOUND_H
#define SOUND_WORLDSOUND_H

#include "outside.h"

#include <deque>
#include <vector>

namespace ssx::online::ssx3::game {

enum { kMostViews = cGameViewMan::kMostViews }; // ONLINE: as many as play at one window, where the game has two

// The volume types (PSP eAudioVolumeType).
enum eAudioVolumeType {
    kAUDIO_VOLUME_SPHERE = 0,
    kAUDIO_VOLUME_ELLIPSE = 1,
    kAUDIO_VOLUME_CONE = 2,
    kAUDIO_VOLUME_AMBIENT = 3,
};

// One audio volume record (PSP tAudioVolume); the records vary in size by type (sphere 0x1C, ellipse and cone 0x30,
// ambient 0x18).
struct tAudioVolume {
    /* 0x0 */ eAudioVolumeType m_eType;
    /* 0x4 */ int m_eTrigger;
};

struct tAudioVolumeSphere : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_fRadius;
    /* 0x18 */ float m_fDecayRate;
};

struct tAudioVolumeEllipse : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_f3radius[3];
    /* 0x20 */ float m_f3dir[3];
    /* 0x2C */ float m_fDecayRate;
};

struct tAudioVolumeCone : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_fRadius;
    /* 0x18 */ float m_f3dir[3];
    /* 0x24 */ float m_fDecayRate;
    /* 0x28 */ float m_fcoscone;
    /* 0x2C */ float m_fDropOff;
};

struct tAudioVolumeAmbient : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_fRadius;
};

static_assert(sizeof(tAudioVolumeSphere) == 0x1C && sizeof(tAudioVolumeEllipse) == 0x30 && sizeof(tAudioVolumeCone) == 0x30 &&
              sizeof(tAudioVolumeAmbient) == 0x18, "the course files' records");

// What tInstanceAudio points to: a header, NumUnknown00 words, then NumVolumes volume records.
struct tInstanceAudioData {
    /* 0x0 */ int NumUnknown00;
    /* 0x4 */ int NumVolumes;
    /* 0x8 */ char Unknown08[1];
};

// An object's sound places. ONLINE: in place of the octree node, where the object stands and what its places cover.
struct tInstanceAudio {
    int ObjectRef = 0;                   // the object's resource id, which tells the triggers apart
    t3Vector Origin;                     // where it stands (its transform's offset)
    tInstanceAudioData* Unknown10 = 0;   // in the course's audio file, which is checked before it gets here
    t3Vector Min, Max;                   // around all its places
};

// The places the camera may be in (names from the PSP build). ONLINE: any number.
class cAudioOverlapList {
public:
    void update(const t4Vector& position);
    int getnumoverlaps() const { return static_cast<int>(overlaps.size()); }
    tInstanceAudio* getoverlap(int index) { return overlaps[index]; }

    std::vector<tInstanceAudio*> overlaps;
    t4Vector lastposition = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
};

class cWorldSound {
public:
    void TriggerWorldAudio(const t4Vector& position, int view);
    void TriggerGridAudioNode(const t4Vector& position, int view, tInstanceAudio* audio);
    float CalculateVolume(float type, float distance);
    void CalcInstAudioBoundingBox(tInstanceAudio* audio, t3Vector& min, t3Vector& max);
    void CalcAudioVolumeBox(tAudioVolume* volume, t3Vector& min, t3Vector& max);

    cAudioOverlapList m_OverlapLists[kMostViews]; // one for each view
    std::vector<tInstanceAudio> Areas;   // ONLINE: the course's, with their bounds
    void GetAudioVolumeTriggers(tInstanceAudio* audio, int& trigger0, int& trigger1, int& trigger2, int& trigger3);
    // ONLINE: a thing's places, by its resource id; null for a thing that has none.
    tInstanceAudio* Find(int objectRef)
    {
        for (tInstanceAudio& a : Areas) {
            if (a.ObjectRef == objectRef) {
                return &a;
            }
        }
        return 0;
    }
};

// ---- sound/icepick/worldtriggermanager.h

enum eAudioTrigger {
    kAUDIO_TRIGGER_NONE = 0,
    kAUDIO_TRIGGER_PA_Trigger = 77,
};

enum eTriggerType {
    eTRIGGERTYPE_None = 0,
    eTRIGGERTYPE_Banked = 1,
    eTRIGGERTYPE_Random = 2,
    eTRIGGERTYPE_Swap = 3,
    eTRIGGERTYPE_Advanced = 4,
    eTRIGGERTYPE_Max = 5,
};

struct tTriggerType {
    const char* getSwapString() const { return reinterpret_cast<const char*>(this + 1); }

    /* 0x0 */ int m_TriggerType;
    /* 0x4 */ int m_HitObjectTrigger;
    /* 0x8 */ int m_SyncToAnimation;
    /* 0xC */ int m_DuckAmbientAudio;
};

struct tBankedTriggerType : public tTriggerType {
    /* 0x10 */ int Patch;
    /* 0x14 */ int Instance;
};

struct tRandomTriggerType : public tTriggerType {
    /* 0x10 */ int Patch;
    /* 0x14 */ int Instance[4];
    /* 0x24 */ int Weight[4];
    /* 0x34 */ int WeightRange;
};

struct tTriggerTypeFileHeader {
    /* 0x0 */ char m_cEndian;
    /* 0x1 */ char m_cPad[3];
    /* 0x4 */ float m_fVersion;
    /* 0x8 */ int m_iNumInstance;
};

struct tTriggerTypePointer {
    int m_TriggerType;
    tTriggerType* m_pTriggerTypeStruct;
};

enum eTriggerToPatchCheck {
    eTriggerToPatchCheck_General = 0,
    eTriggerToPatchCheck_Crowd = 1,
    eTriggerToPatchCheck_Swap = 2,
};

class cWorldTriggerInstance {
public:
    cWorldTriggerInstance();
    bool TriggerToPatch(int trigger, int& patch, int& instance, bool& flag, int index, eTriggerToPatchCheck check);
    bool InUse() const { return m_bInUse; }
    char* GetSwapString() { return m_iSwapString; }
    bool Touched() const { return m_bTouch; }
    void Update();
    int GetAudioTrigger() const { return m_eAudioTrigger; }
    int GetObjectRef() const { return m_iObjectRef; }
    int GetVolNum() const { return m_iVolNum; }
    bool CrowdTrigger(int trigger);
    void SetInUse(bool inUse) { m_bInUse = inUse; }
    void Touch(bool touch) { m_bTouch = touch; }
    void Reset();
    void Stop();
    bool SwapTriggerToString(int type, char* text);
    bool SameTriggerInstance(int objectRef, int volNum, int viewPort);

    bool m_bInUse;
    int m_iObjectRef;
    int m_iVolNum;
    int m_eAudioTrigger;
    float m_fVolume;
    bool m_bPositional;
    t4Vector m_vPosition;
    int m_iAudioHandle;
    bool m_bTouch;
    bool m_bCrowdTrigger;
    int m_iViewPort;
    char m_iSwapString[31];
    int m_iBankReference;
    int m_iPatchReference;
    float m_iLastAnimFrame;
    bool m_bLastAnimFrameDecrease;
};

struct cSoundRider;

class cWorldTriggerManager {
public:
    bool TriggerToPatch(int trigger, int& patch, int& instance, bool& flag, int index, eTriggerToPatchCheck check);
    cWorldTriggerManager();
    ~cWorldTriggerManager();
    // ONLINE: from the install's data/config/watrig.adl, which the sounds read and check.
    bool LoadTriggerInfo(char* file);
    bool AdvancedTriggerToPatch(int trigger, int& patch, int& instance, bool& flag, int viewPort);
    cWorldTriggerInstance* GetFreeInstance();
    cWorldTriggerInstance* GetTriggerInstance(int objectRef, int volNum, int viewPort);
    bool PlayingTriggerInstance(int objectRef, int volNum, cWorldTriggerInstance* skip);
    void HandleTrigger(int objectRef, int volNum, int viewPort, int audioTrigger, float volume, bool positional,
                       t3Vector position);
    bool AfterCollisionTrigger(int trigger);
    int HandleCollision(int instance, int sound, const cSoundRider* rider, int vol);
    bool HasAfterCollisionTrigger(int objectRef);
    bool ObjectHit(int objectRef);
    void AddHitObject(int objectRef);
    void Reset();
    void Update();
    void StopAllTriggers();
    void TouchAllUsed();
    void ResetStates();
    void UnloadTriggerInfo();
    void StopTrigger(int audioTrigger);
    bool SwapTrigger(int trigger);
    bool DuckAmbientAudioTrigger(int trigger);
    bool AdvancedTriggerToString(int type, char* text);
    bool SyncToAnimationTrigger(int type);
    bool SwapTriggerToString(int type, char* text);
    int SwapTriggerPlaying(int trigger);
    bool ObjectRefFirstFrame(int objectRef, cWorldTriggerInstance* instance);

    std::deque<cWorldTriggerInstance> m_aWorldTriggerInstances; // ONLINE: as many as it takes (the game has 40)
    std::vector<int> mHitObjects;                               // ONLINE: as many as it takes (the game has 200)
    int mLastHitObject;
    int mLastHitObjectChecked;
    bool mLastHitObjectResult;
    bool mMonitorTriggers;
    char* m_pcTriggerInfoFile;
    tTriggerTypePointer* m_aTriggerInfo;
    int m_iNumTriggers;
};

extern cWorldTriggerManager* gWorldTriggerManager; // the one of the race that is heard

} // namespace ssx::online::ssx3::game

#endif /* SOUND_WORLDSOUND_H */
