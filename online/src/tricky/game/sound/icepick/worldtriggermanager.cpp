// Copied from SSX Tricky's decomp (sound/icepick/worldtriggermanager.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "sound/bxaudio.h"
#include "sound/fileparser.h"
#include "sound/icepick/worldsound.h"
#include "sound/icepick/worldtriggermanager.h"

#include <stdio.h>

namespace ssx::online::tricky::game {

// sound/icepick/worldsound.cpp
void GetAudioVolumeTriggers(void* worldSound, int instance, int& trigger0, int& trigger1, int& trigger2, int& trigger3);

cWorldTriggerInstance::cWorldTriggerInstance()
{
    m_bInUse = false;
    m_iObjectRef = 0;
    m_iVolNum = 0;
    m_eAudioTrigger = 0;
    m_fVolume = 0.0f;
    m_bPositional = false;
    m_vPosition.Vector.X = 0.0f;
    m_vPosition.Vector.Y = 0.0f;
    m_vPosition.Vector.Z = 0.0f;
    m_vPosition.Vector.W = 1.0f;
    m_iAudioHandle = -1;
    m_bTouch = false;
    m_bCrowdTrigger = false;
    m_iSwapBank = -1;
}

cWorldTriggerInstance::~cWorldTriggerInstance()
{
}

bool cWorldTriggerInstance::SameTriggerInstance(int ObjectRef, int VolNum, int ViewPort)
{
    if (ObjectRef == m_iObjectRef && VolNum == m_iVolNum && ViewPort == m_iViewPort) {
        return true;
    }
    return false;
}

// Starts the trigger's sound if it isn't playing yet, else sets its volume. Crowd sounds go through the crowd's own
// bank; a swap trigger only plays in the followed rider's view, once its bank has loaded.
void cWorldTriggerInstance::Update()
{
    if (m_iAudioHandle == -1) {
        if (CrowdTrigger(m_eAudioTrigger)) {
            int bank;
            int patch;
            if (!TriggerToPatch(m_eAudioTrigger, bank, patch, m_iViewPort)) {
                Reset();
                return;
            }
            m_bCrowdTrigger = true;
            gpBXAudio->CROWD_Open();
            gpBXAudio->OPTS_Vol(static_cast<int>(m_fVolume * 127.0f));
            gpBXAudio->OPTS_VolControl(gpBXAudio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
            if (m_bPositional) {
                gpBXAudio->OPTS_Position(&m_vPosition);
                gpBXAudio->OPTS_ExternalVol(true);
                gpBXAudio->OPTS_CloseOnEnd(false);
            }
            gpBXAudio->OPTS_Viewport(m_iViewPort);
            m_iAudioHandle = gpBXAudio->CROWD_Play(patch);
        } else {
            int bank;
            int patch;
            if (gpBXAudio->Triggers.PlayingTriggerInstance(m_iObjectRef, m_iVolNum, this)) {
                Reset();
                return;
            }
            if (!TriggerToPatch(m_eAudioTrigger, bank, patch, m_iViewPort)) {
                Reset();
                return;
            }
            int status = -1;
            m_bCrowdTrigger = false;
            if (bank == SOUND_BANK_SWAP) {
                // ONLINE: one view, which follows the player.
                if (gpBXAudio->Triggers.SwapTriggerPlaying(m_eAudioTrigger)) {
                    Reset();
                    return;
                }
                if (m_iSwapBank == -1 && !FindSwapBank(m_eAudioTrigger, m_iSwapBank)) {
                    Reset();
                    return;
                }
                status = gpBXAudio->LoadAmbienceBank(m_iSwapBank);
            }
            if (!gpBXAudio->Triggers.AfterCollisionTrigger(m_eAudioTrigger) ||
                gpBXAudio->Triggers.ObjectHit(m_iObjectRef)) {
                if (bank != SOUND_BANK_SWAP || status == 1) {
                    gpBXAudio->SFX_Begin(bank, patch);
                    gpBXAudio->OPTS_Vol(static_cast<int>(m_fVolume * 127.0f));
                    gpBXAudio->OPTS_VolControl(gpBXAudio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
                    if (m_bPositional) {
                        gpBXAudio->OPTS_Position(&m_vPosition);
                        gpBXAudio->OPTS_ExternalVol(true);
                        gpBXAudio->OPTS_CloseOnEnd(false);
                    }
                    m_iAudioHandle = gpBXAudio->SFX_End();
                }
            } else {
                Reset();
            }
        }
    } else if (m_bCrowdTrigger) {
        gpBXAudio->CROWD_SetVolume(m_iAudioHandle, static_cast<int>(m_fVolume * 127.0f));
    } else {
        cBankMonitorInstance* instance = gpBXAudio->BANKMONITOR_GetHandle(m_iAudioHandle, MONITOR_BANK);
        if (instance) {
            instance->mBaseVol = static_cast<int>(m_fVolume * 127.0f);
        }
    }
}

// Fades the trigger's sound out (crowd sounds have their own stop) and forgets it.
void cWorldTriggerInstance::Stop()
{
    if (m_bCrowdTrigger) {
        gpBXAudio->CROWD_Stop(m_iAudioHandle, 0.25f);
    } else {
        gpBXAudio->BANKMONITOR_StopHandle(m_iAudioHandle, 0.25f, MONITOR_BANK);
    }
    m_iAudioHandle = -1;
    m_iSwapBank = -1;
}

int cWorldTriggerInstance::TriggerToPatch(int trigger, int& bank, int& patch, int viewport)
{
    return gpBXAudio->Triggers.TriggerToPatch(trigger, bank, patch, viewport);
}

bool cWorldTriggerInstance::CrowdTrigger(int trigger)
{
    return trigger >= AUDIO_TRIGGER_CROWD_0 && trigger <= AUDIO_TRIGGER_CROWD_2;
}

// ONLINE: FindSwapBank's list, apart from it.
const char* cWorldTriggerManager::SwapBankPath(int trigger, bool firstTrafficLoop)
{
    switch (trigger) {
    case AUDIO_TRIGGER_DYNKICKER1: return "|data\\audio\\Dynkicker1.bnk";
    case AUDIO_TRIGGER_DYNKICKER2: return "|data\\audio\\Dynkicker2.bnk";
    case AUDIO_TRIGGER_GO_GO1: return "|data\\audio\\GoGo1.bnk";
    case AUDIO_TRIGGER_GO_GO2: return "|data\\audio\\GoGo2.bnk";
    case AUDIO_TRIGGER_GRAVELPIT: return "|data\\audio\\Gravelpit.bnk";
    case AUDIO_TRIGGER_HELICOPTER2: return "|data\\audio\\Helicopter2.bnk";
    case AUDIO_TRIGGER_MEGAPLEXFAN: return "|data\\audio\\Megaplexfan.bnk";
    case AUDIO_TRIGGER_MOVINGRAMP: return "|data\\audio\\Movingramp.bnk";
    case AUDIO_TRIGGER_OCTOCAR1: return "|data\\audio\\Octocar1.bnk";
    case AUDIO_TRIGGER_RIVER: return "|data\\audio\\River.bnk";
    case AUDIO_TRIGGER_RIVER_SMALL: return "|data\\audio\\RiverSmall.bnk";
    case AUDIO_TRIGGER_SNOWMACHINE: return "|data\\audio\\Snowmachine.bnk";
    case AUDIO_TRIGGER_SNOWMACHINEMIST: return "|data\\audio\\Snowmachinemist.bnk";
    case AUDIO_TRIGGER_SNOWCAT: return "|data\\audio\\Snowcat.bnk";
    case AUDIO_TRIGGER_STEAM1: return "|data\\audio\\Steam1.bnk";
    case AUDIO_TRIGGER_STEAM2: return "|data\\audio\\Steam2.bnk";
    case AUDIO_TRIGGER_TRUCKIDLE: return "|data\\audio\\Truckidle.bnk";
    case AUDIO_TRIGGER_BIRDS1: return "|data\\audio\\Birds1.bnk";
    case AUDIO_TRIGGER_COWBELL: return "|data\\audio\\Cowbell.bnk";
    case AUDIO_TRIGGER_COWBELLS_WOO: return "|data\\audio\\CowbellsWoo.bnk";
    case AUDIO_TRIGGER_DOG1: return "|data\\audio\\Dog1.bnk";
    case AUDIO_TRIGGER_TUNNEL1: return "|data\\audio\\Tunnel1.bnk";
    case AUDIO_TRIGGER_WOO1: return "|data\\audio\\Woo1.bnk";
    case AUDIO_TRIGGER_WOO2: return "|data\\audio\\Woo2.bnk";
    case AUDIO_TRIGGER_BIRD_CROWS: return "|data\\audio\\Bird_Crows.bnk";
    case AUDIO_TRIGGER_BIRD_EAGLE: return "|data\\audio\\Bird_Eagle.bnk";
    case AUDIO_TRIGGER_BIRD_FLAP: return "|data\\audio\\Bird_Flap.bnk";
    case AUDIO_TRIGGER_BIRD_OWL: return "|data\\audio\\Bird_Owl.bnk";
    case AUDIO_TRIGGER_BIRD_WOODPECKER: return "|data\\audio\\Bird_Woodpecker.bnk";
    case AUDIO_TRIGGER_COYOTE: return "|data\\audio\\Coyote.bnk";
    case AUDIO_TRIGGER_WIND1: return "|data\\audio\\Wind1.bnk";
    case AUDIO_TRIGGER_WIND2: return "|data\\audio\\Wind2.bnk";
    case AUDIO_TRIGGER_WOLF: return "|data\\audio\\Wolf.bnk";
    case AUDIO_TRIGGER_PLANE_FAR: return "|data\\audio\\Plane_Far.bnk";
    case AUDIO_TRIGGER_BIRDS_SUMMER: return "|data\\audio\\Birds_Summer.bnk";
    case AUDIO_TRIGGER_BIRDS_VULTURE: return "|data\\audio\\Birds_Vulture.bnk";
    case AUDIO_TRIGGER_BIRDS_TROPICAL: return "|data\\audio\\Birds_Tropical.bnk";
    case AUDIO_TRIGGER_BOAT: return "|data\\audio\\Boat.bnk";
    case AUDIO_TRIGGER_TV1: return "|data\\audio\\TV1.bnk";
    case AUDIO_TRIGGER_TV2: return "|data\\audio\\TV2.bnk";
    case AUDIO_TRIGGER_TV3: return "|data\\audio\\TV3.bnk";
    case AUDIO_TRIGGER_TV4: return "|data\\audio\\TV4.bnk";
    case AUDIO_TRIGGER_DOG2: return "|data\\audio\\Dog2.bnk";
    case AUDIO_TRIGGER_PARKADE: return "|data\\audio\\Parkade.bnk";
    case AUDIO_TRIGGER_MINE_SHAFT: return "|data\\audio\\MineShaft.bnk";
    case AUDIO_TRIGGER_RATTLE_SNAKE: return "|data\\audio\\RattleSnake.bnk";
    case AUDIO_TRIGGER_SEAGULLS1: return "|data\\audio\\Seagulls1.bnk";
    case AUDIO_TRIGGER_SEAGULLS2: return "|data\\audio\\Seagulls2.bnk";
    case AUDIO_TRIGGER_PENGUINS: return "|data\\audio\\Penguins.bnk";
    case AUDIO_TRIGGER_BIRDS_NIGHTINGALE: return "|data\\audio\\Birds_Nightingale.bnk";
    case AUDIO_TRIGGER_DOG3: return "|data\\audio\\Dog3.bnk";
    case AUDIO_TRIGGER_BIRDS_HAWK: return "|data\\audio\\Birds_Hawk.bnk";
    case AUDIO_TRIGGER_BIRDS_LARK: return "|data\\audio\\Birds_Lark.bnk";
    case AUDIO_TRIGGER_BIRDS_PIGEON: return "|data\\audio\\Birds_Pigeon.bnk";
    case AUDIO_TRIGGER_BIRDS_FALCON: return "|data\\audio\\Birds_Falcon.bnk";
    case AUDIO_TRIGGER_BIRDS_WOODPECKER2: return "|data\\audio\\Birds_Woodpecker2.bnk";
    case AUDIO_TRIGGER_BIRDS_SPARROW: return "|data\\audio\\Birds_Sparrow.bnk";
    case AUDIO_TRIGGER_BIRD_CROWS2: return "|data\\audio\\Bird_Crows2.bnk";
    case AUDIO_TRIGGER_BIRD_CROWS3: return "|data\\audio\\Bird_Crows3.bnk";
    case AUDIO_TRIGGER_BIRD_EAGLE2: return "|data\\audio\\Bird_Eagle2.bnk";
    case AUDIO_TRIGGER_BIRD_EAGLE3: return "|data\\audio\\Bird_Eagle3.bnk";
    case AUDIO_TRIGGER_SKY_TRAIN_OUTDOORS: return "|data\\audio\\SkyTrain_Outdoors.bnk";
    case AUDIO_TRIGGER_SKY_TRAIN_STATION: return "|data\\audio\\SkyTrainStation.bnk";
    case AUDIO_TRIGGER_MALL: return "|data\\audio\\Mall.bnk";
    case AUDIO_TRIGGER_SEWER: return "|data\\audio\\Sewer.bnk";
    case AUDIO_TRIGGER_OFFICE: return "|data\\audio\\Office.bnk";
    case AUDIO_TRIGGER_PORT: return "|data\\audio\\Port.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_1: return "|data\\audio\\Alleyway_1.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_2: return "|data\\audio\\Alleyway_2.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_3: return "|data\\audio\\Alleyway_3.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_4: return "|data\\audio\\Alleyway_4.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_5: return "|data\\audio\\Alleyway_5.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_6: return "|data\\audio\\Alleyway_6.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_7: return "|data\\audio\\Alleyway_7.bnk";
    case AUDIO_TRIGGER_ALLEYWAY_8: return "|data\\audio\\Alleyway_8.bnk";
    case AUDIO_TRIGGER_ELECTRIC_ROOF: return "|data\\audio\\ElectricRoof.bnk";
    case AUDIO_TRIGGER_ELECTRIC_ROOF2: return "|data\\audio\\ElectricRoof2.bnk";
    case AUDIO_TRIGGER_MAGNETIC_TURBO_DONUT: return "|data\\audio\\Magnetic_Turbo_Donut.bnk";
    case AUDIO_TRIGGER_SUPER_CONDUCTING_COLLIDER: return "|data\\audio\\Super_Conducting_Collider.bnk";
    case AUDIO_TRIGGER_COP_CAR: return "|data\\audio\\CopCar.bnk";
    case AUDIO_TRIGGER_WATERFALL: return "|data\\audio\\Waterfall.bnk";
    case AUDIO_TRIGGER_CONSTRUCTION1: return "|data\\audio\\Construction1.bnk";
    case AUDIO_TRIGGER_CONSTRUCTION2: return "|data\\audio\\Construction2.bnk";
    case AUDIO_TRIGGER_UFO: return "|data\\audio\\UFO.bnk";
    case AUDIO_TRIGGER_TRAFFIC_A:
    case AUDIO_TRIGGER_TRAFFIC_B:
        return firstTrafficLoop ? "|data\\audio\\Trafficloop.bnk" : "|data\\audio\\Traffic_Loop2.bnk";
    default: return 0;
    }
}

// Starts loading the bank a swap trigger plays and gives its handle. AUDIO_TRIGGER_CHANT picks a random chant
// bank: the first riders' character has its own, the rest share the general ones.
bool cWorldTriggerInstance::FindSwapBank(int trigger, int& swapBank)
{
    const char* path = cWorldTriggerManager::SwapBankPath(trigger, trigger == AUDIO_TRIGGER_TRAFFIC_A
                                                                       ? gpBXAudio->Triggers.FirstTrafficLoopA
                                                                       : gpBXAudio->Triggers.FirstTrafficLoopB);
    if (trigger == AUDIO_TRIGGER_CHANT) {
        // ONLINE: always a general one. The riders' own are for the game's twelve riders, by their place in the race.
        int count = ps2_min(gpBXAudio->Triggers.NumGenChantBanks, static_cast<int>(MAX_CHANT_BANKS));
        if (count <= 0) {
            swapBank = -1;
            return false;
        }
        int index = (gpBXAudio->SndRand() & 0x7FFF) * count / 0x7FFF;
        path = gpBXAudio->Triggers.ChantBank[GENERAL_CHANTS][ps2_min(index, count - 1)];
    }
    if (!path) {
        swapBank = -1;
        return false;
    }
    swapBank = gpBXAudio->FindBank(path);
    return swapBank != -1; // ONLINE: the game goes on with a bank that isn't there
}

void cWorldTriggerInstance::Reset()
{
    m_bInUse = false;
    m_bTouch = false;
    m_iAudioHandle = -1;
    m_iSwapBank = -1;
}

cWorldTriggerManager::cWorldTriggerManager()
{
    mNumHitObjects = 0;
    mLastHitObject = -1;
    mLastHitObjectChecked = -1;
    mLastHitObjectResult = false;
    mMonitorTriggers = true;
    FirstTrafficLoopA = 1;
    FirstTrafficLoopB = 1;
}

cWorldTriggerManager::~cWorldTriggerManager()
{
}

cWorldTriggerInstance* cWorldTriggerManager::GetFreeInstance()
{
    for (int i = 0; i < NUM_WORLD_TRIGGERS; i++) {
        if (!m_aWorldTriggerInstances[i].m_bInUse) {
            return &m_aWorldTriggerInstances[i];
        }
    }
    return 0;
}

cWorldTriggerInstance* cWorldTriggerManager::GetTriggerInstance(int ObjectRef, int VolNum, int ViewPort)
{
    for (int i = 0; i < NUM_WORLD_TRIGGERS; i++) {
        if (m_aWorldTriggerInstances[i].m_bInUse
            && m_aWorldTriggerInstances[i].SameTriggerInstance(ObjectRef, VolNum, ViewPort)) {
            return &m_aWorldTriggerInstances[i];
        }
    }
    return 0;
}

// Keeps the trigger's sound instance up to date, starting one for a new trigger.
void cWorldTriggerManager::HandleTrigger(int ObjectRef, int VolNum, int ViewPort, int AudioTrigger, float Volume,
                                         bool Positional, t3Vector Position)
{
    if (mMonitorTriggers) {
        cWorldTriggerInstance* instance = GetTriggerInstance(ObjectRef, VolNum, ViewPort);
        if (instance == 0) {
            t4Vector start;
            start = t4Vector(Position.Vector.X, Position.Vector.Y, Position.Vector.Z, 1.0f);
            instance = GetFreeInstance();
            if (instance == 0) { // ONLINE: the last ones aren't heard
                return;
            }
            instance->m_bInUse = true;
            instance->m_iObjectRef = ObjectRef;
            instance->m_iVolNum = VolNum;
            instance->m_iViewPort = ViewPort;
            instance->m_eAudioTrigger = AudioTrigger;
            instance->m_fVolume = Volume;
            instance->m_bPositional = Positional;
            instance->m_vPosition = start;
        } else {
            instance->m_fVolume = Volume;
        }
        instance->Touch(true);
    }
}

// Updates the triggers touched this frame; the others are released.
void cWorldTriggerManager::Update()
{
    for (int i = 0; i < NUM_WORLD_TRIGGERS; i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true) {
            if (!m_aWorldTriggerInstances[i].Touched()) {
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
    for (int i = 0; i < NUM_WORLD_TRIGGERS; i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true) {
            m_aWorldTriggerInstances[i].SetInUse(false);
            m_aWorldTriggerInstances[i].Stop();
        }
    }
}

// Stops every instance playing an audio trigger.
void cWorldTriggerManager::StopTrigger(int audioTrigger)
{
    for (int i = 0; i < NUM_WORLD_TRIGGERS; i++) {
        if (m_aWorldTriggerInstances[i].m_bInUse == true
            && m_aWorldTriggerInstances[i].m_eAudioTrigger == audioTrigger) {
            m_aWorldTriggerInstances[i].m_bInUse = false;
            m_aWorldTriggerInstances[i].Stop();
        }
    }
}

int cWorldTriggerManager::HandleCollision(int Inst, int AudioTrigger, const t4Vector* Rider, int Vol)
{
    if (Inst) {
        if (Inst != mLastHitObject) {
            if (HasAfterCollisionTrigger(Inst)) {
                AddHitObject(Inst);
            }
        }
        mLastHitObject = Inst;
    }
    int bank;
    int patch;
    if (TriggerToPatch(AudioTrigger, bank, patch, 1)) {
        gpBXAudio->SFX_Begin(bank, patch);
        gpBXAudio->OPTS_Vol(Vol);
        gpBXAudio->OPTS_VolControl(gpBXAudio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        if (Rider) {
            gpBXAudio->OPTS_Position(Rider);
            gpBXAudio->OPTS_StaticPos();
        }
        return gpBXAudio->SFX_End();
    }
    return -1;
}

// Gives the bank and the patch a trigger plays: swap triggers and crowd sounds have a bank of their own, the others
// play a patch of the track's bank. viewport is not used.
bool cWorldTriggerManager::TriggerToPatch(int trigger, int& bank, int& patch, int viewport)
{
    if (SwapTrigger(trigger)) {
        bank = SOUND_BANK_SWAP;
        patch = 0;
        return true;
    }
    bank = SOUND_BANK_TRACK;
    patch = -1; // ONLINE: for a trigger the game doesn't know
    // Of the triggers that are numbers here, 19, 25, 44, 45, 46, 51 and 77 are on objects of many kinds and 68 is on a
    // single floodlight. No course uses the others.
    switch (trigger) {
    case 2: patch = 34; break;
    case 3: patch = 2; break;
    case AUDIO_TRIGGER_WOOD_POLE: patch = 48; break;
    case AUDIO_TRIGGER_DIRECTION_SIGN: patch = 1; break;
    case AUDIO_TRIGGER_ROCK: patch = 32; break;
    case AUDIO_TRIGGER_TREE_LEAVES: patch = 50; break;
    case AUDIO_TRIGGER_BUILDING: patch = 41; break;
    case 9: patch = 48; break;
    case AUDIO_TRIGGER_PINBALL_BUMPER: patch = 49; break;
    case AUDIO_TRIGGER_CAR: patch = 33; break;
    case AUDIO_TRIGGER_TREE_BRANCHES: patch = 51; break;
    case AUDIO_TRIGGER_SNOW_GHOST: patch = 53; break;
    case 14: patch = 54; break;
    case 15: patch = 51; break;
    case AUDIO_TRIGGER_CAR_AFTER_HIT: patch = 35; break;
    case 17: patch = 37; break;
    case AUDIO_TRIGGER_FENCE: patch = 19; break;
    case 19: patch = 40; break;
    case AUDIO_TRIGGER_CONVEYOR: patch = 53; break;
    case 21: patch = 53; break;
    case 22: patch = 52; break;
    case AUDIO_TRIGGER_LIGHT: patch = 22; break;
    case 24: patch = 24; break;
    case 25: patch = 18; break;
    case AUDIO_TRIGGER_BALLOON_ANIMAL: patch = 83; break;
    case 27: patch = 70; break;
    case AUDIO_TRIGGER_HYDRANT_AFTER_HIT: patch = 24; break;
    case 29: patch = 81; break;
    case AUDIO_TRIGGER_FLAG: patch = 3; break;
    case AUDIO_TRIGGER_METAL_RAIL: patch = 16; break;
    case 32: patch = 82; break;
    case AUDIO_TRIGGER_PINBALL_FLIPPER: patch = 50; break;
    case AUDIO_TRIGGER_BREAKING_WALL: patch = 25; break;
    case 35: patch = 58; break;
    case AUDIO_TRIGGER_ICICLE: patch = 79; break;
    case AUDIO_TRIGGER_ICE_ROCK: patch = 50; break;
    case AUDIO_TRIGGER_IRIS_BUTTON: patch = 97; break;
    case AUDIO_TRIGGER_CRASH_BAG: patch = 17; break;
    case AUDIO_TRIGGER_GREEN_SIGN: patch = 23; break;
    case 41: patch = 96; break;
    case 42: patch = 97; break;
    case AUDIO_TRIGGER_CONVEYOR_BOOST: patch = 51; break;
    case 44: patch = 21; break;
    case 45: patch = 20; break;
    case 46: patch = 22; break;
    case 47: patch = 45; break;
    case 48: patch = 48; break;
    case 49: patch = 49; break;
    case 50: patch = 42; break;
    case 51: patch = 56; break;
    case AUDIO_TRIGGER_PENGUIN_HIT: patch = 51; break;
    case 53: patch = 54; break;
    case 54: patch = 96; break;
    case 55: patch = 19; break;
    case AUDIO_TRIGGER_GLASS_WALL: patch = 71; break;
    case AUDIO_TRIGGER_POLICE_CAR_AFTER_HIT: patch = 36; break;
    case AUDIO_TRIGGER_PYLON: patch = 0; break;
    case 59: patch = 43; break;
    case 60: patch = 33; break;
    case 61: patch = 35; break;
    case AUDIO_TRIGGER_BLUE_ICE_ROCK: patch = 33; break;
    case AUDIO_TRIGGER_GLASS_PANE: patch = 64; break;
    case AUDIO_TRIGGER_SPEAKER: patch = 23; break;
    case AUDIO_TRIGGER_SPINNER: patch = 55; break;
    case AUDIO_TRIGGER_WATER: patch = 65; break;
    case 67: patch = 112; break;
    case 68: patch = 38; break;
    case 69: patch = 96; break;
    case 70: patch = 1; break;
    case 71: patch = 34; break;
    case AUDIO_TRIGGER_TREE_TRUNK: patch = 49; break;
    case 73: patch = 49; break;
    case AUDIO_TRIGGER_TREE_BACKDROP: patch = 52; break;
    case 75: patch = 52; break;
    case 76: patch = 57; break;
    case 77: patch = 54; break;
    case AUDIO_TRIGGER_WOOD_PLANKS: patch = 53; break;
    case AUDIO_TRIGGER_CROWD_0:
        bank = SOUND_BANK_CROWD;
        patch = 0;
        break;
    case AUDIO_TRIGGER_CROWD_1:
        bank = SOUND_BANK_CROWD;
        patch = 1;
        break;
    case AUDIO_TRIGGER_CROWD_2:
        bank = SOUND_BANK_CROWD;
        patch = 2;
        break;
    case 148: patch = 6; break;
    case AUDIO_TRIGGER_CHUTE_RING: patch = 7; break;
    case 150: patch = 8; break;
    case AUDIO_TRIGGER_EXHAUST_FAN: patch = 9; break;
    case AUDIO_TRIGGER_GARBAGE_CAN: patch = 115; break;
    case AUDIO_TRIGGER_NEWS_BOX: patch = 116; break;
    case AUDIO_TRIGGER_SHOP_SIGN: patch = 117; break;
    case AUDIO_TRIGGER_DUMPSTER: patch = 118; break;
    case 156: patch = 119; break;
    case 157: patch = 120; break;
    case AUDIO_TRIGGER_AIR_VENT: patch = 121; break;
    case AUDIO_TRIGGER_BUMPER_BUTTON: patch = 10; break;
    case AUDIO_TRIGGER_FLIPPER_BUTTON: patch = 11; break;
    case AUDIO_TRIGGER_ENTRANCE_OR_FAN_BUTTON: patch = 12; break;
    case 182: patch = 13; break;
    }
    return true;
}

// Whether an instance that has loaded a swap bank plays another trigger than the given one.
bool cWorldTriggerManager::SwapTriggerPlaying(int OtherThan)
{
    for (int i = 0; i < NUM_WORLD_TRIGGERS; i++) {
        if (m_aWorldTriggerInstances[i].InUse() == true && m_aWorldTriggerInstances[i].m_iSwapBank != -1
            && m_aWorldTriggerInstances[i].GetAudioTrigger() != OtherThan) {
            return true;
        }
    }
    return false;
}

// Whether another instance than the skipped one is in use for the same object and volume.
bool cWorldTriggerManager::PlayingTriggerInstance(int ObjectRef, int VolNum, cWorldTriggerInstance* Inst)
{
    for (int i = 0; i < NUM_WORLD_TRIGGERS; i++) {
        if (m_aWorldTriggerInstances[i].m_bInUse == true && &m_aWorldTriggerInstances[i] != Inst
            && m_aWorldTriggerInstances[i].m_iObjectRef == ObjectRef
            && m_aWorldTriggerInstances[i].m_iVolNum == VolNum) {
            return true;
        }
    }
    return false;
}

// Reads the chant bank file: the numbers of banks (COUNT) and, in GLOBAL, the names of each character's banks, which
// the file gives as MAC1, MAC2, ..., MOBY1, ... ONLINE: only the general ones.
void cWorldTriggerManager::LoadChantBanks(const char* text, int size)
{
    FileParser parser(text, size);
    NumCharChantBanks = 0;
    NumGenChantBanks = 0;
    if (parser.FindSection("COUNT")) {
        while (!parser.IsEOF()) {
            parser.GetName();
            parser.AssignInt("CHARCHANTBANKS", &NumCharChantBanks);
            parser.AssignInt("GENCHANTBANKS", &NumGenChantBanks);
        }
    }
    if (parser.FindSection("GLOBAL")) {
        while (!parser.IsEOF()) {
            parser.GetName();
            for (int i = 0; i < MAX_CHANT_BANKS; i++) {
                char key[16];
                snprintf(key, sizeof(key), "GENERAL%d", i + 1);
                if (parser.AssignString(key, ChantBank[GENERAL_CHANTS][i], sizeof(ChantBank[GENERAL_CHANTS][i]))) {
                    break;
                }
            }
        }
    }
}

// Whether any of the object's four volume triggers waits for the object to be hit.
bool cWorldTriggerManager::HasAfterCollisionTrigger(int pInst)
{
    int triggers[4];
    GetAudioVolumeTriggers(0, pInst, triggers[0], triggers[1], triggers[2], triggers[3]);
    if (AfterCollisionTrigger(triggers[0])) {
        return true;
    }
    if (AfterCollisionTrigger(triggers[1])) {
        return true;
    }
    if (AfterCollisionTrigger(triggers[2])) {
        return true;
    }
    return AfterCollisionTrigger(triggers[3]);
}

// Whether a trigger waits for its object to be hit: three triggers do.
int cWorldTriggerManager::AfterCollisionTrigger(int trigger)
{
    if (trigger == AUDIO_TRIGGER_HYDRANT_AFTER_HIT || trigger == AUDIO_TRIGGER_CAR_AFTER_HIT ||
        trigger == AUDIO_TRIGGER_POLICE_CAR_AFTER_HIT) {
        return true;
    }
    return false;
}

// Whether an object has been hit. The last answer is cached.
bool cWorldTriggerManager::ObjectHit(int Inst)
{
    if (Inst == mLastHitObjectChecked) {
        return mLastHitObjectResult;
    }
    mLastHitObjectChecked = Inst;
    for (int i = mNumHitObjects - 1; i >= 0; i--) {
        if (mHitObjects[i] == Inst) {
            mLastHitObjectResult = true;
            return true;
        }
    }
    mLastHitObjectResult = false;
    return false;
}

// Remembers an object that has been hit (once; the list holds 200).
void cWorldTriggerManager::AddHitObject(int Inst)
{
    if (!ObjectHit(Inst)) {
        if (mNumHitObjects < MAX_HIT_OBJECTS) {
            mHitObjects[mNumHitObjects] = Inst;
            mNumHitObjects++;
        }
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
    mNumHitObjects = 0;
    mLastHitObject = -1;
    mLastHitObjectChecked = -1;
    mLastHitObjectResult = false;
    FirstTrafficLoopA = 1;
    FirstTrafficLoopB = 1;
}

// Whether a trigger swaps a sound bank.
bool cWorldTriggerManager::SwapTrigger(int trigger)
{
    if ((trigger >= AUDIO_TRIGGER_DYNKICKER1 && trigger <= AUDIO_TRIGGER_TRUCKIDLE) ||
        (trigger >= AUDIO_TRIGGER_BIRDS1 && trigger <= AUDIO_TRIGGER_BIRD_EAGLE3) ||
        (trigger >= AUDIO_TRIGGER_SKY_TRAIN_OUTDOORS && trigger <= AUDIO_TRIGGER_WATERFALL) ||
        (trigger >= AUDIO_TRIGGER_CONSTRUCTION1 && trigger <= AUDIO_TRIGGER_UFO) || ChantTrigger(trigger)) {
        return true;
    }
    return false;
}

bool cWorldTriggerManager::ChantTrigger(int trigger)
{
    return trigger == AUDIO_TRIGGER_CHANT;
}

void cWorldTriggerManager::MonitorTriggers(bool monitor, bool delayed)
{
    if (!monitor || !delayed) {
        mMonitorTriggers = monitor;
    } else {
        mMonitorTriggers = true; // ONLINE: at once
    }
}

} // namespace ssx::online::tricky::game
