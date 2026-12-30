// The music system (sound/musicsys.h), as far as races need it. This file is ours: the songs and what plays them are in
// ../../song.cpp, which the copies in musicsys.cpp and ssxMusic.cpp reach through the sound library.
//
// ONLINE: a song reads its bank of drum loops by itself.
#ifndef SOUND_MUSICSYS_H
#define SOUND_MUSICSYS_H

#include "sound/soundworld.h"

#include <set>
#include <vector>

namespace ssx::online::ssx3::game {

extern float gMusicScaling; // the music volume scale (sound/ssxAudio.cpp)

// What a song needs here (cSongConfiguration).
struct tSong {
    bool Groups[5] = {}; // the events it suits
    int mPathLevel = 100;
    int mDuckToLoops = 1;
    int mSEDValue = -1; // which it is to the DJ: -1 for one he doesn't know
};

// The song that plays.
struct cMusicStream {
    int mPathLevel = 100;
    int mDuckToLoops = 1;
    float* Unknown3C = 0;       // volume control
    signed char Unknown40 = 127; // volume
    int Unknown48 = 0;          // fading out
    int Unknown4C = 0;
    int Unknown54 = 1;
    int Unknown58 = -1; // MUSIC_GetState

    void Pause() { SoundWorld->Library->SongPause(true); }
    void Resume() { SoundWorld->Library->SongPause(false); }
    void SendEvent(int value, int) { SoundWorld->Library->SongEvent(value); }
    void SetControl(int value) { SoundWorld->Library->SongControl(value); }
    void SetLoopVolume(signed char value)
    {
        if (Unknown54) {
            SoundWorld->Library->SongLoopVolume(value);
        }
    }
    void FadeOut(float) { Unknown48 = 1; SoundWorld->Library->SongVolume(0); }
    void Start(int); // the per-frame update
};

class cMusicSys {
public:
    virtual ~cMusicSys() { delete mSongInstance; }

    void MUSIC_Play(const char* name, float* volControl);
    void MUSIC_Update();
    void MUSIC_Pause();
    void MUSIC_Resume();
    virtual void MUSIC_Event(int value);
    virtual int MUSIC_EventIfChanged(int value);
    void SetControl(int unused);
    void MUSIC_SetVolume(signed char value);
    void MUSIC_SetLoopEnabled(int value);
    void MUSIC_SetLoopVolume(signed char value);
    void MUSIC_FadeOut(float seconds);
    void MUSIC_ClearActiveSongs();
    void MUSIC_AddActiveSong(int song);
    void MUSIC_NextSong(int a, int group);
    int MUSIC_IsTransitioning();
    void MUSIC_ClearBeatMonitor();
    void SetStreamVolume(int value);
    int MUSIC_GetState();
    int MUSIC_GetDuckToLoops();
    int MUSIC_GetSongSEDValue();
    int MUSIC_StartLoopBank();
    bool IsActive(int song) const { return PlayedSongs.count(song) != 0; }

    std::vector<tSong> mSongs;
    int mNumSongs = 0, mNumActiveSongs = 0, mNumFESongs = 0;
    int CurrentSong = 0;
    std::set<int> PlayedSongs; // those that may be played (PlayedSongMask)
    cMusicStream* mSongInstance = 0;
    int mSongPlaying = 0;
    int Unknown41C = -1; // the last event
    int GroupPlayCounts[5] = {};
};

} // namespace ssx::online::ssx3::game

#endif /* SOUND_MUSICSYS_H */
