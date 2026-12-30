// Copied from SSX 3 (the decomp's src/sound/musicsys.cpp).
#include "sound/ssxaudio.h"

namespace ssx::online::ssx3::game {

void cMusicSys::MUSIC_Pause()
{
    if (mSongInstance) {
        mSongInstance->Pause();
    }
}

void cMusicSys::MUSIC_Event(int value)
{
    if (mSongPlaying && mSongInstance) {
        mSongInstance->SendEvent(value, 0);
    }
}

int cMusicSys::MUSIC_EventIfChanged(int value)
{
    int changed = 0;
    if (mSongPlaying && value != Unknown41C) {
        MUSIC_Event(value);
        Unknown41C = value;
        changed = 1;
    }
    return changed;
}

void cMusicSys::SetControl(int unused)
{
    if (mSongPlaying && mSongInstance) {
        mSongInstance->SetControl(unused);
    }
}

void cMusicSys::MUSIC_SetVolume(signed char value)
{
    if (mSongPlaying && mSongInstance) {
        mSongInstance->Unknown40 = value;
    }
}

void cMusicSys::MUSIC_SetLoopEnabled(int value)
{
    if (mSongInstance) {
        mSongInstance->Unknown54 = value;
    }
}

void cMusicSys::MUSIC_SetLoopVolume(signed char value)
{
    if (mSongPlaying && mSongInstance) {
        mSongInstance->SetLoopVolume(value);
    }
}

void cMusicSys::MUSIC_FadeOut(float seconds)
{
    if (mSongPlaying && mSongInstance) {
        mSongInstance->FadeOut(seconds);
    }
}

void cMusicSys::MUSIC_ClearActiveSongs()
{
    PlayedSongs.clear();
    mNumActiveSongs = 0;
    for (int i = 0; i < 5; i++) {
        GroupPlayCounts[i] = 0;
    }
}

void cMusicSys::MUSIC_AddActiveSong(int song)
{
    if (song >= 0 && song < mNumSongs) {
        PlayedSongs.insert(song);
        mNumActiveSongs++;
        for (int i = 0; i < 5; i++) {
            if (mSongs[song].Groups[i]) {
                GroupPlayCounts[i]++;
            }
        }
    }
}

void cMusicSys::MUSIC_NextSong(int a, int group)
{
    if (!a || !GroupPlayCounts[group]) {
        do {
            if (++CurrentSong >= mNumSongs) {
                CurrentSong = 0;
            }
        } while (!(IsActive(CurrentSong)));
    } else {
        do {
            if (++CurrentSong >= mNumSongs) {
                CurrentSong = 0;
            }
        } while (!(IsActive(CurrentSong)) || !mSongs[CurrentSong].Groups[group]);
    }
}

int cMusicSys::MUSIC_IsTransitioning()
{
    if (!mSongInstance) {
        return 0;
    }
    return mSongInstance->Unknown4C;
}

int cMusicSys::MUSIC_GetDuckToLoops()
{
    if (mSongPlaying && mSongInstance) {
        return mSongInstance->mDuckToLoops;
    }
    return 1;
}

int cMusicSys::MUSIC_GetSongSEDValue()
{
    return CurrentSong >= 0 && CurrentSong < mNumSongs ? mSongs[CurrentSong].mSEDValue : -1;
}

void cMusicSys::MUSIC_ClearBeatMonitor()
{
    if (mSongInstance) {
        mSongInstance->Unknown4C = 0;
    }
}

void cMusicSys::SetStreamVolume(int value)
{
    if (mSongPlaying && mSongInstance) {
        mSongInstance->Unknown58 = value;
    }
}

int cMusicSys::MUSIC_GetState()
{
    if (mSongPlaying && mSongInstance) {
        return mSongInstance->Unknown58;
    }
    return -1;
}

} // namespace ssx::online::ssx3::game
