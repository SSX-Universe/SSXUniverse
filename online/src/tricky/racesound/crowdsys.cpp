// Copied from SSX Tricky's decomp (sound/crowdsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "controller.h"

namespace ssx::online::tricky::sound {
tCrowdFileList::tCrowdFileList()
{
    mNumEventData = 0;
    for (int i = kCROWDSYS_MAXVARIATIONS_PER_CATEGORY - 1; i >= 0; i--) {
        mpData[i] = 0;
    }
}

tCrowdFileList::~tCrowdFileList()
{
    Purge();
}

bool tCrowdFileList::Load(const char* name, int memFlags)
{
    if (mNumEventData < kCROWDSYS_MAXVARIATIONS_PER_CATEGORY) {
        char* midiData = static_cast<char*>(FILE_loadz(name, memFlags));
        mpData[mNumEventData] = midiData;
        if (midiData) {
            mNumEventData++;
            return true;
        }
    }
    return false;
}

char* tCrowdFileList::GetRandom()
{
    if (mNumEventData == 0) {
        return 0;
    }
    return mpData[BXrand() % mNumEventData];
}

void tCrowdFileList::Purge()
{
    for (int i = 0; i < mNumEventData; i++) {
        REAL__MEM_free(mpData[i]);
        mpData[i] = 0;
    }
    mNumEventData = 0;
}

tCrowdInstance::tCrowdInstance()
    : mViewPort(-1), mPosition(0.0f, 0.0f, 0.0f, 0.0f), mNumCrowdObjects(0), mBank(-1)
{
    mHandle = -1;
    mNumCrowdAmbience = 0;
    mVolume = 0;
    mVolControl = 0;
    mState = CROWD_ANTICIPATE_OFF;
    mSwellTime = 0.0f;
    mLevel = 0;
    mAmbientCheerIntensity = keCrowdIntensity_Num;
    for (int i = 0; i < MAX_CROWD_OBJECTS; i++) {
        mCrowdObjectsInfo[i].pCrowdObjectPos = 0;
        mCrowdObjectsInfo[i].mVolume = 0;
        mCrowdObjectsInfo[i].pInfo = 0;
    }
    for (int j = 0; j < MAX_CROWD_AMBIENCES; j++) {
        mCrowdAmbientInfo[j].mIndex = j;
        mCrowdAmbientInfo[j].sampleID = -1;
        mCrowdAmbientInfo[j].handle = -1;
        mCrowdAmbientInfo[j].numObjects = 0;
    }
}

tCrowdInstance::~tCrowdInstance()
{
    StopSwell();
    StopAll(0.0f);
}

// Finds the crowd's mean position and volume from its slots, keeps its sounds going there, and runs its cheer.
void tCrowdInstance::Update()
{
    if (mNumCrowdObjects == 0) {
        return;
    }
    int next = 0;
    int rest = 0;
    t4Vector mean(0.0f, 0.0f, 0.0f, 0.0f);
    t4Vector entryPos[MAX_CROWD_AMBIENCES];
    int entryMax[MAX_CROWD_AMBIENCES];
    int entrySum[MAX_CROWD_AMBIENCES];
    int i;
    for (i = 0; i < MAX_CROWD_AMBIENCES; i++) {
        entryPos[i].x() = 0.0f;
        entryPos[i].y() = 0.0f;
        entryPos[i].z() = 0.0f;
        entryPos[i].w() = 0.0f;
        entryMax[i] = 0;
        entrySum[i] = 0;
    }
    tCrowdSlot* slot;
    tCrowdEntry* entry;
    // The place and the volume of the whole crowd, and of each ambience, start at the first object. Every other one
    // pulls the place towards itself by its volume; the loudest counts in full and the others by a quarter.
    do {
        slot = &mCrowdObjectsInfo[next];
        entry = slot->pInfo;
        next++;
        if (slot->pCrowdObjectPos != 0) {
            break;
        }
    } while (next < MAX_CROWD_OBJECTS);
    mean = *slot->pCrowdObjectPos;
    int loudest = slot->mVolume;
    entryPos[entry->mIndex] = mean;
    entryMax[entry->mIndex] = slot->mVolume;
    for (i = 1; i < mNumCrowdObjects; i++) {
        do {
            slot = &mCrowdObjectsInfo[next];
            entry = slot->pInfo;
            next++;
            if (slot->pCrowdObjectPos != 0) {
                break;
            }
        } while (next < MAX_CROWD_OBJECTS);
        float weight = static_cast<float>(slot->mVolume) / static_cast<float>(loudest + slot->mVolume);
        mean.x() += (slot->pCrowdObjectPos->x() - mean.x()) * weight;
        mean.y() += (slot->pCrowdObjectPos->y() - mean.y()) * weight;
        mean.z() += (slot->pCrowdObjectPos->z() - mean.z()) * weight;
        if (loudest < slot->mVolume) {
            rest += loudest >> 2;
            loudest = slot->mVolume;
        } else {
            rest += slot->mVolume >> 2;
        }
        if (mNumCrowdAmbience >= 2) {
            weight = static_cast<float>(slot->mVolume) / static_cast<float>(entryMax[entry->mIndex] + slot->mVolume);
            entryPos[entry->mIndex].x() += (slot->pCrowdObjectPos->x() - entryPos[entry->mIndex].x()) * weight;
            entryPos[entry->mIndex].y() += (slot->pCrowdObjectPos->y() - entryPos[entry->mIndex].y()) * weight;
            entryPos[entry->mIndex].z() += (slot->pCrowdObjectPos->z() - entryPos[entry->mIndex].z()) * weight;
            if (entryMax[entry->mIndex] < slot->mVolume) {
                entrySum[entry->mIndex] += entryMax[entry->mIndex] >> 2;
                entryMax[entry->mIndex] = slot->mVolume;
            } else {
                entrySum[entry->mIndex] += slot->mVolume >> 2;
            }
        }
    }
    loudest += rest;
    // The ambience sounds: started if they aren't playing, else only moved and set to the volume.
    if (mNumCrowdAmbience == 1) {
        if (entry->handle >= 0) {
            entry->mPosition = mean;
            cBankMonitorInstance* voice = gpCrowdSys->BANKMONITOR_GetHandle(entry->handle, MONITOR_BANK);
            if (voice == 0) {
                gpCrowdSys->SFX_Begin(mBank, entry->sampleID);
                gpCrowdSys->OPTS_Position(&entry->mPosition);
                gpCrowdSys->OPTS_Vol(loudest);
                gpCrowdSys->OPTS_VolControl(mVolControl);
                gpCrowdSys->OPTS_ExternalVol(true);
                gpCrowdSys->OPTS_Callback(static_cast<tSndPlayCallback>(&cCrowdSys::UpdateSwellCallback));
                gpCrowdSys->OPTS_Ptr(this);
                gpCrowdSys->OPTS_CloseOnEnd(false);
                gpCrowdSys->OPTS_Viewport(mViewPort);
                entry->handle = gpCrowdSys->SFX_End();
            } else {
                voice->UpdateVol(loudest);
            }
        }
    } else {
        for (i = 0; i < MAX_CROWD_AMBIENCES; i++) {
            entry = &mCrowdAmbientInfo[i];
            if (entry->numObjects != 0 && entry->handle >= 0) {
                entry->mPosition = entryPos[entry->mIndex];
                cBankMonitorInstance* voice = gpCrowdSys->BANKMONITOR_GetHandle(entry->handle, MONITOR_BANK);
                if (voice == 0) {
                    gpCrowdSys->SFX_Begin(mBank, entry->sampleID);
                    gpCrowdSys->OPTS_Position(&entry->mPosition);
                    gpCrowdSys->OPTS_Vol(entryMax[entry->mIndex] + entrySum[entry->mIndex]);
                    gpCrowdSys->OPTS_VolControl(mVolControl);
                    gpCrowdSys->OPTS_ExternalVol(true);
                    gpCrowdSys->OPTS_Viewport(mViewPort);
                    gpCrowdSys->OPTS_Callback(static_cast<tSndPlayCallback>(&cCrowdSys::UpdateSwellCallback));
                    gpCrowdSys->OPTS_Ptr(this);
                    gpCrowdSys->OPTS_CloseOnEnd(false);
                    entry->handle = gpCrowdSys->SFX_End();
                } else {
                    voice->UpdateVol(entryMax[entry->mIndex] + entrySum[entry->mIndex]);
                }
            }
        }
    }
    // The cheer: starts when the rider is about to land a trick, and then gets the crowd's volume.
    int pitch = SOUND_PITCH_NORMAL;
    int volume = 0x1000; // 1.0
    if (mState != CROWD_ANTICIPATE_OFF) {
        int level = gpCrowdSys->GetCrowdTrickLevel(mViewPort, &pitch, &volume);
        if (level == keCrowdIntensity_Medium || level == keCrowdIntensity_High) {
            mLevel = level;
        }
        if (mState == CROWD_ANTICIPATE_WAITING && level != keCrowdIntensity_Num) {
            StopSwell();
            char* midiData = gpCrowdSys->CrowdData[level].mAnticipate.GetRandom();
            if (midiData) {
                gpCrowdSys->MIDI_Open(mBank, midiData);
                gpCrowdSys->OPTS_Position(&mPosition);
                gpCrowdSys->OPTS_Vol(loudest * volume >> 12);
                gpCrowdSys->OPTS_VolControl(mVolControl);
                gpCrowdSys->OPTS_ExternalVol(true);
                gpCrowdSys->OPTS_Viewport(mViewPort);
                mHandle = gpCrowdSys->MIDI_Play();
                if (mHandle >= 0) {
                    mState = CROWD_ANTICIPATE_PLAYING;
                }
            }
        }
    }
    if (mHandle >= 0) {
        cBankMonitorInstance* voice = gpCrowdSys->BANKMONITOR_GetHandle(mHandle, MONITOR_MIDI);
        if (voice == 0) {
            StopSwell();
            mLevel = 0;
        } else {
            int cheerVolume = loudest;
            if (mState == CROWD_ANTICIPATE_PLAYING) {
                voice->PitchUpdate(pitch);
                cheerVolume = loudest * volume >> 12;
            }
            voice->UpdateVol(cheerVolume);
        }
    }
    mVolume = loudest;
    mPosition = mean;
}

void tCrowdInstance::SetSlotVolume(int slot, int volume)
{
    if (slot >= 0 && mCrowdObjectsInfo[slot].pCrowdObjectPos) {
        mCrowdObjectsInfo[slot].mVolume = volume;
    }
}

// Adds a sound at the play options' position; returns its slot, or -1.
int tCrowdInstance::AddSound(cSndPlayOpts& opts, int sound)
{
    int index;
    if (mNumCrowdObjects >= MAX_CROWD_OBJECTS || !opts.mPosition[opts.mInst]) {
        return -1;
    }
    tCrowdSlot* slot = 0;
    int i;
    for (i = 0; i < MAX_CROWD_OBJECTS; i++) {
        if (!slot && !mCrowdObjectsInfo[i].pCrowdObjectPos) {
            slot = &mCrowdObjectsInfo[i];
            index = i;
        }
    }
    mNumCrowdObjects++;
    slot->pCrowdObjectPos = static_cast<const t4Vector*>(opts.mPosition[opts.mInst]);
    slot->mVolume = opts.mBaseVol[opts.mInst];
    for (i = 0; i < MAX_CROWD_AMBIENCES; i++) {
        if (mCrowdAmbientInfo[i].sampleID == sound) {
            slot->pInfo = &mCrowdAmbientInfo[i];
            mCrowdAmbientInfo[i].numObjects++;
            break;
        }
    }
    if (mNumCrowdObjects == 1) {
        mViewPort = opts.OPTS_GetViewport();
        mVolControl = opts.mVolControl[opts.mInst];
        mPosition = *slot->pCrowdObjectPos;
    }
    if (!slot->pInfo) {
        i = 0;
        do {
            if (mCrowdAmbientInfo[i].numObjects == 0) {
                mCrowdAmbientInfo[i].sampleID = sound;
                mCrowdAmbientInfo[i].numObjects = 1;
                slot->pInfo = &mCrowdAmbientInfo[i];
                mNumCrowdAmbience++;
                break;
            }
            i++;
        } while (i < MAX_CROWD_AMBIENCES);
        slot->pInfo->mPosition = *slot->pCrowdObjectPos;
        gpCrowdSys->SFX_Begin(mBank, sound);
        gpCrowdSys->OPTS_Position(&slot->pInfo->mPosition);
        gpCrowdSys->OPTS_Vol(slot->mVolume);
        gpCrowdSys->OPTS_VolControl(mVolControl);
        gpCrowdSys->OPTS_ExternalVol(true);
        gpCrowdSys->OPTS_Viewport(mViewPort);
        gpCrowdSys->OPTS_Callback(static_cast<tSndPlayCallback>(&cCrowdSys::UpdateSwellCallback));
        gpCrowdSys->OPTS_Ptr(this);
        gpCrowdSys->OPTS_CloseOnEnd(false);
        slot->pInfo->handle = gpCrowdSys->SFX_End();
    }
    return index;
}

void tCrowdInstance::StopSlot(int slot, float fadeTime)
{
    if (slot >= 0 && mCrowdObjectsInfo[slot].pCrowdObjectPos) {
        tCrowdEntry* pInfo = mCrowdObjectsInfo[slot].pInfo;
        mCrowdObjectsInfo[slot].pCrowdObjectPos = 0;
        mNumCrowdObjects--;
        mCrowdObjectsInfo[slot].pInfo = 0;
        pInfo->numObjects--;
        if (pInfo->numObjects == 0) {
            if (pInfo->handle >= 0) {
                gpCrowdSys->BANKMONITOR_StopHandle(pInfo->handle, fadeTime, MONITOR_BANK);
            }
            pInfo->handle = -1;
            pInfo->sampleID = -1;
            mLevel = 0;
            mNumCrowdAmbience--;
        }
        if (mNumCrowdObjects == 0) {
            if (mSwellTime > 0.25f) {
                mSwellTime = 0.25f;
            }
            if (mHandle >= 0) {
                if (fadeTime == 0.0f) {
                    gpCrowdSys->BANKMONITOR_StopHandle(mHandle, fadeTime, MONITOR_MIDI);
                }
                mHandle = -1;
                if (mState == CROWD_ANTICIPATE_PLAYING) {
                    mState = CROWD_ANTICIPATE_WAITING;
                }
            }
            mVolume = 0;
            mViewPort = -1;
        }
    }
}

void tCrowdInstance::StopAll(float fadeTime)
{
    for (int i = 0; i < MAX_CROWD_OBJECTS; i++) {
        if (mCrowdObjectsInfo[i].pCrowdObjectPos) {
            StopSlot(i, fadeTime);
        }
    }
}

void tCrowdInstance::PlayTrick(int intensity)
{
    StopSwell();
    if (mNumCrowdObjects != 0) {
        mAmbientCheerIntensity = intensity;
        tCrowdLevelData* data = &gpCrowdSys->CrowdData[intensity];
        mSwellTime = data->mAttack + data->mDecay;
        char* midiData = data->mTrick.GetRandom();
        if (midiData) {
            gpCrowdSys->MIDI_Open(mBank, midiData);
            gpCrowdSys->OPTS_Position(&mPosition);
            gpCrowdSys->OPTS_Vol(mVolume);
            gpCrowdSys->OPTS_VolControl(mVolControl);
            gpCrowdSys->OPTS_ExternalVol(true);
            gpCrowdSys->OPTS_Viewport(mViewPort);
            mHandle = gpCrowdSys->MIDI_Play();
            mLevel = intensity + 1;
        }
    }
}

void tCrowdInstance::PlayFall(int intensity)
{
    StopSwell();
    if (mNumCrowdObjects != 0) {
        mAmbientCheerIntensity = intensity;
        tCrowdLevelData* data = &gpCrowdSys->CrowdData[intensity];
        mSwellTime = data->mAttack + data->mDecay;
        char* midiData = data->mFall.GetRandom();
        if (midiData) {
            gpCrowdSys->MIDI_Open(mBank, midiData);
            gpCrowdSys->OPTS_Position(&mPosition);
            gpCrowdSys->OPTS_Vol(mVolume);
            gpCrowdSys->OPTS_VolControl(mVolControl);
            gpCrowdSys->OPTS_ExternalVol(true);
            gpCrowdSys->OPTS_Viewport(mViewPort);
            mHandle = gpCrowdSys->MIDI_Play();
            mLevel = ~intensity; // -1 to -3
        }
    }
}

void tCrowdInstance::StartAnticipate()
{
    if (mState == CROWD_ANTICIPATE_OFF) {
        mState = CROWD_ANTICIPATE_WAITING;
    }
}

void tCrowdInstance::StopAnticipate()
{
    if (mState == CROWD_ANTICIPATE_PLAYING) {
        StopSwell();
    }
    mState = CROWD_ANTICIPATE_OFF;
}

void tCrowdInstance::StopSwell()
{
    if (mSwellTime > 0.25f) {
        mSwellTime = 0.25f;
    }
    mState = CROWD_ANTICIPATE_OFF;
    if (mHandle >= 0) {
        gpCrowdSys->BANKMONITOR_StopHandle(mHandle, 0.0f, MONITOR_MIDI);
        mHandle = -1;
    }
}

void tCrowdInstance::UpdateSwell(cBankMonitorInstance* monitor, float delta)
{
    if (monitor->mHandle < 0) {
        monitor->Reset();
        return;
    }
    if (mSwellTime <= 0.0f) {
        return;
    }
    mSwellTime -= delta;
    tCrowdLevelData* data = &gpCrowdSys->CrowdData[mAmbientCheerIntensity];
    int bend = SOUND_BEND_NONE;
    if (mSwellTime > data->mDecay) {
        bend = static_cast<int>(data->mMaxBend * (data->mAttack - (mSwellTime - data->mDecay)) / data->mAttack) +
               SOUND_BEND_NONE;
    } else if (mSwellTime > 0.0f) {
        bend = static_cast<int>(data->mMaxBend * mSwellTime / data->mDecay) + SOUND_BEND_NONE;
    }
    monitor->SetPitchBend(bend);
}

cCrowdSys::cCrowdSys(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode)
    : cSpeechSys(MaxBanks, numStreams, audioMode), mNumInstances(0), mpCrowdInstances(0)
{
    gpCrowdSys = this;
}

cCrowdSys::~cCrowdSys()
{
    CROWD_Free();
    gpCrowdSys = 0;
}

void cCrowdSys::CROWD_Update()
{
    for (int i = 0; i < mNumInstances; i++) {
        mpCrowdInstances[i].Update();
    }
}

// Makes the crowds and loads the level's settings over the global ones.
void cCrowdSys::CROWD_Init(const char* configName, const char* level, int numInstances, int bank)
{
    int i;
    mNumInstances = numInstances;
    mpCrowdInstances = new tCrowdInstance[numInstances];
    for (i = 0; i < keCrowdIntensity_Num; i++) {
        CrowdData[i].mAttack = 0.0f;
        CrowdData[i].mDecay = 0.0f;
        CrowdData[i].mMaxBend = 0.0f;
        CrowdData[i].mAnticipate.Purge();
        CrowdData[i].mFall.Purge();
        CrowdData[i].mTrick.Purge();
    }
    for (i = 0; i < numInstances; i++) {
        mpCrowdInstances[i].mBank = bank;
    }
    FileParser file(configName, MEMF_FROMTOP);
    file.rewind();
    if (file.FindSection("GLOBAL")) {
        CROWD_ReadSection(file);
    }
    file.rewind();
    if (file.FindSection(level)) {
        CROWD_ReadSection(file);
    }
}

void cCrowdSys::CROWD_Free()
{
    CROWD_StopAll();
    if (mpCrowdInstances) {
        delete[] mpCrowdInstances;
        mpCrowdInstances = 0;
        mNumInstances = 0;
    }
    for (int i = 0; i < keCrowdIntensity_Num; i++) {
        CrowdData[i].mAttack = 0.0f;
        CrowdData[i].mDecay = 0.0f;
        CrowdData[i].mMaxBend = 0.0f;
        CrowdData[i].mAnticipate.Purge();
        CrowdData[i].mFall.Purge();
        CrowdData[i].mTrick.Purge();
    }
}

// Descriptive names: these take the file's line if its key is the given one with the number of intensity i. The first
// reads a list of sounds, the second a number.
#define READ_CROWD_SOUNDS(keyFormat, sounds) \
    sprintf(name, keyFormat, i + 1); \
    if (stricmp_(key, name) == 0) { \
        file.AssignString(key, value); \
        (sounds).Load(value, 0); \
        break; \
    }
#define READ_CROWD_NUMBER(keyFormat, number) \
    sprintf(name, keyFormat, i + 1); \
    if (stricmp_(key, name) == 0) { \
        file.AssignFloat(key, &(number)); \
        break; \
    }

// Reads a section of the crowd file: the sounds and numbers of each intensity, which the file gives as TRICK1, TRICK2,
// ..., FALL1, ...
void cCrowdSys::CROWD_ReadSection(FileParser& file)
{
    char value[512];
    while (!file.IsEOF()) {
        char* key = file.GetName();
        for (int i = 0; i < keCrowdIntensity_Num; i++) {
            char name[512];
            READ_CROWD_SOUNDS("TRICK%d", CrowdData[i].mTrick);
            READ_CROWD_SOUNDS("FALL%d", CrowdData[i].mFall);
            READ_CROWD_SOUNDS("ANTICIPATE%d", CrowdData[i].mAnticipate);
            READ_CROWD_NUMBER("ATTACK%d", CrowdData[i].mAttack);
            READ_CROWD_NUMBER("DECAY%d", CrowdData[i].mDecay);
            READ_CROWD_NUMBER("MAXBEND%d", CrowdData[i].mMaxBend);
        }
    }
}

void cCrowdSys::CROWD_SplitHandle(int handle, int* instance, int* slot)
{
    *instance = handle & 0xFF;
    *slot = handle >> 8;
}

void cCrowdSys::CROWD_Stop(int handle, float fadeTime)
{
    if (handle >= 0 && mpCrowdInstances) {
        int instance;
        int slot;
        CROWD_SplitHandle(handle, &instance, &slot);
        if (tCrowdInstance* crowd = CrowdOf(instance)) {
            crowd->StopSlot(slot, fadeTime);
        }
    }
}

void cCrowdSys::CROWD_SetVolume(int handle, int volume)
{
    if (handle >= 0 && mpCrowdInstances) {
        int instance;
        int slot;
        CROWD_SplitHandle(handle, &instance, &slot);
        if (tCrowdInstance* crowd = CrowdOf(instance)) {
            crowd->SetSlotVolume(slot, volume);
        }
    }
}

// ONLINE: the crowd of a view, or none. Whoever is watched on another machine has no view of their own (-1): they are seen in, and
// so cheered by, the first one's.
tCrowdInstance* cCrowdSys::CrowdOf(int view)
{
    if (view == -1) {
        view = 0;
    }
    return mpCrowdInstances && view >= 0 && view < mNumInstances ? &mpCrowdInstances[view] : 0;
}

void cCrowdSys::CROWD_PlayTrick(int intensity, int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance)) {
        crowd->PlayTrick(intensity);
    }
}

void cCrowdSys::CROWD_PlayFall(int intensity, int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance)) {
        crowd->PlayFall(intensity);
    }
}

void cCrowdSys::CROWD_StartAnticipate(int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance)) {
        crowd->StartAnticipate();
    }
}

void cCrowdSys::CROWD_StopAnticipate(int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance)) {
        crowd->StopAnticipate();
    }
}

void cCrowdSys::CROWD_Open()
{
    OPTS_Open();
}

int cCrowdSys::CROWD_Play(int sound)
{
    tCrowdInstance* crowd = CrowdOf(OPTS_GetViewport());
    if (!crowd) {
        return -1;
    }
    int slot = crowd->AddSound(*this, sound);
    if (slot >= 0) {
        slot = (slot << 8) | static_cast<int>(crowd - mpCrowdInstances);
    }
    OPTS_Close();
    return slot;
}

void cCrowdSys::CROWD_StopAll()
{
    for (int i = 0; i < mNumInstances; i++) {
        mpCrowdInstances[i].StopAll(0.0f);
    }
    BANKMONITOR_DestroyAll(&cCrowdSys::UpdateSwellCallback);
}

void cCrowdSys::BANKMONITOR_DestroyAll()
{
    CROWD_StopAll();
    cBankMonitor::BANKMONITOR_DestroyAll();
}

void cCrowdSys::UpdateSwellCallback(cBankMonitorInstance* monitor, float delta)
{
    static_cast<tCrowdInstance*>(monitor->mPtr)->UpdateSwell(monitor, delta);
}

int cCrowdSys::GetInstanceIntensity(int instance)
{
    const tCrowdInstance* crowd = CrowdOf(instance);
    return crowd ? crowd->mLevel : 0;
}

class cCrowdSys;
class cMidiSys;
cCrowdSys* gpCrowdSys = 0;
cMidiSys* gpMidiSys = 0;

} // namespace ssx::online::tricky::sound
