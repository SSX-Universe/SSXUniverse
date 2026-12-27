// Copied from SSX (2000)'s decomp (sound/musicsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "bxaudio.h"
#include "sgraph.h"
#include "filecheck.h"

namespace ssx::online::ssx1::sound {
// This game's unit has none of the PathFinder glue that opens Tricky's (pathxSND_play and the player table):
// the music player is the sound library's own here, and the unit starts with cMusicStream.

// The sound library's music player. SNDGRAPH_play does what Tricky's PATH_createstream does, SNDGRAPH_jump PATH_event,
// SNDGRAPH_getplayingnode PATH_status and SNDGRAPH_destroy PATH_destroy.

// Reads the song's section of music.inf and starts the music player on its files.
cMusicStream::cMusicStream(const char* path, const char* name, cMonitor* monitor, signed char volume, float* volControl,
                           int bank)
    : mHandle(-1), mpStreamBuffer(0), mBank(bank), mpVolControl(volControl), mVolume(volume), mFadingOut(0),
      mNumBankData(0), mTransitioning(0), mBPM(120.0f), mBeatsPerMeasure(4), mMeasuresPerBar(2), mPhrasesPerBank(4),
      mBeatsPerPhrase(8), mPhraseAlign(16), mDelayCount(0), mDelayFeedback(90), mDelayTime(100), mDelayLevel(50),
      mPathLevel(100), mAsyncLevel(100)
{
    mPathData[0] = mMusData[0] = 0; // ONLINE
    MEM_clear(mLoopData, sizeof(mLoopData));
    int size = SNDGRAPH_overhead(10, 300) + 0x20000;
    mpStreamBuffer = new char[size];
    gMusicSys->mParser.rewind();
    if (gMusicSys->mParser.FindSection(name)) {
        while (!gMusicSys->mParser.IsEOF()) {
            char* key = gMusicSys->mParser.GetName();
            gMusicSys->mParser.AssignString("PATHDATA", mPathData);
            gMusicSys->mParser.AssignString("MUSDATA", mMusData);
            gMusicSys->mParser.AssignFloat("BPM", &mBPM);
            gMusicSys->mParser.AssignInt("BeatsPerMeasure", &mBeatsPerMeasure);
            gMusicSys->mParser.AssignInt("MeasuresPerBar", &mMeasuresPerBar);
            gMusicSys->mParser.AssignInt("PhrasesPerbank", ps2_ptr_cast<int*>(&mPhrasesPerBank));
            gMusicSys->mParser.AssignInt("BeatsPerPhrase", &mBeatsPerPhrase);
            gMusicSys->mParser.AssignInt("PhraseAlign", &mPhraseAlign);
            gMusicSys->mParser.AssignInt("DelayCount", &mDelayCount);
            gMusicSys->mParser.AssignInt("DelayTime", &mDelayTime);
            gMusicSys->mParser.AssignInt("DelayFeedback", &mDelayFeedback);
            gMusicSys->mParser.AssignInt("DelayLevel", &mDelayLevel);
            gMusicSys->mParser.AssignInt("PathLevel", &mPathLevel);
            gMusicSys->mParser.AssignInt("AsyncLevel", &mAsyncLevel);
            if (mNumBankData < 5 && gMusicSys->mParser.AssignString("LOOPDATA", mLoopData[mNumBankData])) { // ONLINE: as many as fit
                mNumBankData++;
            }
            if (stricmp_("Sixteenth", key) == 0) {
                mDelayTime = static_cast<int>(mBPM / 60.0f * 0.0625f * 1000.0f);
            }
            if (stricmp_("Eighth", key) == 0) {
                mDelayTime = static_cast<int>(mBPM / 60.0f * 0.125f * 1000.0f);
            }
            if (stricmp_("Quarter", key) == 0) {
                mDelayTime = static_cast<int>(mBPM / 60.0f * 0.25f * 1000.0f);
            }
            if (stricmp_("Whole", key) == 0) {
                mDelayTime = static_cast<int>(mBPM / 60.0f * 1000.0f);
            }
        }
    }
    mBPM = mBPM >= 1.0f ? mBPM : 120.0f; // ONLINE: what is divided by
    mPhrasesPerBank = mPhrasesPerBank ? mPhrasesPerBank : 1;
    mBeatsPerPhrase = mBeatsPerPhrase > 0 ? mBeatsPerPhrase : 1;
    char file[0x100];
    snprintf(file, sizeof(file), "%s%s", path, mPathData);
    SoundSys->SndAssert(FILE_size(file) <= 0x2000, "FILE_size(filename) <= MAXMPFSIZE",
                          "sound/newsound/musicsys.cpp", 84);
    const int read = FILE_size(file) <= 0x2000 ? FILE_loadat(file, mPathFile, sizeof(mPathFile)) : 0;
    const bool isWhole = ValidSongGraph(mPathFile, read); // ONLINE
    snprintf(file, sizeof(file), "%s%s", path, mMusData);
    monitor->OPTS_ScaleVol(mPathLevel / 100.0f);
    monitor->OPTS_ScaleVol(0.75f);
    mHandle = !isWhole ? -1 : SNDGRAPH_play(ps2_ptr_cast<SNDGRAPHHEADER*>(&mPathFile[0]), file, 2000, monitor->OPTS_Current(), 10, 300, mpStreamBuffer, size);
}

// Stops the song and drops its loop bank.
cMusicStream::~cMusicStream()
{
    gMusicSys->ASYNCSYS_Cancel(mBank);
    SNDGRAPH_destroy(mHandle);
    if (mpStreamBuffer) {
        delete[] mpStreamBuffer;
    }
    if (mBank >= 0) {
        gMusicSys->BANK_UnLoad(mBank);
    }
}

// Stops playback by setting the pitch to zero.
void cMusicStream::Pause()
{
    SNDSTRM_pitchmult(SNDGRAPH_getstream(mHandle), 0);
}

// Restores the normal pitch.
void cMusicStream::Resume()
{
    SNDSTRM_pitchmult(SNDGRAPH_getstream(mHandle), 0x1000);
}

// Asks the song's graph (PathFinder) for the section of an event, when the music gets to a place where it can change.
void cMusicStream::sendEvent(int value)
{
    SNDGRAPH_jump(mHandle, value, 0);
}

// The same as sendEvent, but at once.
void cMusicStream::sendUrgentEvent(int value)
{
    SNDGRAPH_gotokey(mHandle, value);
}

// Sets the control value (0 to 99) that the song's graph chooses its sections by.
void cMusicStream::SetControl(int value)
{
    SNDGRAPH_setkey(mHandle, value);
}

// Sets how far ahead the player decides.
void cMusicStream::SetLatency(int value)
{
    SNDGRAPH_setleadtime(mHandle, value);
}

// Applies the volume control and the levels, unless the song is fading out.
void cMusicStream::updateVolume()
{
    if (mFadingOut == 0) {
        float volume;
        if (mpVolControl) {
            volume = mVolume * (mPathLevel / 100.0f) * *mpVolControl;
        } else {
            volume = mVolume * (mPathLevel / 100.0f);
        }
        volume *= gMusicVolumeScale;
        int handle = SNDGRAPH_getstream(mHandle);
        signed char level = static_cast<signed char>(SNDOPTS_FMAX(SNDOPTS_MIN(volume, 127.0f), 0.0f));
        SNDSTRM_vol(handle, level);
    }
}

void cMusicStream::FadeOut(float seconds)
{
    SNDSTRM_autovol(SNDGRAPH_getstream(mHandle), static_cast<int>(seconds * 1000.0f), 0);
    mFadingOut = 1;
}

// One of the song's loop banks.
int cMusicStream::GetRandomBank()
{
    return mNumBankData ? SoundSys->SndRand() % mNumBankData : 0;
}

// The first patch of one of the loop bank's phrases.
int cMusicStream::pickPhraseOffset()
{
    return (SoundSys->SndRand() % mPhrasesPerBank) * mPhraseAlign;
}

// The section of the graph that plays now.
int cMusicStream::getPlayingNode()
{
    int info[4];
    SNDGRAPH_getplayingnode(mHandle, info);
    return info[0];
}

int cMusicStream::GetStatus(SNDSTREAMSTATUS* overhead)
{
    return SNDSTRM_status(SNDGRAPH_getstream(mHandle), overhead);
}

void cMusicStream::GetRequestStatus(SNDREQUESTSTATUS* status)
{
    SNDSTREAMSTATUS overhead;
    GetStatus(&overhead);
    SNDSTRM_requeststatus(overhead.currentrequest, status);
}

// How far the section is, in milliseconds.
float cMusicStream::GetCurrentTime()
{
    SNDREQUESTSTATUS status;
    GetRequestStatus(&status);
    if (status.state == 2) {
        return status.currenttime;
    }
    return 0.0f;
}

// How much of the section is left; a bar when it isn't playing.
float cMusicStream::GetTimeToEnd()
{
    SNDREQUESTSTATUS status;
    GetRequestStatus(&status);
    if (status.state == 2) {
        return status.timetoend;
    }
    return GetBarLength();
}

// All in milliseconds.
float cMusicStream::GetBeatLength()
{
    return 60.0f / mBPM * 1000.0f;
}

float cMusicStream::GetBarLength()
{
    return GetBeatLength() * mBeatsPerMeasure * mMeasuresPerBar;
}

float cMusicStream::GetTimeRemaining()
{
    return GetTimeToEnd();
}

float cMusicStream::GetTimeToNextBeat()
{
    float beat = GetBeatLength();
    return beat - fmodf(GetCurrentTime(), GetBeatLength());
}

int cMusicStream::GetCurrentBeat()
{
    return static_cast<int>(GetCurrentTime() / GetBeatLength());
}

// Whether the bank with the loops is still needed: during a change of music, or while one of its sounds plays.
int cMusicStream::IsLoopBankBusy(cBankManager* banks)
{
    if (!mTransitioning) {
        if (!banks->BANK_InUse(mBank)) {
            return 0;
        }
    }
    return 1;
}

// Gives the sound being opened the song's echo.
void cMusicStream::ApplyDelay(cMusicSys* sys)
{
    sys->mDelay[sys->mInst].mCount = mDelayCount;
    sys->mDelay[sys->mInst].mFeedback = mDelayFeedback;
    sys->mDelay[sys->mInst].mTime = mDelayTime;
}

// Reads the music directory and the song names from music.inf.
cMusicSys::cMusicSys(int MaxBanks, int numStreams)
    : cStreamSys(MaxBanks, numStreams), mParser("data/config/music.inf", 0x10)
{
    mBasePath[0] = 0;
    mNumSongs = 0;
    CurrentSong = 0;
    PlayedSongMask = 0;
    mSongInstance = 0;
    gMusicSys = this;
    mParser.rewind();
    if (mParser.FindSection("GLOBAL")) {
        while (!mParser.IsEOF()) {
            mParser.GetName();
            mParser.AssignString("BASEPATH", mBasePath);
        }
    }
    mParser.rewind();
    mNumSongs = 0;
    char* section;
    while (mNumSongs < 32 && (section = mParser.FindNextSection()) != 0) {
        if (stricmp_(section, "GLOBAL") == 0) {
            continue;
        }
        PlayedSongMask |= 1u << mNumSongs;
        libc__strcpy_newlib_(SongNames[mNumSongs++], section);
    }
}

cMusicSys::~cMusicSys()
{
    if (mSongInstance) {
        delete mSongInstance;
    }
}

// Lets only the songs play that musicmap.inf lists for the course, or the first song if there are none.
void cMusicSys::SetSectionSongs(const char* section)
{
    FileParser file("data/config/musicmap.inf", 0x10);
    PlayedSongMask = 0;
    if (file.FindPartialSection(section)) {
        file.SkipSectionNames();
        while (!file.IsEOF()) {
            if (stricmp_("SONG", file.GetName()) == 0) {
                char song[0x40];
                if (!file.AssignString("SONG", song)) { // ONLINE
                    continue;
                }
                for (int i = 0; i < mNumSongs; i++) {
                    if (strstr(SongNames[i], song)) {
                        PlayedSongMask |= 1 << i;
                        break;
                    }
                }
            }
        }
    }
    if (PlayedSongMask == 0) {
        PlayedSongMask = 1;
    }
    CurrentSong = -1;
    MUSIC_NextSong();
}

// Plays a song under its own play-options level, with the given volume control.
void cMusicSys::MUSIC_Play(const char* name, int bank, float* volControl)
{
    OPTS_Open();
    OPTS_VolControl(volControl);
    MUSIC_Start(name, bank);
    OPTS_Close();
}

// Starts the named song (or the current one) with the volume the play options hold.
void cMusicSys::MUSIC_Start(const char* name, int bank)
{
    MUSIC_Stop();
    signed char volume = OPTS_GetVol();
    float* volControl = OPTS_GetVolControl();
    if (volControl) {
        OPTS_Vol(static_cast<signed char>(SNDOPTS_FMAX(SNDOPTS_MIN(volume * *volControl, 127.0f), 0.0f)));
    }
    if (name) {
        mSongInstance = new cMusicStream(mBasePath, name, this, volume, volControl, bank);
    } else {
        mSongInstance =
            new cMusicStream(mBasePath, SongNames[CurrentSong], this, volume, volControl, bank);
    }
    MUSIC_LoadLoopBank();
}

void cMusicSys::MUSIC_Pause()
{
    if (mSongInstance) {
        mSongInstance->Pause();
    }
}

void cMusicSys::MUSIC_Resume()
{
    if (mSongInstance) {
        mSongInstance->Resume();
    }
}

// Stops the song and its beats.
void cMusicSys::MUSIC_Stop()
{
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatMonitorCallback));
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatCallback));
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_LoopBankFreeCallback));
    MUSIC_Resume();
    delete mSongInstance;
    mSongInstance = 0;
}

void cMusicSys::MUSIC_Event(int value)
{
    if (mSongInstance) {
        mSongInstance->sendEvent(value);
    }
}

void cMusicSys::sendUrgentEvent(int value)
{
    if (mSongInstance) {
        mSongInstance->sendUrgentEvent(value);
    }
}

void cMusicSys::SetControl(int value)
{
    if (mSongInstance) {
        mSongInstance->SetControl(value);
    }
}

void cMusicSys::SetLatency(int value)
{
    if (mSongInstance) {
        mSongInstance->SetLatency(value);
    }
}

void cMusicSys::MUSIC_SetVolume(signed char volume)
{
    if (mSongInstance) {
        mSongInstance->mVolume = volume;
    }
}

void cMusicSys::MUSIC_FadeOut(float seconds)
{
    if (mSongInstance) {
        mSongInstance->FadeOut(seconds);
    }
}

// How many songs may play.
int cMusicSys::getNumActiveSongs()
{
    int count = 0;
    unsigned int mask = PlayedSongMask;
    while (mask) {
        count += mask & 1;
        mask >>= 1;
    }
    return count;
}

// The count-th of the songs that may play.
void cMusicSys::MUSIC_SelectSong(int count)
{
    CurrentSong = -1;
    MUSIC_NextSong();
    if (count > 0) {
        do {
            MUSIC_NextSong();
        } while (--count);
    }
}

// The song before, of those that may play.
void cMusicSys::MUSIC_PrevSong()
{
    if (!(mNumSongs > 0 && (mNumSongs >= 32 || (PlayedSongMask & ((1u << mNumSongs) - 1))))) { // ONLINE: none may play
        CurrentSong = 0;
        return;
    }
    do {
        CurrentSong--;
        if (CurrentSong < 0) {
            CurrentSong = mNumSongs - 1;
        }
    } while (!((PlayedSongMask >> CurrentSong) & 1));
}

// The next one.
void cMusicSys::MUSIC_NextSong()
{
    if (!(mNumSongs > 0 && (mNumSongs >= 32 || (PlayedSongMask & ((1u << mNumSongs) - 1))))) { // ONLINE: none may play
        CurrentSong = 0;
        return;
    }
    do {
        CurrentSong++;
        if (!(CurrentSong < mNumSongs)) {
            CurrentSong = 0;
        }
    } while (!((PlayedSongMask >> CurrentSong) & 1));
}

void cMusicSys::updateVolume()
{
    if (mSongInstance) {
        mSongInstance->updateVolume();
    }
}

// Loads one of the song's loop banks at random; a song with a single one keeps it.
void cMusicSys::MUSIC_LoadLoopBank()
{
    cMusicStream* stream = mSongInstance;
    if (stream) {
        int bank = stream->mBank;
        if (stream->mNumBankData) {
            if (stream->mNumBankData == 1 && BANK_Used(bank)) {
                return;
            }
            char path[0x100];
            int index = stream->GetRandomBank();
            cMusicStream* song = mSongInstance;
            snprintf(path, sizeof(path), "%s%s", mBasePath, song->mLoopData[index]);
            ASYNCSYS_QueueLoad(path, bank, 0, 0);
        }
    }
}

// Starts the beats that play over the music during a jump, as soon as their bank is there.
void cMusicSys::MUSIC_StartBeatMonitor()
{
    cMusicStream* stream = mSongInstance;
    if (stream && !stream->mTransitioning) {
        stream->mTransitioning = 1;
        MONITOR_Create(0, static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatMonitorCallback), 0, 0, 0, 0, 0);
    }
}

// Ends the beats.
void cMusicSys::MUSIC_StopBeatMonitor()
{
    if (mSongInstance) {
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatMonitorCallback));
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatCallback));
        MUSIC_ClearBeatMonitor();
    }
}

int cMusicSys::MUSIC_BeatCallback(cMonitorInstance* instance)
{
    return MusicBeatCallback(instance);
}

// Plays a phrase of the loop bank, a beat at a time, from the song's next beat on.
void cMusicSys::MUSIC_QueueBeat(cMusicStream* stream)
{
    if (mSongInstance) {
        float beatLength = stream->GetBeatLength();
        float timeLeft = stream->GetTimeToNextBeat();
        int beat = stream->GetCurrentBeat() + 1;
        int offset = stream->pickPhraseOffset();
        MONITOR_Create(static_cast<int>(timeLeft), static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatCallback),
                       mSongInstance, offset, beat, static_cast<int>(beatLength), 0);
    }
}

void cMusicSys::MUSIC_ClearBeatMonitor()
{
    if (mSongInstance) {
        mSongInstance->mTransitioning = 0;
    }
}

// Waits for the loop bank, then starts the beats; gives up if there is none.
int cMusicSys::MUSIC_BeatMonitorCallback(cMonitorInstance* instance)
{
    cMusicStream* stream = mSongInstance;
    if (!stream) { // ONLINE
        return 1;
    }
    switch (BANK_Status(stream->mBank)) {
    case USED:
        MUSIC_QueueBeat(stream);
        return 1;
    case EMPTY:
        return 1;
    case LOADING:
        return 0;
    default:
        return 1;
    }
}

// Waits until the loop bank is silent; one time in four another one is loaded then.
int cMusicSys::MUSIC_LoopBankFreeCallback(cMonitorInstance* instance)
{
    if (!mSongInstance) { // ONLINE
        return 1;
    }
    if (BANK_InUse(mSongInstance->mBank)) {
        return 0;
    }
    mSongInstance->mTransitioning = 0;
    if (SndRand() & 3) {
        return 1;
    }
    MUSIC_LoadLoopBank();
    return 1;
}

void cMusicSys::applySongDelay()
{
    mSongInstance->ApplyDelay(this);
}

int cMusicSys::MUSIC_GetCurrentSongNum()
{
    return CurrentSong;
}

char* cMusicSys::MUSIC_SongName()
{
    return SongNames[CurrentSong];
}

int cMusicSys::MUSIC_GetNumSongs()
{
    return mNumSongs;
}

int cMusicSys::MUSIC_GetStreamHandle()
{
    if (mSongInstance) {
        return SNDGRAPH_getstream(mSongInstance->mHandle);
    }
    return -1;
}

cMusicStream* cMusicSys::MUSIC_Current()
{
    return mSongInstance;
}

// The unit's uninitialised data.
cMusicSys* gMusicSys;

} // namespace ssx::online::ssx1::sound
