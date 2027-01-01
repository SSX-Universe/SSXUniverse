// Copied from SSX 3 (the decomp's src/sound/ssxMusic.cpp).
#include "sound/ssxaudio.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

cSoundRider* cSSXAudio::GetMusicRider()
{
    return SoundWorld->Watched > 0 && SoundWorld->Watched < SoundWorld->getNumRiders() ? SoundWorld->getRider(SoundWorld->Watched) : GetFocusRider(-1);
}

// Updates the wind and the music for the focus rider's air time, every frame (devvy: UpdateAirTimeVolume). The air
// time is the predictor's total for a finished prediction, kept while gLongJumpPredicted (a long jump is on) is set. Above
// 4 s with the song ducking to loops (and no big-air, halfpipe or rider music event) the music follows too. Outside
// replays, above 2 s, the wind volume rises and the music volume falls with the jump's progress; the wind starts on
// the first such frame (and music event 7 with the overlay). When the long jump ends the wind stops (event 8 when the
// overlay was armed) and the music volume comes back.
void cSSXAudio::UpdateMusic()
{
    cSoundRider* rider = GetMusicRider();
    float airTime;
    if (rider->getMotionState() == MS_Air) {
        if (rider->getAirPredictor()->isSimDone()) {
            if (gLongJumpPredicted == 1) {
                airTime = Unknown6244;
            } else {
                airTime = rider->getAirPredictor()->TotalAirTime;
                Unknown6248 = 0.0f;
                Unknown6244 = airTime;
            }
            goto have;
        }
        if (gLongJumpPredicted == 1) {
            airTime = Unknown6244;
            goto have;
        }
    }
    airTime = 0.0f;
have:
    int play = 0;
    Unknown60A0 = *GetCurrAppliedVolumePtr(keVolumeControl_Music, 0);
    gLongJumpActive = gLongJumpPredicted;
    gLongJumpPredicted = 0;
    if (kMinFlightTime < airTime) {
        int duck = GetMusicSys()->MUSIC_GetDuckToLoops();
        if (duck == 1 && GetSongGroup() != 2 && GetSongGroup() != 3) {
            play = duck;
        }
    }
    if (2.0f < airTime) {
        gLongJumpPredicted = 1;
        float cur = rider->getAirPredictor()->CurAirTime;
        if (cur < Unknown6248) {
            cur = Unknown6248;
        }
        Unknown6248 = cur;
        float end;
        if (gLongJumpActive == 0) {
            end = (rider->getAirPredictor()->ApexTime - rider->getAirPredictor()->CurAirTime) * 0.5f;
            if (end < 0.5f) {
                end = 0.5f;
            }
            end = end + cur;
            Unknown624C = end;
        } else {
            end = Unknown624C;
        }
        float full = 127.0f;
        float inv = 1.0f / 127.0f;
        float volume = (1.0f - airTime * 0.8425197f * 0.5f) * full;
        volume = ps2_max((ps2_min(volume, full)), 20.0f);
        if (cur < end) {
            float ratio = cur / end;
            int max = 127;
            signed char level = static_cast<int>(EA::Math::fMax(EA::Math::fMin(full - ratio * 107.0f, full), 20.0f));
            if (play) {
                float music = *GetCurrAppliedVolumePtr(keVolumeControl_Music, 0);
                int aboveMin = level - 20;
                float overlay = static_cast<float>(max - aboveMin) * (music * inv);
                Unknown60A0 = overlay;
                GetMusicSys()->MUSIC_SetLoopVolume(static_cast<int>(overlay * 100.0f));
            }
            level = static_cast<int>(EA::Math::fMax(EA::Math::fMin(full - (full - volume) * ratio, full), volume));
            mWindVolume = static_cast<float>(max - level) * inv;
            if (play) {
                GetMusicSys()->MUSIC_SetVolume(level);
            }
        } else {
            mWindVolume = (full - volume) * inv;
            if (play) {
                GetMusicSys()->MUSIC_SetVolume(static_cast<int>(volume));
                float music = *GetCurrAppliedVolumePtr(keVolumeControl_Music, 0);
                Unknown60A0 = music;
                GetMusicSys()->MUSIC_SetLoopVolume(static_cast<int>(music * 100.0f));
            }
        }
        mWindVolume = mWindVolume * *GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0);
        if (gLongJumpActive == 0) {
            BeginWind();
            if (play) {
                if (GetMusicSys()->MUSIC_StartLoopBank()) {
                    GetMusicSys()->MUSIC_Event(7);
                }
            }
        }
        return;
    }
    if (gLongJumpActive == 1) {
        EndWind();
        if (GetMusicSys()->MUSIC_IsTransitioning()) {
            GetMusicSys()->MUSIC_Event(8);
            GetMusicSys()->MUSIC_ClearBeatMonitor();
        }
    }
    GetMusicSys()->MUSIC_SetVolume(127);
    GetMusicSys()->MUSIC_SetLoopVolume(static_cast<int>(Unknown60A0 * 100.0f));
}

// Starts the event's music with this event.
void cSSXAudio::StartEventMusic(int unknown1)
{
    mMusicZoneOwner = -1;
    mMusicZone = 0;
    mLastExitedMusicZone = 0;
    GetMusicSys()->MUSIC_Play(0, GetCurrAppliedVolumePtr(keVolumeControl_Music, 0));
    Unknown62A4 = CurrentSong;
    GetMusicSys()->MUSIC_SetLoopEnabled(1);
    GetMusicSys()->MUSIC_EventIfChanged(unknown1);
    ResetMusicLevel(GetMusicRider());
}

// Steps a random number of songs on, ending on another song than Unknown62A4 where it can.
void cSSXAudio::PickRandomSong()
{
    int previous = Unknown62A4;
    int numSongs = GetMusicSys()->mNumFESongs;
    GetMusicSys()->CurrentSong = (GetStreamSys()->SndRand() & 0x7FFF) * numSongs / 0x7FFFu;
    int steps = (GetStreamSys()->SndRand() & 0x7FFF) * 10 / 0x7FFFu + 1;
    const int byEvent = 1;
    for (int i = 0; i < steps; i++) {
        GetMusicSys()->MUSIC_NextSong(byEvent, GetSongGroup());
    }
    if (previous == GetMusicSys()->CurrentSong) {
        GetMusicSys()->MUSIC_NextSong(byEvent, GetSongGroup());
        if (previous == GetMusicSys()->CurrentSong) {
            GetMusicSys()->MUSIC_NextSong(0, 0);
        }
    }
}

// The song group for the current location.
int cSSXAudio::GetSongGroup()
{
    return SoundWorld->SongGroup;
}

// Ramps the music volume up, more slowly the higher the focus rider's character level.
void cSSXAudio::UpdateMusicFadeIn()
{
    if (static_cast<unsigned int>(GetMusicSys()->MUSIC_GetState() - 1) < 3) {
        GetMusicSys()->SetControl(0x7F);
        return;
    }
    if (Unknown6288 != 2) {
        Unknown6288 = 2;
        Unknown628C = 0;
    }
    cSoundRider* rider = GetMusicRider();
    int length = 0x320;
    int level = GetCharacterLevel(rider);
    if (level == 1) {
        length = 0x3E8;
    } else if (level == 2) {
        length = 0x4B0;
    }
    float fraction = static_cast<float>(Unknown628C) / static_cast<float>(length);
    if (Unknown628C < length) {
        Unknown628C++;
    } else {
        Unknown628C = length;
    }
    fraction = ps2_max((ps2_min(fraction, 1.0f)), 0.0f); // g++ min and max operators; fMin and fMax don't match here
    GetMusicSys()->SetControl(static_cast<int>(fraction * 127.0f));
}

// Reset the fade-in counter even at level zero. Return whether the rider is above level zero.
int cSSXAudio::ResetMusicLevel(cSoundRider* rider)
{
    int level = GetCharacterLevel(rider);
    int restart = level;
    if (level != 0) {
        restart = 1;
        level = 0;
    }
    Unknown628C = level;
    return restart;
}

void cSSXAudio::MUSIC_Event(int value)
{
    cMusicSys::MUSIC_Event(value);
    if (GetMusicSys()->MUSIC_GetState() == -1 && (value == 10 || value == 11 || value == 18)) {
        if (gLongJumpActive == 1) {
            GetMusicSys()->MUSIC_Event(8);
        }
        GetMusicSys()->mSongPlaying = 0;
    }
}

int cSSXAudio::MUSIC_EventIfChanged(int value)
{
    int result = cMusicSys::MUSIC_EventIfChanged(value);
    if (GetMusicSys()->MUSIC_GetState() == -1 && (value == 10 || value == 11 || value == 18)) {
        if (gLongJumpActive == 1) {
            GetMusicSys()->MUSIC_Event(8);
        }
        GetMusicSys()->mSongPlaying = 0;
    }
    return result;
}

// ---- The music zones that the course's world painter has

// The first rider in the zone owns it. ONLINE: there are no big challenges, and only this machine's player is heard.
void cSSXAudio::EnterMusicZone(int code, cSoundRider* rider)
{
    if (mMusicZone != code) {
        bool owner = false;
        if (mMusicZoneOwner == -1) {
            if (rider == GetMusicRider()) {
                owner = true;
                mMusicZoneOwner = 0;
            }
        } else {
            owner = rider == GetMusicRider();
        }
        if (owner) {
            if (mMusicZone) {
                GetMusicSys()->MUSIC_EventIfChanged(mMusicZone + 1);
            }
            mMusicZone = code;
            mLastExitedMusicZone = 0;
            GetMusicSys()->MUSIC_EventIfChanged(code);
        }
    }
}

void cSSXAudio::ExitMusicZone(int code, cSoundRider* rider)
{
    if (mLastExitedMusicZone != code) {
        if (mMusicZoneOwner != -1 && rider == GetMusicRider()) {
            if (mMusicZone == code) {
                mLastExitedMusicZone = code;
            } else {
                ReleaseMusicZone(rider);
            }
        }
    }
}

bool cSSXAudio::ReleaseMusicZone(cSoundRider* rider)
{
    bool released = false;
    if (rider == 0) {
        mMusicZoneOwner = -1;
        released = true;
    } else if (mMusicZoneOwner != -1 && rider == GetMusicRider()) {
        mMusicZoneOwner = -1;
        released = true;
    }
    if (released && mMusicZone) {
        GetMusicSys()->MUSIC_EventIfChanged(mMusicZone + 1);
        mMusicZone = 0;
        mLastExitedMusicZone = 0;
    }
    return released;
}

// ONLINE: what is for the mountain's radio (11 and 13 to 18) does nothing in an event.
void cSSXAudio::ReactToWPMusicEvent(cSoundRider* rider, int type, int value)
{
    int update = 1;
    switch (type) {
    case -1:
        if (mLastWPMusicType == 1 || mLastWPMusicType == 2) {
            update = ReleaseMusicZone(rider);
        }
        mRadioReady = 1;
        break;
    case 0:
        if (value == 0) {
            if (!mSongPlaying) {
                StartEventMusic(0);
            } else {
                GetMusicSys()->MUSIC_EventIfChanged(value);
            }
        } else if (value == 11 || (value >= 13 && value <= 18)) {
            if (SoundWorld->Freeride) {
                ReactToRadioEvent(value);
            }
        } else if (value == 42) {
            if (mLastWPMusicType != type || mLastWPMusicValue != value) {
                GetMusicSys()->MUSIC_Event(42);
            }
        } else {
            GetMusicSys()->MUSIC_EventIfChanged(value);
        }
        break;
    case 1:
        EnterMusicZone(value, rider);
        break;
    case 2:
        ExitMusicZone(value, rider);
        break;
    }
    if (update) {
        mLastWPMusicType = type;
        mLastWPMusicValue = value;
    }
}

// ---- The mountain's radio

int cSSXAudio::StartRandomSong(int unknown)
{
    int result = 0;
    if (!IsSpeechPlaying(10)) {
        if (!SoundWorld->DJ) {
            GetMusicSys()->MUSIC_FadeOut(2.0f);
        }
        GetMusicSys()->MUSIC_EventIfChanged(0x12);
        result = 1;
        PickRandomSong();
        GetStreamSys()->MONITOR_Create(0x7D0, kCB_MusicRequestCallback, 0, 1, 1, 0, 0);
        GetStreamSys()->MONITOR_Create(0x5DC, kCB_DJIntroCallback, 0, 3, GetMusicSys()->MUSIC_GetSongSEDValue(), 0, 0);
    } else if (unknown == 0) {
        GetStreamSys()->MONITOR_Create(0x64, kCB_TryStartRandomSong, 0, 0, 0, 0, 0);
    }
    return result;
}

int cSSXAudio::TryStartRandomSong(cMonitorInstance*)
{
    return StartRandomSong(1) != 0;
}

// ONLINE: UpdateMusicRequest's part, at once.
int cSSXAudio::MusicRequestCallback(cMonitorInstance*)
{
    StartEventMusic(0);
    return 1;
}

// ONLINE: without what only a career has (0, 7 and the first visits to a track).
int cSSXAudio::DJIntroCallback(cMonitorInstance* instance)
{
    if (instance->mData1 == 1 || instance->mData1 == 2) {
        GetSpeechSys()->SPEECH_Purge(0);
        if (instance->mData1 == 2) {
            PlayDJRadioBigIntro(0, 1);
        } else {
            PlayDJRadioBigIntro(1, 1);
        }
        GetSpeechSys()->SPEECH_Choose(0);
        mPlayDJBanter = 1;
    } else if (instance->mData1 == 3 || instance->mData1 == 4) {
        if (instance->mData2 != -1) {
            GetSpeechSys()->SPEECH_Purge(0);
            if (instance->mData1 == 4) {
                PlayDJRadioBigIntro(0, 0);
            } else {
                PlayDJRadioBigIntro(1, 0);
            }
            GetSpeechSys()->SPEECH_Choose(0);
            mPlayDJArtistIntro = 1;
            mArtistIntroSEDValue = instance->mData2;
        }
    }
    return 1;
}

// ONLINE: ReactToWPMusicEvent's 11 and 13 to 18. The peaks' own songs aren't here, so at 11 the song goes on.
void cSSXAudio::ReactToRadioEvent(int value)
{
    const bool again = mLastWPMusicType == 0 && mLastWPMusicValue == value;
    if (mMusicState == value) { // SetMusicState
        return;
    }
    if ((value == 11 || value == 18) && !mRadioReady) {
        return;
    }
    mMusicState = value;
    if (value == 11 || value == 18) {
        mRadioReady = 0;
    }
    if (again) {
        return;
    }
    if (value == 11) {
        GetStreamSys()->MONITOR_Create(0x5DC, kCB_DJIntroCallback, 0, 1, 0, 0, 0);
    } else if (value == 13) {
        mPlayDJZoneBanter = 1;
    } else if (value >= 14 && value <= 17) {
        mDJEventIntroCode = value;
        mPlayDJEventIntro = 1;
        mPlayDJRadioBigOutro = 1;
    } else if (value == 18) {
        StartRandomSong(0);
    }
}

} // namespace ssx::online::ssx3::game
