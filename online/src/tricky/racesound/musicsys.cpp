// Copied from SSX Tricky's decomp (sound/musicsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "controller.h"

namespace ssx::online::tricky::sound {
int SND_update();
extern int (*gpSndUpdateHook)();
extern void (*gMusic100HzCallback)();
extern void (*gMusicShutdownCallback)();
extern cMusicSys* gMusicSys;

int FindFreePathSlot()
{
    unsigned int slot;
    for (slot = 0; slot < NUM_PATH_SLOTS; slot++) {
        if (gPathSlots[slot].Handle < 0) {
            break;
        }
    }
    return slot;
}

int SND_update()
{
    if (gpSndUpdateHook) {
        gpSndUpdateHook();
    }
    return 0;
}

// PORT: the PATH library's 100 Hz timer runs as a sync task of every tick, on the game thread, not on the sound
// thread: its lock (pflock) only works when one thread pre-empts the other, as the PS2's sound thread did, and natively
// the two run at once (games/tricky/port/game/sound_platform.cpp). A tick (60 Hz) is well within the 50 ms of latency
// it keeps the low-latency tracks to (PATH_LOWLATENCY).
static int SND_timer()
{
    if (gMusic100HzCallback) {
        gMusic100HzCallback();
    }
    return 0;
}

int PATH_milliseconds()
{
    return static_cast<int>(static_cast<float>(TIMER_gettick()) / static_cast<float>(TIMERhz) * 1000.0f);
}

int PATHI_memsize(int requests, int packets)
{
    int size = 0;
    if (packets > 0) {
        size = SNDSTRM_overhead(requests, packets) + 0x20000;
    }
    return size;
}

// Opens a player slot on a stream, or (with no packets) on a bank file; returns the slot, or an error.
int PATHI_createplayer(const char* name, SNDPLAYOPTS* opts, int requests, int packets, void* buffer, int size)
{
    int index = FindFreePathSlot();
    if (index < 0) {
        return -13;
    }
    if (opts) {
        gPathSlots[index].Opts = *opts;
    } else {
        SNDplaysetdef(&gPathSlots[index].Opts);
    }
    char path[256];
    snprintf(path, sizeof(path), "%s", name);
    char* base = path + strlen(path);
    while (base > path && *base != '\\' && *base != '/' && *base != ':') {
        if (*base == '.') {
            *base = 0;
        }
        base--;
    }
    snprintf(gPathSlots[index].Name, sizeof(gPathSlots[index].Name), "%-8s", base + 1);
    if (packets > 0) {
        gPathSlots[index].Handle = SNDSTRM_create(&gPathSlots[index].Opts, requests, packets, buffer, size);
    } else {
        gPathSlots[index].IsBank = 1;
        gPathSlots[index].Handle = -39; // ONLINE: no song of the game has its pieces in a bank
    }
    return gPathSlots[index].Handle > -1 ? index : gPathSlots[index].Handle;
}

// Descriptive name: Returns the slot's handle if it plays a bank, else -1.
int PATHI_getplayerbank(int index)
{
    if (gPathSlots[index].IsBank) {
        return gPathSlots[index].Handle;
    }
    return -1;
}

// Descriptive name: Returns the slot's handle if it plays a stream, else -1.
int PATHI_getplayerstream(int index)
{
    if (!gPathSlots[index].IsBank) {
        return gPathSlots[index].Handle;
    }
    return -1;
}

void pathxSND_close(int index)
{
    tPathSlot* slot = &gPathSlots[index];
    if (slot->IsBank) {
        SNDbankremove(slot->Handle);
        if (slot->Buffer) {
            REAL__MEM_free(slot->Buffer);
        }
    } else {
        SNDSTRM_destroy(slot->Handle);
    }
    slot->Handle = -1;
    slot->Stream = -1;
    slot->Request = -1;
    slot->Patch = -1;
    slot->Pending = -1;
    slot->IsBank = 0;
    slot->Name[0] = 0;
    slot->Buffer = 0;
}

int pathxSND_canqueue(int index)
{
    tPathSlot* slot = &gPathSlots[index];
    if (slot->IsBank) {
        return 1;
    }
    SNDSTREAMSTATUS status;
    SNDSYS_entercritical();
    int result = SNDSTRM_status(slot->Handle, &status);
    SNDSYS_leavecritical();
    if (result < 0) {
        return 1;
    }
    if (status.outstandingrequests >= 2) {
        return 0;
    }
    SNDREQUESTSTATUS request;
    SNDSYS_entercritical();
    result = SNDSTRM_requeststatus(status.currentrequest, &request);
    SNDSYS_leavecritical();
    if (result < 0 || request.state == REQUESTSTATE_FINISHED) {
        return 1;
    }
    if (request.state == REQUESTSTATE_PLAYING && request.timebuffered >= request.timetoend) {
        return 1;
    }
    return 0;
}

int GetPathTimeRemaining(int index)
{
    tPathSlot* slot = &gPathSlots[index];
    int result;
    if (slot->IsBank) {
        SNDSYS_entercritical();
        result = SNDtimeremaining(gPathSlots[index].Stream) * 10;
        SNDSYS_leavecritical();
    } else {
        SNDSTREAMSTATUS status;
        SNDSYS_entercritical();
        SNDSTRM_status(slot->Handle, &status);
        SNDSYS_leavecritical();
        result = status.timebuffered;
    }
    return result < 0 ? 0 : result;
}

// Starts the PATH player: clears the 24 slots, installs the library's callbacks and hooks.
void pathxSND_create(int (*timerCallback)(), void (*callback)(), void (*shutdown)())
{
    for (unsigned int i = 0; i < NUM_PATH_SLOTS; i++) {
        gPathSlots[i].Handle = -1;
        gPathSlots[i].Stream = -1;
        gPathSlots[i].Request = -1;
        gPathSlots[i].Patch = -1;
        gPathSlots[i].Pending = -1;
        gPathSlots[i].IsBank = 0;
        gPathSlots[i].Name[0] = 0;
        gPathSlots[i].Buffer = 0;
    }
    gpSndUpdateHook = timerCallback;
    gMusicShutdownCallback = shutdown;
    gMusic100HzCallback = callback;
    SYNCTASK_add(SND_timer, 1, 0);
    SYNCTASK_add(SND_update, 5, 100);
}

void pathxSND_destroy()
{
    if (gpSndUpdateHook) {
        SYNCTASK_del(SND_timer);
        SYNCTASK_del(SND_update);
        gpSndUpdateHook = 0;
        if (gMusicShutdownCallback) {
            gMusicShutdownCallback();
        }
        gMusicShutdownCallback = 0;
        gMusic100HzCallback = 0;
    }
}

// Descriptive name: what SNDBANK_patchinfo fills in after the format. Size 0x20 (from the stack frame).
struct tPatchInfo {
    unsigned int Samples;
    int Unknown04[7];
};

// Gives the slot's current time and time to its end, in ms; returns its request, or an error.
int pathxSND_getposition(int index, int* currentTime, int* timeToEnd)
{
    SNDSTREAMSTATUS status;
    SNDREQUESTSTATUS request;
    int result;
    tPathSlot* slot = &gPathSlots[index];
    *currentTime = -1;
    *timeToEnd = -1;
    if (slot->Handle < 0) {
        return SNDERR_BADPARAM;
    }
    if (slot->IsBank) {
        if (gPathSlots[index].Patch < 0) {
            return SNDERR_BADPARAM;
        }
        unsigned short format[8]; // the sample rate first
        char info[0x70];
        tPatchInfo patch;
        result = SNDBANK_patchinfo(slot->Handle, gPathSlots[index].Patch, format, info, &patch.Samples);
        if (result >= 0) {
            SNDSYS_entercritical();
            *timeToEnd = SNDtimeremaining(gPathSlots[index].Stream);
            SNDSYS_leavecritical();
            if (*timeToEnd < 0) {
                return *timeToEnd;
            }
            *timeToEnd *= 10;
            *currentTime = static_cast<int>(static_cast<float>(patch.Samples) / format[0] * 1000.0f) - *timeToEnd;
            return gPathSlots[index].Stream;
        }
        return result;
    }
    SNDSYS_entercritical();
    result = SNDSTRM_status(slot->Handle, &status);
    if (result >= 0) {
        result = SNDSTRM_requeststatus(status.currentrequest, &request);
    }
    SNDSYS_leavecritical();
    if (result < 0) {
        return result;
    }
    *currentTime = request.currenttime;
    *timeToEnd = request.timetoend;
    return status.currentrequest;
}

// Queues a file on a PATH slot, or plays a bank sound on it.
int pathxSND_play(int index, int priority, const char* name, unsigned int key, signed char volume, signed char patch,
                  signed char purge)
{
    int result;
    if (volume >= 0) {
        gPathSlots[index].Opts.vol = volume;
        pathxSND_setvolume(index, volume);
    }
    if (gPathSlots[index].IsBank) {
        gPathSlots[index].Patch = key + patch - 1;
        SNDSYS_entercritical();
        result = SNDBANK_play(gPathSlots[index].Handle, gPathSlots[index].Patch, &gPathSlots[index].Opts);
        SNDSYS_leavecritical();
        gPathSlots[index].Stream = result;
    } else {
        if (purge) {
            SNDSTRM_purge(gPathSlots[index].Handle);
        }
        result = SNDSTRM_queuefile(gPathSlots[index].Handle, priority, name, key * 4);
        gPathSlots[index].Request = result;
    }
    return result;
}

void pathxSND_releasehold(int index, int hold)
{
    if (!gPathSlots[index].IsBank) {
        SNDSTRM_modifyhold(gPathSlots[index].Request, hold);
    }
}

int pathxSND_fade(int index, int volume, int time)
{
    SNDSYS_entercritical();
    gPathSlots[index].Pending = volume;
    int result;
    if (gPathSlots[index].IsBank) {
        result = SNDautovol(gPathSlots[index].Stream, time / 10, volume);
    } else {
        result = SNDSTRM_autovol(gPathSlots[index].Handle, time, volume);
    }
    SNDSYS_leavecritical();
    return result;
}

int pathxSND_setvolume(int index, int volume)
{
    return 0;
}

int pathxSND_pause(int index, signed char pause)
{
    unsigned short pitch;
    if (pause) {
        pitch = 0;
        gPathSlots[index].SavedPitch = gPathSlots[index].Opts.pitchmult;
    } else {
        pitch = gPathSlots[index].SavedPitch;
    }
    SNDSYS_entercritical();
    if (gPathSlots[index].IsBank) {
        SNDpitchmult(gPathSlots[index].Stream, pitch);
    } else {
        SNDSTRM_pitchmult(gPathSlots[index].Handle, pitch);
    }
    SNDSYS_leavecritical();
    return 0;
}

int pathxSND_stop(int index)
{
    SNDSYS_entercritical();
    if (gPathSlots[index].IsBank) {
        SNDstop(gPathSlots[index].Stream);
    } else {
        SNDSTRM_purge(gPathSlots[index].Handle);
    }
    SNDSYS_leavecritical();
    return 0;
}

// Nothing refers to this.
int D_00343138 = 0;
int (*gpSndUpdateHook)() = 0;
void (*gMusic100HzCallback)() = 0;
void (*gMusicShutdownCallback)() = 0;
const char* kpMusicConfigFilename = "data/config/music.inf";
const char* kpMusicMapFilename = "data/config/musicmap.inf";

// Descriptive name: Creates the stream object for a song.
cMusicStream* NewSongInstance(const char* path, const char* name, cMonitor* monitor, signed char volume,
                              float* volControl, int bank)
{
    return new cMusicStream(path, name, monitor, volume, volControl, bank);
}

// Reads the song's section of music.inf and starts the PATH player on its files.
cMusicStream::cMusicStream(const char* path, const char* name, cMonitor* monitor, signed char volume, float* volControl,
                           int bank)
    : mHandle(-1), mpStreamBuffer(0), mBank(bank), mpVolControl(volControl), mVolume(volume), mFadingOut(0),
      mNumBankData(0), mTransitioning(0), mBPM(120.0f), mBeatsPerMeasure(4), mMeasuresPerBar(2), mPhrasesPerBank(4),
      NumSectionPhrases(2), mBeatsPerPhrase(8), mPhraseAlign(16), mDelayCount(0), mDelayFeedback(90), mDelayTime(100),
      mDelayLevel(50), mPathLevel(100), mAsyncLevel(100)
{
    mpStreamBuffer = new char[PATH_STREAM_BUFFER_SIZE];
    gMusicSys->mParser.rewind();
    if (gMusicSys->mParser.FindSection(name)) {
        while (!gMusicSys->mParser.IsEOF()) {
            char* key = gMusicSys->mParser.GetName();
            gMusicSys->mParser.AssignString("PATHDATA", mPathData);
            gMusicSys->mParser.AssignString("MUSDATA", mMusData);
            gMusicSys->mParser.AssignFloat("BPM", &mBPM);
            gMusicSys->mParser.AssignInt("BeatsPerMeasure", &mBeatsPerMeasure);
            gMusicSys->mParser.AssignInt("MeasuresPerBar", &mMeasuresPerBar);
            gMusicSys->mParser.AssignInt("PhrasesPerbank", reinterpret_cast<int*>(&mPhrasesPerBank));
            gMusicSys->mParser.AssignInt("BeatsPerPhrase", &mBeatsPerPhrase);
            gMusicSys->mParser.AssignInt("PhraseAlign", &mPhraseAlign);
            gMusicSys->mParser.AssignInt("DelayCount", &mDelayCount);
            gMusicSys->mParser.AssignInt("DelayTime", &mDelayTime);
            gMusicSys->mParser.AssignInt("DelayFeedback", &mDelayFeedback);
            gMusicSys->mParser.AssignInt("DelayLevel", &mDelayLevel);
            gMusicSys->mParser.AssignInt("PathLevel", &mPathLevel);
            gMusicSys->mParser.AssignInt("AsyncLevel", &mAsyncLevel);
            if (mNumBankData < static_cast<int>(sizeof(mLoopData) / sizeof(mLoopData[0])) && // ONLINE
                gMusicSys->mParser.AssignString("LOOPDATA", mLoopData[mNumBankData])) {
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
    if (mBPM < 1.0f) { // ONLINE: whatever the file has, here and in the two below
        mBPM = 120.0f;
    }
    char file[256];
    snprintf(file, sizeof(file), "%s%s", path, mPathData);
    if (PATH_validmapfile(mPathFile, FILE_loadat(file, mPathFile, sizeof(mPathFile)))) { // ONLINE: checked first
        PATH_addmapfile(mPathFile);
    }
    snprintf(file, sizeof(file), "%s%s", path, mMusData);
    monitor->OPTS_ScaleVol(mPathLevel / 100.0f);
    mHandle = PATH_createstream(0, 0, file, 500, monitor->OPTS_Current(), 2, 150, mpStreamBuffer, PATH_STREAM_BUFFER_SIZE);
}

cMusicStream::~cMusicStream()
{
    gMusicSys->ASYNCSYS_Cancel(mBank);
    if (mHandle >= 0) {
        PATH_destroy(mHandle);
    }
    if (mpStreamBuffer) {
        delete[] mpStreamBuffer;
    }
}

void cMusicStream::Pause()
{
    SNDSYS_entercritical();
    SNDSTRM_pitchmult(GetHandle(), 0);
    SNDSYS_leavecritical();
}

void cMusicStream::Resume()
{
    SNDSYS_entercritical();
    SNDSTRM_pitchmult(GetHandle(), SOUND_PITCH_NORMAL);
    SNDSYS_leavecritical();
}

void cMusicStream::sendEvent(int event)
{
    if (mHandle >= 0) { // ONLINE: without its files there is no player
        PATH_event(mHandle, event, 0);
    }
}

void cMusicStream::sendUrgentEvent(int event)
{
    if (mHandle >= 0) { // ONLINE: without its files there is no player
        PATH_event(mHandle, event, 1);
    }
}

void cMusicStream::SetControl(int level)
{
    if (mHandle >= 0) { // ONLINE: without its files there is no player
        PATH_control(mHandle, level);
    }
}

void cMusicStream::SetLatency(int latency)
{
    if (mHandle >= 0) { // ONLINE: without its files there is no player
        PATH_latency(mHandle, latency);
    }
}

void cMusicStream::updateVolume()
{
    if (mFadingOut == 0) {
        float volume;
        if (mpVolControl) {
            volume = mVolume * (mPathLevel / 100.0f) * *mpVolControl;
        } else {
            volume = mVolume * (mPathLevel / 100.0f);
        }
        volume *= gMusicScaling;
        SNDSYS_entercritical();
        int handle = GetHandle();
        signed char level = static_cast<signed char>(SNDOPTS_FMAX(SNDOPTS_MIN(volume, 127.0f), 0.0f));
        SNDSTRM_vol(handle, level);
        SNDSYS_leavecritical();
    }
}

void cMusicStream::FadeOut(float seconds)
{
    SNDSYS_entercritical();
    SNDSTRM_autovol(GetHandle(), static_cast<int>(seconds * 1000.0f), 0);
    SNDSYS_leavecritical();
    mFadingOut = 1;
}

int cMusicStream::GetHandle()
{
    int slot = PATH_getplayer(mHandle);
    return slot >= 0 ? gPathSlots[slot].Handle : -1; // ONLINE: without its files there is no player
}

int cMusicStream::GetRandomBank()
{
    return mNumBankData > 0 ? SoundSys->SndRand() % mNumBankData : 0; // ONLINE: without any, the first
}

int cMusicStream::pickPhraseOffset(int section, int uberBeat)
{
    if (mPhrasesPerBank < 2 || NumSectionPhrases < 1) { // ONLINE: whatever the file has
        return 0;
    }
    if (!section) {
        if (!uberBeat) {
            return (SoundSys->SndRand() % (mPhrasesPerBank - 1)) * mPhraseAlign;
        }
    } else if (!uberBeat) {
        return (SoundSys->SndRand() % NumSectionPhrases + mPhrasesPerBank) * mPhraseAlign;
    }
    return (mPhrasesPerBank - 1) * mPhraseAlign;
}

int cMusicStream::getPlayingNode()
{
    PATHSTATUS info = {};
    PATH_status(mHandle, &info);
    return info.playingnode;
}

int cMusicStream::GetStatus(SNDSTREAMSTATUS* overhead)
{
    return SNDSTRM_status(GetHandle(), overhead);
}

void cMusicStream::GetRequestStatus(SNDREQUESTSTATUS* status)
{
    SNDSTREAMSTATUS overhead;
    GetStatus(&overhead);
    SNDSTRM_requeststatus(overhead.currentrequest, status);
}

float cMusicStream::GetCurrentTime()
{
    SNDREQUESTSTATUS status;
    GetRequestStatus(&status);
    if (status.state == REQUESTSTATE_PLAYING) {
        return status.currenttime;
    }
    return 0.0f;
}

float cMusicStream::GetTimeToEnd()
{
    SNDREQUESTSTATUS status;
    GetRequestStatus(&status);
    if (status.state == REQUESTSTATE_PLAYING) {
        return status.timetoend;
    }
    return GetBarLength();
}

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

int cMusicStream::IsLoopBankBusy(cBankManager* banks)
{
    if (!mTransitioning) {
        if (!banks->BANK_InUse(mBank)) {
            return 0;
        }
    }
    return 1;
}

void cMusicStream::ApplyDelay(cMusicSys* sys)
{
    sys->mDelay[sys->mInst].mCount = mDelayCount;
    sys->mDelay[sys->mInst].mFeedback = mDelayFeedback;
    sys->mDelay[sys->mInst].mTime = mDelayTime;
}

// Descriptive name: the path of data/config/music.inf, as SSX 3's kpMusicConfigFilename.
extern const char* kpMusicConfigFilename;

cMusicSys::cMusicSys(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode)
    : cStreamSys(MaxBanks, numStreams, audioMode), mParser(kpMusicConfigFilename, 0)
{
    mNumSongs = 0;
    NumActiveSongs = 0;
    CurrentSong = 0;
    ActiveSongMask = 0;
    mSongInstance = 0;
    mSongPlaying = 0;
    PhraseSection = 0;
    BeatTracking = 0;
    FrontEndPart = MUSIC_TITLE;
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
    while (mNumSongs < MAX_SONGS && (section = mParser.FindNextSection()) != 0) {
        if (stricmp_(section, "GLOBAL") == 0) {
            continue;
        }
        ActiveSongMask |= 1 << mNumSongs;
        snprintf(SongNames[mNumSongs], sizeof(SongNames[0]), "%s", section); // ONLINE: strcpy in the game
        while (!mParser.IsEOF()) {
            if (stricmp_(mParser.GetName(), "LOOPDATA") == 0) {
                snprintf(mLoopPaths[mNumSongs], sizeof(mLoopPaths[0]), "%s", mBasePath);
                char* path = mLoopPaths[mNumSongs];
                mParser.AssignString("LOOPDATA", path + strlen(path),
                                     static_cast<int>(sizeof(mLoopPaths[0]) - strlen(path)));
                break;
            }
        }
        mNumSongs++;
    }
}

cMusicSys::~cMusicSys()
{
    if (mSongInstance) {
        delete mSongInstance;
    }
    gMusicSys = 0;
}

// Descriptive name: the path of data/config/musicmap.inf.
extern const char* kpMusicMapFilename;

void cMusicSys::SetSectionSongs(const char* section)
{
    FileParser file(kpMusicMapFilename, MEMF_FROMTOP);
    ActiveSongMask = 0;
    NumActiveSongs = 0;
    if (file.FindPartialSection(section)) {
        file.SkipSectionNames();
        while (!file.IsEOF() && getNumActiveSongs() < MAX_ACTIVE_SONGS) {
            if (stricmp_("SONG", file.GetName()) == 0) {
                char song[64];
                file.AssignString("SONG", song);
                for (int i = 0; i < mNumSongs; i++) {
                    if (strstr(SongNames[i], song)) {
                        ActiveSongMask |= 1 << i;
                        NumActiveSongs++;
                        break;
                    }
                }
            }
        }
    }
    if (ActiveSongMask == 0) {
        ActiveSongMask = 1;
        NumActiveSongs++;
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
    FrontEndPart = MUSIC_TITLE;
    if (name) {
        mSongInstance = NewSongInstance(mBasePath, name, this, volume, volControl, bank);
    } else {
        mSongInstance = NewSongInstance(mBasePath, SongNames[CurrentSong], this, volume, volControl, bank);
    }
    MUSIC_LoadLoopBank();
    mSongPlaying = 1;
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

void cMusicSys::MUSIC_Stop()
{
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatMonitorCallback));
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatCallback));
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_LoopBankFreeCallback));
    if (mSongInstance) {
        ASYNCSYS_Cancel(mSongInstance->mBank);
    }
    MUSIC_Resume();
    delete mSongInstance;
    mSongInstance = 0;
    mSongPlaying = 0;
}

void cMusicSys::MUSIC_Event(int event)
{
    if (event == RACE_MUSIC_FINISH && mSongPlaying == 0) {
        return;
    }
    if (mSongInstance) {
        mSongInstance->sendEvent(event);
    }
    if (event == RACE_MUSIC_FINISH) {
        mSongPlaying = 0;
    }
}

void cMusicSys::sendUrgentEvent(int event)
{
    if (event == RACE_MUSIC_FINISH && mSongPlaying == 0) {
        return;
    }
    if (mSongInstance) {
        mSongInstance->sendUrgentEvent(event);
    }
    if (event == RACE_MUSIC_FINISH) {
        mSongPlaying = 0;
    }
}

void cMusicSys::SetControl(int level)
{
    if (mSongInstance) {
        mSongInstance->SetControl(level);
    }
}

// Nothing calls this: that the argument is a latency comes from the stream's function only.
void cMusicSys::SetLatency(int latency)
{
    if (mSongInstance) {
        mSongInstance->SetLatency(latency);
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

void cMusicSys::MUSIC_FadeVolume(signed char volume, float seconds)
{
    if (mSongInstance && volume != mSongInstance->mVolume) {
        int current = mSongInstance->mVolume;
        mFadeStep = (volume - current) / 25 / seconds;
        mFadeVolume = current;
        mFadeTarget = volume;
        // 25 steps a second
        MONITOR_Create(40, static_cast<tMonitorCallback>(&cMusicSys::MUSIC_FadeVolumeCallback), 0, 0, 0, 0, 0);
    }
}

int cMusicSys::MUSIC_FadeVolumeCallback(cMonitorInstance* instance)
{
    float step = mFadeStep;
    mFadeVolume += step;
    if ((step > 0.0f && mFadeVolume < mFadeTarget) || (step < 0.0f && mFadeVolume > mFadeTarget)) {
        mSongInstance->SetVolume(static_cast<int>(mFadeVolume));
        return 0;
    }
    mSongInstance->SetVolume(mFadeTarget);
    return 1;
}

int cMusicSys::getNumActiveSongs()
{
    int count = 0;
    unsigned int mask = ActiveSongMask;
    while (mask) {
        count += mask & 1;
        mask >>= 1;
    }
    return count;
}

void cMusicSys::MUSIC_SelectSong(int index)
{
    CurrentSong = -1;
    MUSIC_NextSong();
    for (int i = 0; i < index; i++) {
        MUSIC_NextSong();
    }
}

void cMusicSys::MUSIC_PrevSong()
{
    int last = mNumSongs - 1;
    int mask = ActiveSongMask;
    int song = CurrentSong;
    do {
        CurrentSong = song - 1;
        if (song - 1 < 0) {
            CurrentSong = last;
        }
        song = CurrentSong;
    } while (!((mask >> song) & 1));
}

void cMusicSys::MUSIC_NextSong()
{
    int count = mNumSongs;
    int mask = ActiveSongMask;
    int song = CurrentSong;
    do {
        CurrentSong = song + 1;
        if (!(song + 1 < count)) {
            CurrentSong = 0;
        }
        song = CurrentSong;
    } while (!((mask >> song) & 1));
}

void cMusicSys::updateVolume()
{
    if (mSongInstance) {
        mSongInstance->updateVolume();
    }
}

void cMusicSys::MUSIC_LoadLoopBank()
{
    cMusicStream* stream = mSongInstance;
    if (stream) {
        int bank = stream->mBank;
        if (stream->mNumBankData) {
            if (stream->mNumBankData == 1 && BANK_Used(bank)) {
                return;
            }
            int index = stream->GetRandomBank();
            char path[256];
            snprintf(path, sizeof(path), "%s%s", mBasePath, mSongInstance->mLoopData[index]);
            BANK_AsyncLoad(bank, path, MEMF_FROMTOP);
        }
    }
}

void cMusicSys::MUSIC_StartBeatMonitor(int force)
{
    cMusicStream* stream = mSongInstance;
    if (stream && !stream->mTransitioning && (!force ? !BeatTracking : (BeatRestart = 1))) {
        stream->mTransitioning = 1;
        MONITOR_Create(0, static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatMonitorCallback), 0, 0, 0, 0, 0);
    }
}

void cMusicSys::MUSIC_StopBeatMonitor(int force)
{
    if (mSongInstance && (force || !BeatTracking)) {
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatMonitorCallback));
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatCallback));
        MUSIC_ClearBeatMonitor();
    }
}

int cMusicSys::MUSIC_BeatCallback(cMonitorInstance* instance)
{
    return MusicBeatCallback(instance);
}

void cMusicSys::MUSIC_QueueBeat(cMusicStream* stream)
{
    if (mSongInstance) {
        float beatLength = stream->GetBeatLength();
        float timeLeft = stream->GetTimeToNextBeat();
        int beat = stream->GetCurrentBeat() + 1;
        int offset = stream->pickPhraseOffset(PhraseSection, BeatTracking);
        MONITOR_Create(static_cast<int>(timeLeft), static_cast<tMonitorCallback>(&cMusicSys::MUSIC_BeatCallback),
                       mSongInstance, offset, beat, static_cast<int>(beatLength), 0);
    }
}

void cMusicSys::MUSIC_ClearBeatMonitor()
{
    mSongInstance->mTransitioning = 0;
}

int cMusicSys::MUSIC_BeatMonitorCallback(cMonitorInstance* instance)
{
    cMusicStream* stream = mSongInstance;
    switch (cBankManager::mBank[stream->mBank].mBankStatus) {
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

int cMusicSys::MUSIC_LoopBankFreeCallback(cMonitorInstance* instance)
{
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

void cMusicSys::playTitleMusic()
{
    if (FrontEndPart != MUSIC_TITLE) {
        MUSIC_Event(MUSIC_TITLE);
        FrontEndPart = MUSIC_TITLE;
    }
}

void cMusicSys::playModeSelectMusic()
{
    if (FrontEndPart != MUSIC_MODE_SELECT) {
        MUSIC_Event(MUSIC_MODE_SELECT);
        FrontEndPart = MUSIC_MODE_SELECT;
    }
}

void cMusicSys::playCharacterMusic()
{
    if (FrontEndPart != MUSIC_CHARACTER) {
        MUSIC_Event(MUSIC_CHARACTER);
        FrontEndPart = MUSIC_CHARACTER;
    }
}

void cMusicSys::playEventMusic()
{
    if (FrontEndPart != MUSIC_EVENT) {
        MUSIC_Event(MUSIC_EVENT);
        FrontEndPart = MUSIC_EVENT;
    }
}

void cMusicSys::playOptionsMusic()
{
    if (FrontEndPart != MUSIC_OPTIONS) {
        MUSIC_Event(MUSIC_OPTIONS);
        FrontEndPart = MUSIC_OPTIONS;
    }
}

void cMusicSys::playDVDContentMusic()
{
    if (FrontEndPart != MUSIC_DVD_CONTENT) {
        MUSIC_Event(MUSIC_DVD_CONTENT);
        FrontEndPart = MUSIC_DVD_CONTENT;
    }
}

void cMusicSys::fadeOutSong()
{
    MUSIC_FadeOut(4.0f);
}

void cMusicSys::startBeatTracking(cBoarder* rider)
{
    if (!BeatTracking) {
        MUSIC_StopBeatMonitor(0);
        BeatRider = rider;
        BeatTracking = 1;
        MUSIC_StartBeatMonitor(1);
    }
}

void cMusicSys::stopBeatTracking()
{
    if (BeatTracking) {
        MUSIC_StopBeatMonitor(1);
        BeatTracking = 0;
    }
}

int cMusicSys::getCurrentSongIndex()
{
    int count = 0;
    for (int i = 0; i < CurrentSong; i++) {
        count += (ActiveSongMask >> i) & 1;
    }
    return count;
}

// The loop bank file of the song with this index among the active ones; -1 gives the first song's.
char* cMusicSys::getActiveSongPath(int index)
{
    int song = 0;
    int active = -1;
    while (active != index && song < mNumSongs) {
        active += (ActiveSongMask >> song) & 1;
        if (active != index) {
            song++;
        }
    }
    return mLoopPaths[song];
}

cMusicSys* gMusicSys = 0;
tPathSlot gPathSlots[NUM_PATH_SLOTS] = { { 0 } };

} // namespace ssx::online::tricky::sound
