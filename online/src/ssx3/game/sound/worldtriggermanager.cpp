// Copied from SSX 3 (the decomp's src/sound/icepick/worldtriggermanager.cpp).
#include "sound/worldsound.h"
#include "sound/ssxaudio.h"

#include <string.h>

namespace ssx::online::ssx3::game {

cWorldTriggerInstance::cWorldTriggerInstance()
{
    m_bInUse = false;
    m_iObjectRef = 0;
    m_iVolNum = 0;
    m_eAudioTrigger = kAUDIO_TRIGGER_NONE;
    m_fVolume = 0.0f;
    m_bPositional = false;
    m_vPosition.x = 0.0f;
    m_vPosition.y = 0.0f;
    m_vPosition.z = 0.0f;
    m_vPosition.w = 1.0f;
    m_iAudioHandle = -1;
    m_bTouch = false;
    m_bCrowdTrigger = false;
    strcpy(m_iSwapString, "");
    m_iBankReference = 0;
    m_iPatchReference = 0;
    m_iLastAnimFrame = -1.0f;
    m_bLastAnimFrameDecrease = false;
}

bool cWorldTriggerInstance::SameTriggerInstance(int objectRef, int volNum, int viewPort)
{
    if (objectRef == m_iObjectRef && volNum == m_iVolNum && viewPort == m_iViewPort) {
        return true;
    }
    return false;
}

// Starts the trigger's sound once it can play (a swap trigger first attaches its bank), or keeps a playing one up
// to date: restarted on the first frame of a synced animation, its volume otherwise.
void cWorldTriggerInstance::Update()
{
    if (m_iAudioHandle == -1) {
        if (CrowdTrigger(m_eAudioTrigger)) {
            m_bCrowdTrigger = true;
        } else {
            m_bCrowdTrigger = false;
        }
        if (!m_bCrowdTrigger && gWorldTriggerManager->PlayingTriggerInstance(m_iObjectRef, m_iVolNum, this)) {
            Reset();
            return;
        }
        int bank;
        int patch;
        bool flag;
        bool found = TriggerToPatch(m_eAudioTrigger, bank, patch, flag, m_iViewPort, eTriggerToPatchCheck_General);
        m_iBankReference = bank;
        m_iPatchReference = patch;
        if (!found) {
            Reset();
            return;
        }
        if (flag) {
            m_iAudioHandle = -9999;
            return;
        }
        int attached = -1;
        if (bank == 3) {
            if (SoundWorld->Audio->GetFocusRider(-1)->ViewIndex != m_iViewPort) {
                Reset();
                return;
            }
            if (gWorldTriggerManager->SwapTriggerPlaying(m_eAudioTrigger) > 0) {
                Reset();
                return;
            }
            if (strcmp(m_iSwapString, "") == 0 && !SwapTriggerToString(m_eAudioTrigger, m_iSwapString)) {
                Reset();
                return;
            }
            attached = SoundWorld->Audio->LoadTriggerBank(m_iSwapString, bank);
        }
        if (!gWorldTriggerManager->AfterCollisionTrigger(m_eAudioTrigger) ||
            gWorldTriggerManager->ObjectHit(m_iObjectRef)) {
            if (bank == 3 && attached != 1) {
                return;
            }
            if (gWorldTriggerManager->SyncToAnimationTrigger(m_eAudioTrigger) &&
                !gWorldTriggerManager->ObjectRefFirstFrame(m_iObjectRef, this)) {
                m_iAudioHandle = -9999;
                return;
            }
            if (m_bCrowdTrigger) {
                SoundWorld->Audio->CROWD_Open();
                SoundWorld->Audio->GetStreamSys()->OPTS_Vol(static_cast<int>(m_fVolume * 127.0f));
                SoundWorld->Audio->GetStreamSys()->OPTS_VolControl(
                    SoundWorld->Audio->GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
                if (m_bPositional) {
                    SoundWorld->Audio->GetStreamSys()->OPTS_Position(&m_vPosition);
                    SoundWorld->Audio->GetStreamSys()->OPTS_ExternalVol(true);
                    SoundWorld->Audio->GetStreamSys()->OPTS_CloseOnEnd(false);
                }
                SoundWorld->Audio->GetStreamSys()->OPTS_Viewport(m_iViewPort);
                m_iAudioHandle = SoundWorld->Audio->CROWD_Play(patch);
            } else {
                SoundWorld->Audio->SFX_Begin(bank, patch);
                SoundWorld->Audio->GetStreamSys()->OPTS_Vol(static_cast<int>(m_fVolume * 127.0f));
                SoundWorld->Audio->GetStreamSys()->OPTS_VolControl(
                    SoundWorld->Audio->GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
                if (m_bPositional) {
                    SoundWorld->Audio->GetStreamSys()->OPTS_Position(&m_vPosition);
                    SoundWorld->Audio->GetStreamSys()->OPTS_ExternalVol(true);
                    SoundWorld->Audio->GetStreamSys()->OPTS_CloseOnEnd(false);
                }
                SoundWorld->Audio->GetStreamSys()->OPTS_Viewport(m_iViewPort);
                m_iAudioHandle = SoundWorld->Audio->SFX_End();
            }
        } else {
            Reset();
        }
    } else if (gWorldTriggerManager->SyncToAnimationTrigger(m_eAudioTrigger) &&
               gWorldTriggerManager->ObjectRefFirstFrame(m_iObjectRef, this)) {
        if (m_iAudioHandle != -9999) {
            SoundWorld->Audio->GetStreamSys()->BANKMONITOR_StopHandle(m_iAudioHandle, 0.1f, MONITOR_BANK);
        }
        SoundWorld->Audio->SFX_Begin(m_iBankReference, m_iPatchReference);
        SoundWorld->Audio->GetStreamSys()->OPTS_Vol(static_cast<int>(m_fVolume * 127.0f));
        SoundWorld->Audio->GetStreamSys()->OPTS_VolControl(
            SoundWorld->Audio->GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
        if (m_bPositional) {
            SoundWorld->Audio->GetStreamSys()->OPTS_Position(&m_vPosition);
            SoundWorld->Audio->GetStreamSys()->OPTS_ExternalVol(true);
            SoundWorld->Audio->GetStreamSys()->OPTS_CloseOnEnd(false);
        }
        SoundWorld->Audio->GetStreamSys()->OPTS_Viewport(m_iViewPort);
        m_iAudioHandle = SoundWorld->Audio->SFX_End();
    } else if (m_bCrowdTrigger) {
        if (m_iAudioHandle != -9999) {
            SoundWorld->Audio
                ->CROWD_SetVolume(m_iAudioHandle, static_cast<int>(m_fVolume * 127.0f));
        }
    } else if (m_iAudioHandle != -9999) {
        cBankMonitorInstance* instance =
            SoundWorld->Audio->GetStreamSys()->BANKMONITOR_GetHandle(m_iAudioHandle, MONITOR_BANK);
        if (instance) {
            instance->UpdateVol(static_cast<int>(m_fVolume * 127.0f));
        }
    }
}

// Fades the trigger's sound out (crowd sounds have their own stop) and forgets it.
void cWorldTriggerInstance::Stop()
{
    if (m_bCrowdTrigger) {
        if (m_iAudioHandle != -9999) {
            SoundWorld->Audio->CROWD_Stop(m_iAudioHandle, 0.25f);
        }
    } else if (m_iAudioHandle != -9999) {
        SoundWorld->Audio->GetStreamSys()->BANKMONITOR_StopHandle(m_iAudioHandle, 0.25f, MONITOR_BANK);
    }
    m_iAudioHandle = -1;
    strcpy(m_iSwapString, "");
    m_iBankReference = 0;
    m_iPatchReference = 0;
    m_iLastAnimFrame = -1.0f;
    m_bLastAnimFrameDecrease = false;
}

bool cWorldTriggerInstance::TriggerToPatch(int trigger, int& patch, int& instance, bool& flag, int index,
                                           eTriggerToPatchCheck check)
{
    return gWorldTriggerManager->TriggerToPatch(trigger, patch, instance, flag, index, check);
}

bool cWorldTriggerInstance::CrowdTrigger(int trigger)
{
    int patch;
    int instance;
    bool flag;
    gWorldTriggerManager->TriggerToPatch(trigger, patch, instance, flag, 0, eTriggerToPatchCheck_Crowd);
    return patch == 5;
}

bool cWorldTriggerInstance::SwapTriggerToString(int type, char* text)
{
    return gWorldTriggerManager->SwapTriggerToString(type, text);
}

void cWorldTriggerInstance::Reset()
{
    SetInUse(false);
    Touch(false);
    m_iAudioHandle = -1;
    strcpy(m_iSwapString, "");
    m_iBankReference = 0;
    m_iPatchReference = 0;
    m_iLastAnimFrame = -1.0f;
    m_bLastAnimFrameDecrease = false;
}

cWorldTriggerManager::cWorldTriggerManager()
{
    mLastHitObject = -1;
    mLastHitObjectChecked = -1;
    mLastHitObjectResult = false;
    mMonitorTriggers = true;
    m_pcTriggerInfoFile = 0;
    m_aTriggerInfo = 0;
    m_iNumTriggers = 0;
}

cWorldTriggerManager::~cWorldTriggerManager()
{
    UnloadTriggerInfo();
}

bool cWorldTriggerManager::LoadTriggerInfo(char* file)
{
    // ONLINE: the file comes from the sounds, which have checked that every type's settings are in it.
    if (file) {
        m_pcTriggerInfoFile = file;
        tTriggerTypeFileHeader* header = reinterpret_cast<tTriggerTypeFileHeader*>(file);
        if (header->m_cEndian != 0) {
            return false;
        }
        // The first two entries have no settings in the file.
        m_iNumTriggers = header->m_iNumInstance + 2;
        m_aTriggerInfo = new tTriggerTypePointer[m_iNumTriggers]();
        char* data = file + sizeof(tTriggerTypeFileHeader);
        for (int i = 2; i < m_iNumTriggers; i++) {
            tTriggerType* type = reinterpret_cast<tTriggerType*>(data);
            m_aTriggerInfo[i].m_TriggerType = type->m_TriggerType;
            m_aTriggerInfo[i].m_pTriggerTypeStruct = type;
            // Each type's settings have their own size.
            if (type->m_TriggerType == eTRIGGERTYPE_Banked) {
                data += 0x18;
            } else if (type->m_TriggerType == eTRIGGERTYPE_Random) {
                data += 0x38;
            } else if (type->m_TriggerType == eTRIGGERTYPE_Swap) {
                data += 0x30;
            } else if (type->m_TriggerType == eTRIGGERTYPE_Advanced) {
                data += 0x10;
            }
        }
    } else {
        m_pcTriggerInfoFile = 0;
        m_iNumTriggers = 0;
        m_aTriggerInfo = 0;
    }
    return true;
}

// Frees the trigger settings file and the table built from it.
void cWorldTriggerManager::UnloadTriggerInfo()
{
    if (m_pcTriggerInfoFile != 0) {
        m_pcTriggerInfoFile = 0; // ONLINE: the sounds keep the file
        if (m_aTriggerInfo != 0) {
            delete[] m_aTriggerInfo;
        }
        m_iNumTriggers = 0;
    }
}

cWorldTriggerInstance* cWorldTriggerManager::GetFreeInstance()
{
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++) {
        if (!m_aWorldTriggerInstances[i].InUse()) {
            return &m_aWorldTriggerInstances[i];
        }
    }
    return &m_aWorldTriggerInstances.emplace_back(); // ONLINE: as many as it takes
}

cWorldTriggerInstance* cWorldTriggerManager::GetTriggerInstance(int objectRef, int volNum, int viewPort)
{
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++) {
        if (m_aWorldTriggerInstances[i].InUse() &&
            m_aWorldTriggerInstances[i].SameTriggerInstance(objectRef, volNum, viewPort)) {
            return &m_aWorldTriggerInstances[i];
        }
    }
    return 0;
}

// Keeps the trigger's sound instance up to date, starting one for a new trigger.
void cWorldTriggerManager::HandleTrigger(int objectRef, int volNum, int viewPort, int audioTrigger, float volume,
                                         bool positional, t3Vector position)
{
    if (mMonitorTriggers) {
        cWorldTriggerInstance* instance = GetTriggerInstance(objectRef, volNum, viewPort);
        if (instance == 0) {
            t4Vector start;
            start = t4Vector(position.x, position.y, position.z, 1.0f);
            instance = GetFreeInstance();
            instance->m_bInUse = true;
            instance->m_iObjectRef = objectRef;
            instance->m_iVolNum = volNum;
            instance->m_iViewPort = viewPort;
            instance->m_eAudioTrigger = audioTrigger;
            instance->m_fVolume = volume;
            instance->m_bPositional = positional;
            instance->m_vPosition = start;
        } else {
            instance->m_fVolume = volume;
        }
        instance->Touch(true);
    }
}

// Updates the triggers touched this frame; the others are released.
void cWorldTriggerManager::Update()
{
    if (SoundWorld->Paused) {
        return;
    }
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true) {
            if (!m_aWorldTriggerInstances[i].Touched()) {
                if (strcmp(m_aWorldTriggerInstances[i].GetSwapString(), "") != 0) {
                    SoundWorld->Audio->SwapBankStopped(m_aWorldTriggerInstances[i].GetSwapString());
                }
                m_aWorldTriggerInstances[i].SetInUse(false);
                m_aWorldTriggerInstances[i].Stop();
            } else {
                m_aWorldTriggerInstances[i].Update();
            }
            m_aWorldTriggerInstances[i].Touch(false);
        }
    }
}

void cWorldTriggerManager::StopAllTriggers()
{
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++)
    {
        if (m_aWorldTriggerInstances[i].InUse() == true)
        {
            m_aWorldTriggerInstances[i].SetInUse(false);
            m_aWorldTriggerInstances[i].Stop();
        }
    }
}

// Stops every instance playing an audio trigger.
void cWorldTriggerManager::StopTrigger(int audioTrigger)
{
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true
            && m_aWorldTriggerInstances[i].GetAudioTrigger() == audioTrigger) {
            m_aWorldTriggerInstances[i].SetInUse(false);
            m_aWorldTriggerInstances[i].Stop();
        }
    }
}

// The bank and patch are copied before OPTS_Open (its stores could reach them through the references).
int cWorldTriggerManager::HandleCollision(int instance, int sound, const cSoundRider* rider, int vol)
{
    if (sound < 0 || sound >= m_iNumTriggers) { // ONLINE: the course's files don't say what sounds it makes
        return -1;
    }
    if (m_aTriggerInfo[sound].m_TriggerType == eTRIGGERTYPE_Swap) {
        return -1;
    }
    if (instance) {
        if (instance != mLastHitObject && HasAfterCollisionTrigger(instance)) {
            AddHitObject(instance);
        }
        mLastHitObject = instance;
    }
    int bank;
    int patch;
    bool flag;
    if (TriggerToPatch(sound, bank, patch, flag, 1, eTriggerToPatchCheck_General) && !flag) {
        cSSXAudio* audio = SoundWorld->Audio;
        int b = bank;
        int p = patch;
        audio->OPTS_Open();
        audio->mBank[audio->mInst] = b;
        audio->mPatch[audio->mInst] = p;
        SoundWorld->Audio->GetStreamSys()->OPTS_Vol(vol);
        SoundWorld->Audio->GetStreamSys()->OPTS_VolControl(
            SoundWorld->Audio->GetCurrAppliedVolumePtr(keVolumeControl_Collision, 0));
        if (rider) {
            SoundWorld->Audio->GetStreamSys()->OPTS_Position(&rider->Orientation.P);
            SoundWorld->Audio->GetStreamSys()->OPTS_Viewport(SoundWorld->Audio->GetClosestCamera(rider));
            SoundWorld->Audio->GetStreamSys()->OPTS_StaticPos();
        }
        return SoundWorld->Audio->SFX_End();
    }
    return -1;
}

// Gives the patch and instance a trigger plays; false for an unknown trigger. Advanced (and other) triggers
// are only resolved for the general check.
bool cWorldTriggerManager::TriggerToPatch(int trigger, int& patch, int& instance, bool& flag, int index,
                                          eTriggerToPatchCheck check)
{
    flag = false;
    if (trigger >= m_iNumTriggers) {
        patch = 0;
        instance = 0;
        return false;
    }
    bool result = true;
    if (m_aTriggerInfo[trigger].m_TriggerType == eTRIGGERTYPE_Swap) {
        patch = 3;
        instance = 0;
    } else if (m_aTriggerInfo[trigger].m_TriggerType == eTRIGGERTYPE_Banked) {
        patch = static_cast<tBankedTriggerType*>(m_aTriggerInfo[trigger].m_pTriggerTypeStruct)->Patch;
        instance = static_cast<tBankedTriggerType*>(m_aTriggerInfo[trigger].m_pTriggerTypeStruct)->Instance;
    } else if (m_aTriggerInfo[trigger].m_TriggerType == eTRIGGERTYPE_Random) {
        patch = static_cast<tRandomTriggerType*>(m_aTriggerInfo[trigger].m_pTriggerTypeStruct)->Patch;
        int random = SoundWorld->Audio->GetStreamSys()->SndRand() & 0x7FFF;
        tRandomTriggerType* type =
            static_cast<tRandomTriggerType*>(m_aTriggerInfo[trigger].m_pTriggerTypeStruct);
        int roll = random * type->WeightRange / 0x7FFFu;
        if (roll < type->Weight[0]) {
            instance = type->Instance[0];
        } else if (roll < type->Weight[1] + type->Weight[0]) {
            instance = type->Instance[1];
        } else if (roll < type->Weight[2] + type->Weight[1] + type->Weight[0]) {
            instance = type->Instance[2];
        } else {
            instance = type->Instance[3];
        }
    } else if (check == eTriggerToPatchCheck_General) {
        result = AdvancedTriggerToPatch(trigger, patch, instance, flag, index);
    }
    return result;
}

bool cWorldTriggerManager::AdvancedTriggerToPatch(int trigger, int& patch, int& instance, bool& flag, int viewPort)
{
    bool result = false;
    patch = 0;
    instance = 0;
    flag = false;
    if (trigger == kAUDIO_TRIGGER_PA_Trigger) {
        flag = true;
        result = SoundWorld->Audio->FinishPASpeech(0, true, viewPort);
    }
    return result;
}

// Writes the string a swap or advanced trigger stands for; false for other triggers.
bool cWorldTriggerManager::SwapTriggerToString(int type, char* text)
{
    if (type < m_iNumTriggers) {
        if (m_aTriggerInfo[type].m_TriggerType == eTRIGGERTYPE_Swap) {
            strcpy(text, m_aTriggerInfo[type].m_pTriggerTypeStruct->getSwapString());
            return true;
        } else if (m_aTriggerInfo[type].m_TriggerType == eTRIGGERTYPE_Advanced) {
            return AdvancedTriggerToString(type, text);
        }
    }
    return false;
}

// No advanced trigger has a text form (the PSP build only asserts on the buffer).
bool cWorldTriggerManager::AdvancedTriggerToString(int type, char* text)
{
    return false;
}

int cWorldTriggerManager::SwapTriggerPlaying(int trigger)
{
    int count = 0;
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true
            && strcmp(m_aWorldTriggerInstances[i].GetSwapString(), "") != 0
            && m_aWorldTriggerInstances[i].GetAudioTrigger() != trigger) {
            count++;
        }
    }
    return count;
}

// Whether another instance than the skipped one is in use for the same object and volume.
bool cWorldTriggerManager::PlayingTriggerInstance(int objectRef, int volNum, cWorldTriggerInstance* skip)
{
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true && &m_aWorldTriggerInstances[i] != skip
            && m_aWorldTriggerInstances[i].GetObjectRef() == objectRef
            && m_aWorldTriggerInstances[i].GetVolNum() == volNum) {
            return true;
        }
    }
    return false;
}

// Whether any of the object's four volume triggers waits for the object to be hit.
bool cWorldTriggerManager::HasAfterCollisionTrigger(int objectRef)
{
    int triggers[4];
    tInstanceAudio* audio = SoundWorld->WorldSound.Find(objectRef); // ONLINE: the course's, by its id
    if (!audio) {
        return false;
    }
    SoundWorld->WorldSound.GetAudioVolumeTriggers(audio, triggers[0], triggers[1], triggers[2], triggers[3]);
    if (AfterCollisionTrigger(triggers[0])) {
        return true;
    }
    if (AfterCollisionTrigger(triggers[1])) {
        return true;
    }
    if (AfterCollisionTrigger(triggers[2])) {
        return true;
    }
    if (AfterCollisionTrigger(triggers[3])) {
        return true;
    }
    return false;
}

// Whether a trigger waits for its object to be hit. Triggers 0 and 1 never do.
bool cWorldTriggerManager::AfterCollisionTrigger(int trigger)
{
    if (trigger == 0 || trigger == 1) {
        return false;
    }
    return m_aTriggerInfo[trigger].m_pTriggerTypeStruct->m_HitObjectTrigger == 1;
}

// Whether an object has been hit. The last answer is cached.
bool cWorldTriggerManager::ObjectHit(int objectRef)
{
    if (objectRef == mLastHitObjectChecked) {
        return mLastHitObjectResult;
    }
    mLastHitObjectChecked = objectRef;
    for (int i = static_cast<int>(mHitObjects.size()) - 1; i >= 0; i--) {
        if (mHitObjects[i] == objectRef) {
            mLastHitObjectResult = true;
            return true;
        }
    }
    mLastHitObjectResult = false;
    return false;
}

// Remembers an object that has been hit (once; the list holds 200).
void cWorldTriggerManager::AddHitObject(int objectRef)
{
    if (!ObjectHit(objectRef)) {
        mHitObjects.push_back(objectRef); // ONLINE: any number
        mLastHitObjectChecked = -1;
    }
}

void cWorldTriggerManager::Reset()
{
    StopAllTriggers();
    ResetStates();
}

void cWorldTriggerManager::ResetStates()
{
    mHitObjects.clear();
    mLastHitObject = -1;
    mLastHitObjectChecked = -1;
    mLastHitObjectResult = false;
}

// Whether a trigger swaps a sound bank.
bool cWorldTriggerManager::SwapTrigger(int trigger)
{
    int patch;
    int instance;
    bool flag;
    TriggerToPatch(trigger, patch, instance, flag, 0, eTriggerToPatchCheck_Swap);
    return patch == 3;
}

bool cWorldTriggerManager::SyncToAnimationTrigger(int type)
{
    if (type == 0 || type == 1) {
        return false;
    }
    return m_aTriggerInfo[type].m_pTriggerTypeStruct->m_SyncToAnimation == 1;
}

bool cWorldTriggerManager::ObjectRefFirstFrame(int objectRef, cWorldTriggerInstance* instance)
{
    // ONLINE: how far the object's animation is isn't known here: it starts once, as at its first frame.
    float lastFrame = instance->m_iLastAnimFrame;
    float frame = lastFrame < 0.0f ? 0.0f : lastFrame;
    bool decreasing = frame < lastFrame;
    bool result = lastFrame < 0.0f; // ONLINE: the first time only
    instance->m_iLastAnimFrame = frame;
    instance->m_bLastAnimFrameDecrease = decreasing;
    return result;
}

bool cWorldTriggerManager::DuckAmbientAudioTrigger(int trigger)
{
    if (trigger == 0 || trigger == 1) {
        return false;
    }
    return m_aTriggerInfo[trigger].m_pTriggerTypeStruct->m_DuckAmbientAudio == 1;
}

// Marks every instance in use as touched.
void cWorldTriggerManager::TouchAllUsed()
{
    for (int i = 0; i < static_cast<int>(m_aWorldTriggerInstances.size()); i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true) {
            m_aWorldTriggerInstances[i].Touch(true);
        }
    }
}

} // namespace ssx::online::ssx3::game
