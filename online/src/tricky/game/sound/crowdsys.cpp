// Copied from SSX Tricky's decomp (sound/crowdsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "sound/bxaudio.h"
#include "sound/crowdsys.h"

namespace ssx::online::tricky::game {

tCrowdInstance::tCrowdInstance()
    : mViewPort(-1), mPosition(0.0f, 0.0f, 0.0f, 0.0f), mNumCrowdObjects(0), mBank(SOUND_BANK_CROWD)
{
    mNumCrowdAmbience = 0;
    mVolume = 0;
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

// Finds the crowd's mean position and volume from its slots, keeps its sounds going there.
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
    tCrowdSlot* slot = 0;
    tCrowdEntry* entry = 0;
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
            cBankMonitorInstance* voice = gpBXAudio->BANKMONITOR_GetHandle(entry->handle, MONITOR_BANK);
            if (voice == 0) {
                gpBXAudio->SFX_Begin(mBank, entry->sampleID);
                gpBXAudio->OPTS_Position(&entry->mPosition);
                gpBXAudio->OPTS_Vol(loudest);
                gpBXAudio->OPTS_VolControl(gpBXAudio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
                gpBXAudio->OPTS_ExternalVol(true);
                gpBXAudio->OPTS_CloseOnEnd(false);
                gpBXAudio->OPTS_Viewport(mViewPort);
                entry->handle = gpBXAudio->SFX_End();
            } else {
                voice->mBaseVol = loudest; // ONLINE: UpdateVol
            }
        }
    } else {
        for (i = 0; i < MAX_CROWD_AMBIENCES; i++) {
            entry = &mCrowdAmbientInfo[i];
            if (entry->numObjects != 0 && entry->handle >= 0) {
                entry->mPosition = entryPos[entry->mIndex];
                cBankMonitorInstance* voice = gpBXAudio->BANKMONITOR_GetHandle(entry->handle, MONITOR_BANK);
                if (voice == 0) {
                    gpBXAudio->SFX_Begin(mBank, entry->sampleID);
                    gpBXAudio->OPTS_Position(&entry->mPosition);
                    gpBXAudio->OPTS_Vol(entryMax[entry->mIndex] + entrySum[entry->mIndex]);
                    gpBXAudio->OPTS_VolControl(gpBXAudio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
                    gpBXAudio->OPTS_ExternalVol(true);
                    gpBXAudio->OPTS_Viewport(mViewPort);
                    gpBXAudio->OPTS_CloseOnEnd(false);
                    entry->handle = gpBXAudio->SFX_End();
                } else {
                    voice->mBaseVol = entryMax[entry->mIndex] + entrySum[entry->mIndex]; // ONLINE: UpdateVol
                }
            }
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
int tCrowdInstance::AddSound(cBXAudio& opts, int sound)
{
    int index;
    if (mNumCrowdObjects >= MAX_CROWD_OBJECTS || !opts.OPTS_GetPos()) {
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
    slot->pCrowdObjectPos = opts.OPTS_GetPos();
    slot->mVolume = opts.OPTS_GetVol();
    for (i = 0; i < MAX_CROWD_AMBIENCES; i++) {
        if (mCrowdAmbientInfo[i].sampleID == sound) {
            slot->pInfo = &mCrowdAmbientInfo[i];
            mCrowdAmbientInfo[i].numObjects++;
            break;
        }
    }
    if (mNumCrowdObjects == 1) {
        mViewPort = opts.OPTS_GetViewport();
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
        gpBXAudio->SFX_Begin(mBank, sound);
        gpBXAudio->OPTS_Position(&slot->pInfo->mPosition);
        gpBXAudio->OPTS_Vol(slot->mVolume);
        gpBXAudio->OPTS_VolControl(gpBXAudio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        gpBXAudio->OPTS_ExternalVol(true);
        gpBXAudio->OPTS_Viewport(mViewPort);
        gpBXAudio->OPTS_CloseOnEnd(false);
        slot->pInfo->handle = gpBXAudio->SFX_End();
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
                gpBXAudio->BANKMONITOR_StopHandle(pInfo->handle, fadeTime, MONITOR_BANK);
            }
            pInfo->handle = -1;
            pInfo->sampleID = -1;
            mNumCrowdAmbience--;
        }
        if (mNumCrowdObjects == 0) {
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

} // namespace ssx::online::tricky::game
