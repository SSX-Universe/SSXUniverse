// Copied from SSX (2000)'s decomp (sound/musicsys.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp's header (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24) and
// rewritten for this game from sound/musicsys (0x205A18-0x207840): the members, their offsets and the
// functions are this game's. Placeholder names carry this game's addresses.
#pragma once

#include "fileparser.h"
#include "streamsys.h"

namespace ssx::online::ssx1::sound {
class cMusicSys;
class cBankManager;

// One song as the music system plays it (SSX 3's cMusicStream, which holds a separate cSongConfiguration; here the
// song's settings are part of the object). Size 0x2130; the allocation tag is "SongInstance". Against Tricky's
// there is no member between mPhrasesPerBank and the beats per phrase, and the path file's buffer is 0x2000 bytes.
class cMusicStream {
public:
    cMusicStream(const char* path, const char* name, cMonitor* monitor, signed char volume, float* volControl, int bank);
    ~cMusicStream();
    int GetRandomBank(); // a random number below mNumBankData
    int GetStatus(SNDSTREAMSTATUS* overhead);
    void GetRequestStatus(SNDREQUESTSTATUS* status);
    float GetCurrentTime(); // the request's current time, or 0
    float GetTimeToEnd(); // the request's time to end, or GetBarLength()
    float GetBeatLength(); // the length of a beat in ms
    float GetBarLength(); // GetBeatLength() times mBeatsPerMeasure and mMeasuresPerBar
    float GetTimeRemaining();
    float GetTimeToNextBeat(); // the time left in the current beat
    int GetCurrentBeat(); // the current beat number
    void FadeOut(float seconds);
    // Unnamed members, each a call into the music player on the stream's handle.
    void Pause(); // stops the stream's pitch (pause)
    void Resume(); // restores it (resume)
    void sendEvent(int value);
    void sendUrgentEvent(int value);
    void SetControl(int value);
    void SetLatency(int value);
    void updateVolume(); // applies the volume, unless the song is fading out
    int IsLoopBankBusy(cBankManager* banks);
    int getPlayingNode(); // the first word of the player's status
    int pickPhraseOffset(); // a random phrase's offset in beats
    void ApplyDelay(cMusicSys* sys); // copies the song's delay settings into the system's play options

    /* 0x000 */ int mHandle;
    /* 0x004 */ char* mpStreamBuffer;
    /* 0x008 */ int mBank;
    /* 0x00C */ float* mpVolControl;
    /* 0x010 */ signed char mVolume;
    /* 0x014 */ int mFadingOut;
    /* 0x018 */ char mPathData[0x20]; // the song's file names, under the music directory
    /* 0x038 */ char mMusData[0x20];
    /* 0x058 */ char mLoopData[5][0x20]; // the loop bank file names, mNumBankData of them
    /* 0x0F8 */ unsigned int mNumBankData;
    /* 0x0FC */ int mTransitioning; // while a loop bank is loading or the beat monitor runs
    /* 0x100 */ float mBPM; // divides 60.0f in GetBeatLength: a tempo in beats per minute
    /* 0x104 */ int mBeatsPerMeasure;
    /* 0x108 */ int mMeasuresPerBar;
    /* 0x10C */ unsigned int mPhrasesPerBank;
    /* 0x110 */ int mBeatsPerPhrase; // descriptive name, from its key in music.inf
    /* 0x114 */ int mPhraseAlign;
    /* 0x118 */ int mDelayCount;
    /* 0x11C */ int mDelayFeedback;
    /* 0x120 */ int mDelayTime;
    /* 0x124 */ int mDelayLevel; // descriptive name, from its key in music.inf
    /* 0x128 */ int mPathLevel;
    /* 0x12C */ int mAsyncLevel; // descriptive name, from its key in music.inf
    /* 0x130 */ char mPathFile[0x2000]; // the path file mPathData names
};

// The music system. Tricky's version keeps more state (a second song count, the beat monitor's rider and flags,
// fades); this game's has the parser, the song names, the played-songs mask and the buffer loop banks load into.
class cMusicSys : public cStreamSys {
public:
    cMusicSys(int MaxBanks, int numStreams);
    ~cMusicSys();
    void SetSectionSongs(const char* section); // lets only the songs play that the section of musicmap.inf lists
    void MUSIC_Play(const char* name, int bank, float* volControl); // plays a song by name (SSX 3's name)
    void MUSIC_Start(const char* name, int bank); // (SSX 3's name)
    // Unnamed members that forward to the current song.
    void MUSIC_Pause();
    void MUSIC_Resume();
    void MUSIC_Stop();
    void MUSIC_Event(int value);
    void sendUrgentEvent(int value);
    void SetControl(int value);
    void SetLatency(int value);
    void MUSIC_SetVolume(signed char volume);
    void MUSIC_FadeOut(float seconds);
    int getNumActiveSongs(); // how many songs the mask allows
    void MUSIC_SelectSong(int count); // goes to the first allowed song and count songs on
    void MUSIC_PrevSong(); // the previous allowed song
    void MUSIC_NextSong(); // the next allowed song
    void updateVolume();
    void MUSIC_LoadLoopBank();
    void MUSIC_StartBeatMonitor();
    void MUSIC_StopBeatMonitor();
    // Monitor callback: goes on to the pure virtual slot 8, which the audio layer above fills.
    int MUSIC_BeatCallback(cMonitorInstance* instance);
    void MUSIC_QueueBeat(cMusicStream* stream);
    void MUSIC_ClearBeatMonitor();
    int MUSIC_BeatMonitorCallback(cMonitorInstance* instance);
    int MUSIC_LoopBankFreeCallback(cMonitorInstance* instance);
    virtual int MusicBeatCallback(cMonitorInstance* cue) = 0;
    void applySongDelay(); // applies the current song's delay settings (unnamed)
    // SSX 3's names.
    int MUSIC_GetCurrentSongNum();
    char* MUSIC_SongName();
    int MUSIC_GetNumSongs();
    int MUSIC_GetStreamHandle(); // -1 without a song
    cMusicStream* MUSIC_Current();

    // (cStreamSys ends at 0x35348; the bank monitor instances' vectors align every class of the chain to 16
    // bytes, so the members start at 0x35350 and cSpeechSys's at 0x8B6C0.)
    /* 0x35350 */ FileParser mParser; // reads data/config/music.inf
    /* 0x35B5C */ char mBasePath[0x20]; // the music directory (SSX 3's name)
    /* 0x35B7C */ char SongNames[32][0x20];
    /* 0x35F7C */ int mNumSongs;
    /* 0x35F80 */ int CurrentSong;
    /* 0x35F84 */ int PlayedSongMask; // one bit per song: those that may play
    /* 0x35F88 */ cMusicStream* mSongInstance;
};

// The one music system (set by its constructor).
extern cMusicSys* gMusicSys;

} // namespace ssx::online::ssx1::sound
