// Copied from SSX 3 (the decomp's src/sound/crowdsys.cpp).
#include "sound/ssxaudio.h"
#include "sound/crowdsys.h"
#include "sound/fileparser.h"

#include <stdio.h>

namespace ssx::online::ssx3::game {

tCrowdFileList::tCrowdFileList()
{
    mNumEventData = 0;
    for (int i = 4; i >= 0; i--)
        mpData[i] = 0;
}

tCrowdFileList::~tCrowdFileList()
{
    Purge();
}

bool tCrowdFileList::Load(const char* name, int)
{
    size_t size = 0;
    // One condition with a comma: separate early returns lay out the two return paths differently.
    if (mNumEventData >= 5 || (mpData[mNumEventData] = const_cast<char*>(SoundWorld->Library->FILE_load(name, &size)), !mpData[mNumEventData]))
        return false;
    mNumEventData++;
    return true;
}

char* tCrowdFileList::GetRandom()
{
    if (mNumEventData == 0)
        return 0;
    return mpData[cSSXAudio::SndRand() % mNumEventData]; // ONLINE: the sounds' own chance
}

void tCrowdFileList::Purge()
{
    for (int i = 0; i < mNumEventData; i++) {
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
    mState = 0;
    mSwellTime = 0.0f;
    mLevel = 0;
    mAmbientCheerIntensity = keCrowdIntensity_Num;
    for (int i = 0; i < 15; i++) {
        mCrowdObjectsInfo[i].pCrowdObjectPos = 0;
        mCrowdObjectsInfo[i].mVolume = 0;
        mCrowdObjectsInfo[i].pInfo = 0;
    }
    for (int j = 0; j < 3; j++) {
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

// A vector component by index (no source name); the plain members compile differently here.
static inline float& func_unknownComponent(const t4Vector& v, int i)
{
    return ((float*)&v.x)[i];
}

// Updates a crowd each frame (cCrowdInstance_Update in DevvyDont's decomp; name kept func_): finds the loudness
// weighted centre of the active slots (per sound as well when there are several), moves or restarts the looping
// ambience there, runs the anticipation cheer while a trick is charging, and remembers the centre and volume.
void tCrowdInstance::Update()
{
    if (mNumCrowdObjects == 0) {
        return;
    }
    int k = 0;
    int bonus = 0;
    t4Vector mean;
    func_unknownComponent(mean, 0) = 0.0f;
    func_unknownComponent(mean, 1) = 0.0f;
    func_unknownComponent(mean, 2) = 0.0f;
    func_unknownComponent(mean, 3) = 0.0f;
    t4Vector entryPos[3];
    int entryMax[3];
    int entrySum[3];
    int i;
    for (i = 0; i < 3; i++) {
        func_unknownComponent(entryPos[i], 0) = 0.0f;
        func_unknownComponent(entryPos[i], 1) = 0.0f;
        func_unknownComponent(entryPos[i], 2) = 0.0f;
        func_unknownComponent(entryPos[i], 3) = 0.0f;
        entryMax[i] = 0;
        entrySum[i] = 0;
    }
    tCrowdSlot* slot;
    tCrowdEntry* entry;
    do {
        slot = &mCrowdObjectsInfo[k];
        entry = slot->pInfo;
        k++;
        if (slot->pCrowdObjectPos != 0) {
            break;
        }
    } while (k < 15);
    mean = *slot->pCrowdObjectPos;
    int best = slot->mVolume;
    entryPos[entry->mIndex] = mean;
    entryMax[entry->mIndex] = slot->mVolume;
    for (i = 1; i < mNumCrowdObjects; i++) {
        do {
            slot = &mCrowdObjectsInfo[k];
            entry = slot->pInfo;
            k++;
            if (slot->pCrowdObjectPos != 0) {
                break;
            }
        } while (k < 15);
        float weight = (float)slot->mVolume / (float)(best + slot->mVolume);
        func_unknownComponent(mean, 0) += (func_unknownComponent(*slot->pCrowdObjectPos, 0) - func_unknownComponent(mean, 0)) * weight;
        func_unknownComponent(mean, 1) += (func_unknownComponent(*slot->pCrowdObjectPos, 1) - func_unknownComponent(mean, 1)) * weight;
        func_unknownComponent(mean, 2) += (func_unknownComponent(*slot->pCrowdObjectPos, 2) - func_unknownComponent(mean, 2)) * weight;
        if (best < slot->mVolume) {
            bonus += best >> 2;
            best = slot->mVolume;
        } else {
            bonus += slot->mVolume >> 2;
        }
        if (mNumCrowdAmbience >= 2) {
            weight = (float)slot->mVolume / (float)(entryMax[entry->mIndex] + slot->mVolume);
            func_unknownComponent(entryPos[entry->mIndex], 0) += (func_unknownComponent(*slot->pCrowdObjectPos, 0) - func_unknownComponent(entryPos[entry->mIndex], 0)) * weight;
            func_unknownComponent(entryPos[entry->mIndex], 1) += (func_unknownComponent(*slot->pCrowdObjectPos, 1) - func_unknownComponent(entryPos[entry->mIndex], 1)) * weight;
            func_unknownComponent(entryPos[entry->mIndex], 2) += (func_unknownComponent(*slot->pCrowdObjectPos, 2) - func_unknownComponent(entryPos[entry->mIndex], 2)) * weight;
            if (entryMax[entry->mIndex] < slot->mVolume) {
                entrySum[entry->mIndex] += entryMax[entry->mIndex] >> 2;
                entryMax[entry->mIndex] = slot->mVolume;
            } else {
                entrySum[entry->mIndex] += slot->mVolume >> 2;
            }
        }
    }
    best += bonus;
    if (mNumCrowdAmbience == 1) {
        if (entry->handle >= 0) {
            entry->mPosition = mean;
            cBankMonitorInstance* voice = gpCrowdSys->BANKMONITOR_GetHandle(entry->handle, MONITOR_BANK);
            if (voice == 0) {
                gpCrowdSys->SFX_Begin(mBank, entry->sampleID);
                gpCrowdSys->OPTS_Position(&entry->mPosition);
                gpCrowdSys->OPTS_Vol(best);
                gpCrowdSys->OPTS_VolControl(mVolControl);
                gpCrowdSys->OPTS_ExternalVol(true);
                gpCrowdSys->OPTS_Callback(kCB_UpdateSwellCallback);
                gpCrowdSys->OPTS_Ptr(this);
                gpCrowdSys->OPTS_CloseOnEnd(false);
                gpCrowdSys->OPTS_Viewport(mViewPort);
                entry->handle = gpCrowdSys->SFX_End();
            } else {
                voice->mBaseVol = best;
            }
        }
    } else {
        for (i = 0; i < 3; i++) {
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
                    gpCrowdSys->OPTS_Callback(kCB_UpdateSwellCallback);
                    gpCrowdSys->OPTS_Ptr(this);
                    gpCrowdSys->OPTS_CloseOnEnd(false);
                    entry->handle = gpCrowdSys->SFX_End();
                } else {
                    voice->mBaseVol = entryMax[entry->mIndex] + entrySum[entry->mIndex];
                }
            }
        }
    }
    int pitch = 0x1000;
    int volume = 0x1000;
    if (mState != 0) {
        int level = gpCrowdSys->GetCrowdTrickLevel(mViewPort, &pitch, &volume);
        if (level == 1 || level == 2) {
            mLevel = level;
        }
        if (mState == 1 && level != 3) {
            StopSwell();
            char* name = gpCrowdSys->CrowdData[level].mAnticipate.GetRandom();
            if (name) {
                gpCrowdSys->MIDI_Open(mBank, name);
                gpCrowdSys->OPTS_Position(&mPosition);
                gpCrowdSys->OPTS_Vol(best * volume >> 12);
                gpCrowdSys->OPTS_VolControl(mVolControl);
                gpCrowdSys->OPTS_ExternalVol(true);
                gpCrowdSys->OPTS_Viewport(mViewPort);
                mHandle = gpCrowdSys->MIDI_Play();
                if (mHandle >= 0) {
                    mState = 2;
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
            int cheerVolume = best;
            if (mState == 2) {
                voice->PitchUpdate(pitch);
                cheerVolume = best * volume >> 12;
            }
            voice->mBaseVol = cheerVolume;
        }
    }
    mVolume = best;
    mPosition = mean;
}

void tCrowdInstance::SetSlotVolume(int slot, int value)
{
    if (slot >= 0 && mCrowdObjectsInfo[slot].pCrowdObjectPos)
        mCrowdObjectsInfo[slot].mVolume = value;
}

// Takes a free slot for a sound positioned by the caller's current play options. The slot shares the instance's
// entry for that sound if one is playing; otherwise the sound is started on a free entry with the crowd
// system's own play options. Returns the slot, or -1.
int tCrowdInstance::AddSound(cSndPlayOpts& opts, int sound)
{
    int index = -1;
    int active = mNumCrowdObjects;
    if (active >= 15 || !opts.OPTS_GetPos()) {
        return -1;
    }
    tCrowdSlot* slot = 0;
    int i;
    for (i = 0; i < 15; i++) {
        if (!slot && !mCrowdObjectsInfo[i].pCrowdObjectPos) {
            slot = &mCrowdObjectsInfo[i];
            index = i;
        }
    }
    mNumCrowdObjects++;
    slot->pCrowdObjectPos = opts.OPTS_GetPos();
    slot->mVolume = opts.OPTS_GetVol();
    i = 0;
    do {
        if (mCrowdAmbientInfo[i].sampleID == sound) {
            mCrowdAmbientInfo[i].numObjects++;
            slot->pInfo = &mCrowdAmbientInfo[i];
            break;
        }
        i++;
    } while (i < 3);
    if (mNumCrowdObjects == 1) {
        mViewPort = opts.OPTS_GetViewport();
        mVolControl = opts.OPTS_GetVolControl();
        mPosition = *slot->pCrowdObjectPos;
    }
    if (!slot->pInfo) {
        for (int k = 0; k < 3; k++) {
            if (mCrowdAmbientInfo[k].numObjects == 0) {
                slot->pInfo = &mCrowdAmbientInfo[k];
                mCrowdAmbientInfo[k].sampleID = sound;
                mCrowdAmbientInfo[k].numObjects++;
                mNumCrowdAmbience++;
                break;
            }
        }
        slot->pInfo->mPosition = *slot->pCrowdObjectPos;
        int bank = mBank;
        cSSXAudio* crowd = gpCrowdSys;
        crowd->OPTS_Open();
        crowd->mBank[crowd->mInst] = bank;
        crowd->mPatch[crowd->mInst] = sound;
        gpCrowdSys->OPTS_Position(&slot->pInfo->mPosition);
        gpCrowdSys->OPTS_Vol(slot->mVolume);
        gpCrowdSys->OPTS_VolControl(mVolControl);
        gpCrowdSys->OPTS_ExternalVol(true);
        gpCrowdSys->OPTS_Viewport(mViewPort);
        gpCrowdSys->OPTS_Callback(kCB_UpdateSwellCallback);
        gpCrowdSys->OPTS_Ptr(this);
        gpCrowdSys->OPTS_CloseOnEnd(false);
        slot->pInfo->handle = gpCrowdSys->SFX_End();
    }
    return index;
}

void tCrowdInstance::StopSlot(int slot, float fadeTime)
{
    if (slot >= 0 && mCrowdObjectsInfo[slot].pCrowdObjectPos) {
        tCrowdEntry* sound = mCrowdObjectsInfo[slot].pInfo;
        mNumCrowdObjects--;
        mCrowdObjectsInfo[slot].pCrowdObjectPos = 0;
        mCrowdObjectsInfo[slot].pInfo = 0;
        if (--sound->numObjects == 0) {
            if (sound->handle >= 0)
                gpCrowdSys->BANKMONITOR_StopHandle(sound->handle, fadeTime, MONITOR_BANK);
            sound->handle = -1;
            sound->sampleID = -1;
            mLevel = 0;
            mNumCrowdAmbience--;
        }
        if (mNumCrowdObjects == 0) {
            if (mSwellTime > 0.25f)
                mSwellTime = 0.25f;
            if (mHandle >= 0) {
                if (fadeTime == 0.0f)
                    gpCrowdSys->BANKMONITOR_StopHandle(mHandle, fadeTime, MONITOR_MIDI);
                mHandle = -1;
                if (mState == 2)
                    mState = 1;
            }
            mVolume = 0;
            mViewPort = -1;
        }
    }
}

void tCrowdInstance::StopAll(float fadeTime)
{
    for (int i = 0; i < 15; i++) {
        if (mCrowdObjectsInfo[i].pCrowdObjectPos)
            StopSlot(i, fadeTime);
    }
}

void tCrowdInstance::PlayTrick(int intensity)
{
    StopSwell();
    if (mNumCrowdObjects != 0) {
        mAmbientCheerIntensity = intensity;
        tCrowdLevelData* data = &gpCrowdSys->CrowdData[intensity];
        mSwellTime = data->mAttack + data->mDecay;
        char* name = data->mTrick.GetRandom();
        if (name) {
            gpCrowdSys->MIDI_Open(mBank, name);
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
        char* name = data->mFall.GetRandom();
        if (name) {
            gpCrowdSys->MIDI_Open(mBank, name);
            gpCrowdSys->OPTS_Position(&mPosition);
            gpCrowdSys->OPTS_Vol(mVolume);
            gpCrowdSys->OPTS_VolControl(mVolControl);
            gpCrowdSys->OPTS_ExternalVol(true);
            gpCrowdSys->OPTS_Viewport(mViewPort);
            mHandle = gpCrowdSys->MIDI_Play();
            mLevel = ~intensity;
        }
    }
}

void tCrowdInstance::StartAnticipate()
{
    if (mState == 0)
        mState = 1;
}

void tCrowdInstance::StopAnticipate()
{
    if (mState == 2)
        StopSwell();
    mState = 0;
}

void tCrowdInstance::StopSwell()
{
    if (mSwellTime > 0.25f)
        mSwellTime = 0.25f;
    mState = 0;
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
    if (mSwellTime <= 0.0f)
        return;
    mSwellTime -= delta;
    tCrowdLevelData* data = &gpCrowdSys->CrowdData[mAmbientCheerIntensity];
    int bend = 64;
    if (mSwellTime > data->mDecay)
        bend = static_cast<int>(data->mMaxBend * (data->mAttack - (mSwellTime - data->mDecay)) / data->mAttack) + 64;
    else if (mSwellTime > 0.0f)
        bend = static_cast<int>(data->mMaxBend * mSwellTime / data->mDecay) + 64;
    SoundWorld->Library->SNDpitchbend(monitor->mHandle, bend);
}

void cSSXAudio::CROWD_Update()
{
    for (int i = 0; i < mNumInstances; i++)
        mpCrowdInstances[i].Update();
}

void cSSXAudio::CROWD_Init(const char* configName, const char* level, int numInstances, int bank)
{
    mNumInstances = numInstances;
    mpCrowdInstances = new tCrowdInstance[numInstances];
    clearData();
    for (int i = 0; i < numInstances; i++)
        mpCrowdInstances[i].mBank = bank;
    FileParser file(configName, 0x100);
    file.rewind();
    if (file.FindSection("GLOBAL"))
        CROWD_ReadSection(file);
    file.rewind();
    if (file.FindSection(level))
        CROWD_ReadSection(file);
}

void cSSXAudio::CROWD_Free()
{
    CROWD_StopAll();
    if (mpCrowdInstances) {
        delete[] mpCrowdInstances;
        mpCrowdInstances = 0;
        mNumInstances = 0;
    }
    clearData();
}

void cSSXAudio::CROWD_ReadSection(FileParser& file)
{
    char value[0x200];
    while (!file.IsEOF()) {
        char* key = file.GetName();
        for (int i = 0; i < 3; i++) {
            char name[0x200];
            sprintf(name, "TRICK%d", i + 1);
            if (strcasecmp(key, name) == 0) {
                file.AssignString(key, value);
                CrowdData[i].mTrick.Load(value, 0);
                break;
            }
            sprintf(name, "FALL%d", i + 1);
            if (strcasecmp(key, name) == 0) {
                file.AssignString(key, value);
                CrowdData[i].mFall.Load(value, 0);
                break;
            }
            sprintf(name, "ANTICIPATE%d", i + 1);
            if (strcasecmp(key, name) == 0) {
                file.AssignString(key, value);
                CrowdData[i].mAnticipate.Load(value, 0);
                break;
            }
            sprintf(name, "ATTACK%d", i + 1);
            if (strcasecmp(key, name) == 0) {
                file.AssignFloat(key, &CrowdData[i].mAttack);
                break;
            }
            sprintf(name, "DECAY%d", i + 1);
            if (strcasecmp(key, name) == 0) {
                file.AssignFloat(key, &CrowdData[i].mDecay);
                break;
            }
            sprintf(name, "MAXBEND%d", i + 1);
            if (strcasecmp(key, name) == 0) {
                file.AssignFloat(key, &CrowdData[i].mMaxBend);
                break;
            }
        }
    }
}

void cSSXAudio::CROWD_SplitHandle(int handle, int* instance, int* slot)
{
    *instance = handle & 0xFF;
    *slot = handle >> 8;
}

// Stops a crowd sound over fadeTime.
void cSSXAudio::CROWD_Stop(int handle, float fadeTime)
{
    if (handle >= 0 && mpCrowdInstances) {
        int instance;
        int slot;
        CROWD_SplitHandle(handle, &instance, &slot);
        if (tCrowdInstance* crowd = CrowdOf(instance)) // ONLINE: checked
            crowd->StopSlot(slot, fadeTime);
    }
}

void cSSXAudio::CROWD_SetVolume(int handle, int value)
{
    if (handle >= 0 && mpCrowdInstances) {
        int instance;
        int slot;
        CROWD_SplitHandle(handle, &instance, &slot);
        if (tCrowdInstance* crowd = CrowdOf(instance)) // ONLINE: checked
            crowd->SetSlotVolume(slot, value);
    }
}

// ONLINE: the crowd of a view, or none. Who has no view of their own (-1) is seen in, and so cheered by, the first one's, as in
// SSX Tricky's.
tCrowdInstance* cSSXAudio::CrowdOf(int view)
{
    if (view == -1)
        view = 0;
    return mpCrowdInstances && view >= 0 && view < mNumInstances ? &mpCrowdInstances[view] : 0;
}

void cSSXAudio::CROWD_PlayTrick(int intensity, int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance))
        crowd->PlayTrick(intensity);
}

void cSSXAudio::CROWD_PlayFall(int intensity, int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance))
        crowd->PlayFall(intensity);
}

void cSSXAudio::CROWD_StartAnticipate(int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance))
        crowd->StartAnticipate();
}

void cSSXAudio::CROWD_StopAnticipate(int instance)
{
    if (tCrowdInstance* crowd = CrowdOf(instance))
        crowd->StopAnticipate();
}

void cSSXAudio::CROWD_Open()
{
    OPTS_Open();
}

int cSSXAudio::CROWD_Play(int unknown)
{
    tCrowdInstance* crowd = CrowdOf(OPTS_GetViewport());
    if (!crowd)
        return -1;
    int slot = crowd->AddSound(*this, unknown);
    if (slot >= 0)
        slot = (slot << 8) | static_cast<int>(crowd - mpCrowdInstances);
    OPTS_Close();
    return slot;
}

// Stops every instance, then the bank monitor's crowd swell callbacks.
void cSSXAudio::CROWD_StopAll()
{
    for (int i = 0; i < mNumInstances; i++)
        mpCrowdInstances[i].StopAll(0.0f);
    BANKMONITOR_DestroyAll(kCB_UpdateSwellCallback);
}

void cSSXAudio::UpdateSwellCallback(cBankMonitorInstance* monitor, float delta)
{
    static_cast<tCrowdInstance*>(monitor->GetPtr())->UpdateSwell(monitor, delta);
}

int cSSXAudio::GetInstanceIntensity(int instance)
{
    const tCrowdInstance* crowd = CrowdOf(instance);
    return crowd ? crowd->mLevel : 0;
}

cSSXAudio* gpCrowdSys = 0;

} // namespace ssx::online::ssx3::game
