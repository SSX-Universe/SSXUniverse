// Copied from SSX Tricky's decomp (sound/crowdsys.h): changed only to run in SSX Online (// ONLINE:). The crowd's murmur
// only: what it makes of tricks and falls is for the game that is played.
#ifndef SOUND_CROWDSYS_H
#define SOUND_CROWDSYS_H

#include "common.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {

class cBXAudio;

enum {
    MAX_CROWD_OBJECTS = 15,
    MAX_CROWD_AMBIENCES = 3
};

// One of an instance's three sounds at 0xE0 (SSX 3's names, for the same offsets). Size 0x30.
struct tCrowdEntry {
    /* 0x00 */ int sampleID;   // the sound id it plays, -1 when free
    /* 0x04 */ int handle;     // the bank monitor handle, -1 when stopped
    /* 0x08 */ int numObjects; // how many slots use it
    /* 0x10 */ t4Vector mPosition;
    /* 0x20 */ int mIndex; // which of the instance's three entries this is
};

// One of an instance's fifteen sound slots (SSX 3's names). Size 0xC.
struct tCrowdSlot {
    /* 0x0 */ const t4Vector* pCrowdObjectPos; // non-null while the slot is in use
    /* 0x4 */ int mVolume;
    /* 0x8 */ tCrowdEntry* pInfo;
};

// One crowd (SSX 3's tCrowdInstance; "CrowdInstances" is the allocation tag of the array). Size 0x190.
struct tCrowdInstance {
    tCrowdInstance();
    // Descriptive name: Updates the sounds, level and pan of the crowd.
    void Update();
    // Descriptive name: Sets the volume of a crowd slot.
    void SetSlotVolume(int slot, int volume);
    // Descriptive name: Puts a crowd sound into a free slot and returns its index.
    int AddSound(cBXAudio& opts, int sound);
    // Descriptive name: Stops a crowd slot and frees it.
    void StopSlot(int slot, float fadeTime);
    // Descriptive name: Stops every crowd slot.
    void StopAll(float fadeTime);

    /* 0x000 */ int mViewPort;
    /* 0x010 */ t4Vector mPosition; // the crowd's position vector, given to the play options
    /* 0x020 */ tCrowdSlot mCrowdObjectsInfo[MAX_CROWD_OBJECTS];
    /* 0x0D4 */ int mNumCrowdObjects;
    /* 0x0D8 */ int mBank;
    /* 0x0E0 */ tCrowdEntry mCrowdAmbientInfo[MAX_CROWD_AMBIENCES];
    /* 0x170 */ int mNumCrowdAmbience;
    /* 0x178 */ int mVolume;
};

} // namespace ssx::online::tricky::game

#endif /* SOUND_CROWDSYS_H */
