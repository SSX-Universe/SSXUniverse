#include "sound/ssxaudio.h"

#include "eamath.h"

#include <random>
#include <string.h>

namespace ssx::online::ssx3::game {

cSoundWorld* SoundWorld = 0;
cWorldTriggerManager* gWorldTriggerManager = 0;

// sound/ssxSFX.cpp: the bank starts loading, and the trigger asks again until it is there.
int cSSXAudio::LoadTriggerBank(char* name, int& bank)
{
    bank = 3;
    if (strcmp(name, mUsedBank) == 0) {
        return 1;
    }
    mUsedBank[0] = 0;
    if (!SoundWorld->Library->BANK_LoadNamed(bank, name)) {
        return -1;
    }
    strncpy(mUsedBank, name, sizeof(mUsedBank) - 1);
    return 1;
}

// What each player hears is their own, so this may be left to chance.
int cSSXAudio::SndRand()
{
    static thread_local std::minstd_rand random(std::random_device{}());
    return static_cast<int>(random() & 0x7FFFFFFF);
}

// Each control at 10 of 11, as the game starts with (SetPreset(0)), on the mountain.
cSSXAudio::cSSXAudio()
{
    for (int i = 0; i < keVolumeControl_Num; i++) {
        SetCurrVolume(static_cast<eVolumeControl>(i), 10.0f / 11.0f);
    }
    InitSoundLevels(1);
}

cSSXAudio::~cSSXAudio()
{
    if (mSpeechInstance) {
        SPEECH_Deinit();
        SPEECH_End();
    }
    CROWD_Free();
    if (gpCrowdSys == this) gpCrowdSys = 0;
}

void cSSXAudio::Call(eSoundCallback callback, cBankMonitorInstance* instance, float value)
{
    switch (callback) {
    case kCB_HandleWind: return HandleWind(instance, value);
    case kCB_HandleChatter: return HandleChatter(instance, value);
    case kCB_HandleGlide: return HandleGlide(instance, value);
    case kCB_HandleAIGlide: return HandleAIGlide(instance, value);
    case kCB_HandleCarve: return HandleCarve(instance, value);
    case kCB_HandleWipeoutSlide: return HandleWipeoutSlide(instance, value);
    case kCB_HandleWipeoutTumble: return HandleWipeoutTumble(instance, value);
    case kCB_HandleAvalanche: return HandleAvalanche(instance, value);
    case kCB_UpdateSwellCallback: return UpdateSwellCallback(instance, value);
    default: return;
    }
}

int cSSXAudio::Call(eSoundCallback callback, cMonitorInstance* instance)
{
    switch (callback) {
    case kCB_Play2DCallback: return Play2DCallback(instance);
    case kCB_Play2DCallbackWithPitchMult: return Play2DCallbackWithPitchMult(instance);
    case kCB_TurboUseCheck: return TurboUseCheck(instance);
    case kCB_TryStartRandomSong: return TryStartRandomSong(instance);
    case kCB_MusicRequestCallback: return MusicRequestCallback(instance);
    case kCB_DJIntroCallback: return DJIntroCallback(instance);
    default: return 1;
    }
}

// ---- sound/musicsys.cpp, what isn't as it was

void cMusicStream::Start(int)
{
    if (Unknown48 == 0 && Unknown54 != 0) {
        float volume = Unknown40 * 0.01f * mPathLevel;
        if (Unknown3C) {
            volume *= *Unknown3C;
        }
        volume *= gMusicScaling;
        SoundWorld->Library->SongVolume(static_cast<int>(EA::Math::fMax(EA::Math::fMin(volume, 127.0f), 0.0f)));
    }
}

void cMusicSys::MUSIC_Play(const char*, float* volControl)
{
    MUSIC_Resume();
    delete mSongInstance;
    mSongInstance = new cMusicStream;
    mSongInstance->mPathLevel = mSongs[CurrentSong].mPathLevel;
    mSongInstance->mDuckToLoops = mSongs[CurrentSong].mDuckToLoops;
    mSongInstance->Unknown3C = volControl;
    SoundWorld->Library->SongStart(CurrentSong);
    Unknown41C = -1;
    mSongPlaying = 1;
    MUSIC_Update();
}

int cMusicSys::MUSIC_StartLoopBank()
{
    if (!mSongInstance) {
        return 0;
    }
    mSongInstance->Unknown4C = 1;
    return SoundWorld->Library->SongLoops();
}

void cMusicSys::MUSIC_Update()
{
    if (mSongInstance) {
        mSongInstance->Start(0);
    }
}

void cMusicSys::MUSIC_Resume()
{
    if (mSongInstance) {
        mSongInstance->Resume();
    }
}

} // namespace ssx::online::ssx3::game
