// Copied from SSX Tricky's decomp (sound/musicsys.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_MUSICSYS_H
#define TRICKY_SOUND_SOUND_MUSICSYS_H

#include "streamsys.h"
#include "fileparser.h"
#include "pathi.h"

namespace ssx::online::tricky::sound {
class cBoarder;

class cMusicSys;
class cBankManager;

// One song as the music system plays it (SSX 3's cMusicStream, which holds a separate cSongConfiguration; here the
// song's settings are part of the object). Size 0x7134; the allocation tag is "SongInstance".
class cMusicStream {
public:
    cMusicStream(const char* path, const char* name, cMonitor* monitor, signed char volume, float* volControl,
                 int bank);
    ~cMusicStream();
    int GetHandle(); // the stream's handle in the player table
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
    void SetVolume(signed char volume) { mVolume = volume; }
    // Descriptive name: Pauses the song.
    void Pause();
    // Descriptive name: Resumes the song.
    void Resume();
    // Descriptive name: sends an event to the music path of the stream.
    void sendEvent(int event);
    // Descriptive name: sends an event with priority 1 to the stream's tracks.
    void sendUrgentEvent(int event);
    void SetControl(int level);
    void SetLatency(int latency);
    // Descriptive name: Works out the song's volume from its own, path and control levels and sets it on the stream
    // unless it's fading out.
    void updateVolume();
    int IsLoopBankBusy(cBankManager* banks);
    // Descriptive name: the node of the music path that is playing.
    int getPlayingNode();
    // Descriptive name: picks where in the bank a phrase starts.
    int pickPhraseOffset(int section, int uberBeat);
    void ApplyDelay(cMusicSys* sys); // copies the song's delay settings into the system's play options

    int mHandle;
    char* mpStreamBuffer;
    int mBank;
    float* mpVolControl;
    signed char mVolume;
    int mFadingOut;
    char mPathData[0x20]; // the song's file names, under the music directory
    char mMusData[0x20];
    char mLoopData[5][0x20]; // the loop bank file names, mNumBankData of them
    unsigned int mNumBankData;
    int mTransitioning; // while a loop bank is loading or the beat monitor runs
    float mBPM; // divides 60.0f in GetBeatLength: a tempo in beats per minute
    int mBeatsPerMeasure;
    int mMeasuresPerBar;
    unsigned int mPhrasesPerBank;
    unsigned int NumSectionPhrases; // how many phrases of the bank are for the sections of a course
    int mBeatsPerPhrase;
    int mPhraseAlign;
    int mDelayCount;
    int mDelayFeedback;
    int mDelayTime;
    int mDelayLevel;
    int mPathLevel;
    int mAsyncLevel; // the beats' level, in percent
    char mPathFile[0x7000]; // the path file mPathData names
};

// The events of the course music's path files. A course has up to three sections with music of their own.
// Descriptive names.
enum tRaceMusicEvent {
    RACE_MUSIC_START,
    RACE_MUSIC_SECTION1_START,
    RACE_MUSIC_SECTION1_END,
    RACE_MUSIC_SECTION2_START,
    RACE_MUSIC_SECTION2_END,
    RACE_MUSIC_SECTION3_START,
    RACE_MUSIC_SECTION3_END,
    RACE_MUSIC_FINISH = 10
};

// Descriptive name: the parts of the front end's song. The numbers are the song's events.
enum eFrontEndMusic {
    MUSIC_TITLE,
    MUSIC_MODE_SELECT,
    MUSIC_CHARACTER,
    MUSIC_EVENT,
    MUSIC_DVD_CONTENT,
    MUSIC_OPTIONS
};

// Descriptive names: how many songs music.inf can have, and how many of them can be heard in one event.
enum { MAX_SONGS = 32, MAX_ACTIVE_SONGS = 4 };

// The music system.
class cMusicSys : public cStreamSys {
public:
    cMusicSys(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode);
    ~cMusicSys();
    // Descriptive name: Pauses the song that is playing.
    void MUSIC_Pause();
    // Descriptive name: goes to the title screen's part of the music.
    void playTitleMusic();
    // Descriptive name: goes to the part of the music for the choice of the mode.
    void playModeSelectMusic();
    // Descriptive name: goes to the part of the music for the character screens.
    void playCharacterMusic();
    // Descriptive name: goes to the part of the music for the event and venue screens.
    void playEventMusic();
    // Descriptive name: goes to the options' part of the music.
    void playOptionsMusic();
    // Descriptive name: goes to the part of the music for the DVD content.
    void playDVDContentMusic();
    // Descriptive name: Fades the song out over four seconds.
    void fadeOutSong();
    // Descriptive name: remembers the rider and starts the beat monitor, unless it's running already.
    void startBeatTracking(cBoarder* rider);
    // Descriptive name: Counts the active songs before CurrentSong, which is its place in the active list.
    int getCurrentSongIndex();
    void MUSIC_Play(const char* name, int bank, float* volControl); // plays a song by name (SSX 3's name)
    void MUSIC_Start(const char* name, int bank); // (SSX 3's name)
    // Descriptive name: stops the beat monitor if it was started for a rider.
    void stopBeatTracking();
    // Descriptive name: Resumes the song that is playing.
    void MUSIC_Resume();
    // Descriptive name: sets the level, 0 to 99, by which the path file of the song that is playing chooses its parts.
    void SetControl(int level);
    void SetLatency(int latency);
    // Descriptive name: Sets the volume of the song that is playing.
    void MUSIC_SetVolume(signed char volume);
    // Descriptive name: Fades the playing song out over the given seconds.
    void MUSIC_FadeOut(float seconds);
    // Descriptive name: Sends an event to the song that is playing.
    void MUSIC_Event(int event);
    // Descriptive name: sends an event with priority 1 to the song.
    void sendUrgentEvent(int event);
    // Descriptive name: Counts the songs set in ActiveSongMask.
    int getNumActiveSongs();
    // Descriptive name: Goes back to the active song before this one.
    void MUSIC_PrevSong();
    // Descriptive name: Goes on to the next active song.
    void MUSIC_NextSong();
    // Descriptive name: Updates the playing song's volume, if there is one.
    void updateVolume();
    void MUSIC_ClearBeatMonitor();
    // Monitor callback: goes on to the pure virtual slot 13, which the audio layer above fills.
    int MUSIC_BeatCallback(cMonitorInstance* instance);
    int MUSIC_FadeVolumeCallback(cMonitorInstance* instance); // the fade's monitor callback
    void MUSIC_FadeVolume(signed char volume, float seconds); // fades the song to a volume over the given time
    virtual int MusicBeatCallback(cMonitorInstance* cue) = 0;
    // Descriptive name: Selects the nth active song.
    void MUSIC_SelectSong(int index);
    int MUSIC_BeatMonitorCallback(cMonitorInstance* instance);
    int MUSIC_LoopBankFreeCallback(cMonitorInstance* instance);
    void MUSIC_StartBeatMonitor(int force);
    void MUSIC_StopBeatMonitor(int force);
    void MUSIC_Stop();
    // The names with MUSIC_ are SSX 3's.
    cMusicStream* MUSIC_Current() { return mSongInstance; }
    int MUSIC_GetStreamHandle() // -1 without a song
    {
        if (mSongInstance) {
            return mSongInstance->GetHandle();
        }
        return -1;
    }
    int MUSIC_GetNumSongs() { return mNumSongs; }
    // Descriptive name: how many songs SetSectionSongs made active, without counting the bits.
    int getActiveSongCount() { return NumActiveSongs; }
    char* MUSIC_SongName() { return SongNames[CurrentSong]; }
    // Descriptive name: Returns the loop path of the current song.
    char* getCurrentLoopPath() { return mLoopPaths[CurrentSong]; }
    int MUSIC_GetCurrentSongNum() { return CurrentSong; }
    // Descriptive name: Calls ApplyDelay on the playing song.
    void applySongDelay() { mSongInstance->ApplyDelay(this); }
    // Descriptive name: Returns the flag that says the beat monitor was started for a rider.
    int isBeatTracking() { return BeatTracking; }
    // Descriptive name: Returns the rider the beat monitor was started for.
    cBoarder* getBeatRider() { return BeatRider; }
    // Descriptive name: whether the beat's phrase starts again.
    int getBeatRestart() { return BeatRestart; }
    // Descriptive name: forgets that the beat's phrase was to start again.
    void clearBeatRestart() { BeatRestart = 0; }
    // Descriptive name: the course's section the beats are picked for.
    int getPhraseSection() { return PhraseSection; }
    // Descriptive name: sets the course's section the beats are picked for.
    void setPhraseSection(int section) { PhraseSection = section; }
    // Whether a song is playing (SSX 3's name).
    int IsSongPlaying() { return mSongPlaying; }
    // Descriptive name: the part of the front end's song that plays.
    int getFrontEndPart() { return FrontEndPart; }
    // Descriptive name: the loop bank file of the song with this index among the active ones.
    char* getActiveSongPath(int index);
    void MUSIC_LoadLoopBank();
    void MUSIC_QueueBeat(cMusicStream* stream);
    // Descriptive name: makes the songs that a section of music.inf lists the active ones, and goes to the first.
    void SetSectionSongs(const char* section);

    FileParser mParser; // reads data/config/music.inf
    char mBasePath[0x80]; // the music directory (SSX 3's name)
    char SongNames[MAX_SONGS][0x20];
    char mLoopPaths[MAX_SONGS][0x100]; // each song's loop bank file
    int mNumSongs;
    int NumActiveSongs;
    int CurrentSong;
    int ActiveSongMask; // the songs that may play, one bit per song
    cMusicStream* mSongInstance;
    float mFadeStep; // volume fade: step per callback
    float mFadeVolume; // the volume reached
    int mFadeTarget;
    int mSongPlaying; // SSX 3's name
    int PhraseSection; // the course's music section the beats are picked for, 0 for none
    bool BeatTracking; // set while the beat plays for a rider
    cBoarder* BeatRider;
    int BeatRestart; // starts the beat's phrase again once
    int FrontEndPart; // an eFrontEndMusic
};

// Descriptive names.
enum {
    NUM_PATH_SLOTS = 24,
    PATH_STREAM_BUFFER_SIZE = 0x37000
};

// The PATH player table (descriptive name): one slot per player, 24 in all. Size 0x3C.
struct tPathSlot {
    int Handle;          // the SND stream, or -1
    int Stream;          // the bank player's stream
    int Request;         // the stream's current request
    int Patch; // descriptive name: the bank's patch that plays, or -1
    int Pending;
    unsigned short SavedPitch; // the pitch to restore after a pause
    signed char IsBank;  // set when the slot plays a bank sound rather than a stream
    char Name[9];        // the file's name, without its extension
    void* Buffer;        // freed with REAL__MEM_free
    SNDPLAYOPTS Opts;
};
// Descriptive name: The music system's 24 PATH slots.
extern tPathSlot gPathSlots[NUM_PATH_SLOTS];
// Descriptive name: the first of the 24 PATH sound slots with no handle, or 24.
int FindFreePathSlot();

extern float gMusicScaling; // the music volume scale (defined in sound/bxaudio)

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_MUSICSYS_H */
