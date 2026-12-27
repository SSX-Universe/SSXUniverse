// Copied from SSX (2000)'s decomp (sound/speechsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "controller.h"
#include "spch_internal.h"
#include "filecheck.h"
#include "spchpriv.h"

namespace ssx::online::ssx1::sound {
// The speech library's play function: hands the sample to the speech system.
int speechFindBank(SamplePlayInfo* info)
{
    tSpeechSample sample = { info->bank, info->pos };
    return gpSpeechSys->SPEECH_FindBank(&sample);
}

// Loads a bank's header and gives it to the speech library.
cSpeechBank::cSpeechBank(const char* path, const char* name)
{
    SoundSys->SndAssert(libc__strlen(name) < 0x40, "strlen(Name) < SNDMAXPATHLEN",
                          "sound/newsound/speechsys.cpp", 35);
    snprintf(mName, sizeof(mName), "%s%s", path, name);
    char file[0x100];
    snprintf(file, sizeof(file), "%s.hdr", mName);
    mHeader = FILE_loadz(file, 0);
    SoundSys->SndAssert(mHeader != 0, "mHeader != 0", "sound/newsound/speechsys.cpp", 42);
    mBank = SPCH_AddBank(mHeader);
}

cSpeechBank::~cSpeechBank()
{
    SPCH_FreeBank(mBank);
    REAL__MEM_free(mHeader);
}

int cSpeechBank::IsBank(int bank)
{
    return bank == mBank;
}

// A channel on the given stream, with what a section of speech.inf lists. With another stream to keep time with (-1
// for none), its samples can be made to start on that stream's ends (SetSync).
cSpeechInstance::cSpeechInstance(int index, int stream, const char* section, float* volControl, int syncStream)
{
    mStream = stream;
    mSyncStream = syncStream;
    mNumEventData = 0;
    mNumBanks = 0;
    mSync = 0;
    mPosition = 0;
    Unknown008[0] = 0;
    mBasePath[0] = 0;
    gpSpeechSys->STREAM_Create(mStream, volControl, 0, 0x20000);
    LoadConfig(index, section);
}

// Reads the section's file names, and loads its event file and banks.
void cSpeechInstance::LoadConfig(int index, const char* section)
{
    FileParser file("data/config/speech.inf", 0x10);
    if (file.FindPartialSection(section)) {
        file.SkipSectionNames();
        char path[0x100];
        char value[0x40];
        while (!file.IsEOF()) {
            char* key = file.GetName();
            if (stricmp_("BIGFILE", key) == 0) {
                file.AssignString("BIGFILE", value);
                gpSpeechSys->STREAM_SetBigFile(mStream, value);
            }
            if (stricmp_("BASEPATH", key) == 0) {
                file.AssignString("BASEPATH", mBasePath);
                snprintf(path, sizeof(path), "%seventdat\\event.dat", mBasePath);
                if (mNumEventData < 4) { // ONLINE: as many as there is room for, and whole ones
                    void* data = FILE_loadz(path, 0);
                    if (data && ValidEventFile(data, FILE_datasize(data))) {
                        mEventData[mNumEventData] = data;
                        SPCH_AddEventDB(static_cast<VoxDat*>(data), index);
                        mNumEventData++;
                    } else if (data) {
                        REAL__MEM_free(data);
                    }
                }
            }
            if (stricmp_("BANK", key) == 0) {
                SoundSys->SndAssert(mNumBanks < 60, "mNumBanks < MAXSPCHBANKS",
                                      "sound/newsound/speechsys.cpp", 109);
                file.AssignString("BANK", value);
                AddBank(value);
            }
            if (stricmp_("BANKPATH", key) == 0) {
                SoundSys->SndAssert(mNumBanks < 60, "mNumBanks < MAXSPCHBANKS",
                                      "sound/newsound/speechsys.cpp", 119);
                file.AssignString("BANKPATH", value);
                SoundSys->SndAssert(0, "0", "sound/newsound/speechsys.cpp", 145);
            }
        }
    }
}

// Frees the banks, the event data and the stream.
cSpeechInstance::~cSpeechInstance()
{
    int i;
    for (i = 0; i < mNumBanks; i++) {
        if (mBanks[i]) {
            delete mBanks[i];
        }
    }
    for (i = 0; i < mNumEventData; i++) {
        REAL__MEM_free(mEventData[i]);
    }
    gpSpeechSys->STREAM_Destroy(mStream);
}

// Whether a line can be queued: nothing is waiting, or the only one plays and has less than half a second left.
int cSpeechInstance::IsReady()
{
    int state = gpSpeechSys->STREAM_Requests(mStream);
    if (state == 0) {
        return 1;
    }
    if (state == 1) {
        if (gpSpeechSys->STREAM_Playing(mStream)) {
            if (static_cast<int>(gpSpeechSys->STREAM_TimeRemaining(mStream)) < 500) {
                return 1;
            }
            return 0;
        }
    }
    return 0;
}

// Plays the next event of the channel once it can take one.
void cSpeechInstance::Update(int value)
{
    if (IsReady()) {
        SPCH_Play(value);
    }
}

// Loads one more bank.
void cSpeechInstance::AddBank(const char* name)
{
    SoundSys->SndAssert(mNumBanks < 60, "mNumBanks < MAXSPCHBANKS", "sound/newsound/speechsys.cpp", 225);
    if (mNumBanks < 60) { // ONLINE: as many as there is room for
        mBanks[mNumBanks] = new cSpeechBank(mBasePath, name);
        mNumBanks++;
    }
}

// Plays a sample if its bank is one of the channel's; 0 if it isn't. With SetSync the sample is held back until 30 ms
// before the end of what the other stream plays, or of the next one when that is too near. The times are read before
// the test for a missing other stream, so without one the stream system is asked for stream -1, the word in front of
// its array.
int cSpeechInstance::FindBank(tSpeechSample* sample)
{
    for (int i = 0; i < mNumBanks; i++) {
        if (mBanks[i]->IsBank(sample->mBank)) {
            char name[0x100];
            snprintf(name, sizeof(name), "%s.dat", mBanks[i]->mName);
            int handle;
            // A bug of retail's: mSyncStream is -1 for the front end's channel and the riders' (cBXAudio), and both calls
            // look at the pointer before the first of the streams. The two times aren't used then.
            int length = static_cast<int>(gpSpeechSys->STREAM_RequestLength(mSyncStream));
            int otherTime = static_cast<int>(gpSpeechSys->STREAM_TimeRemaining(mSyncStream));
            int time = static_cast<int>(gpSpeechSys->STREAM_TimeRemaining(mStream));
            int difference = abs(time - otherTime);
            if (gpSpeechSys->STREAM_Requests(mStream) && mSync && mSyncStream != -1) {
                if (!gpSpeechSys->STREAM_Playing(mStream)) {
                    return gpSpeechSys->PlayPositional(mStream, name, sample->mOffset, mPosition);
                } else {
                    if (otherTime > 300) {
                        if (difference >= 40) {
                            int wait = otherTime;
                            if (otherTime - 30 < time) {
                                wait += length;
                            }
                            wait -= 30;
                            handle = gpSpeechSys->STREAM_Queue(mStream, -1, name, sample->mOffset);
                            gpSpeechSys->MONITOR_Create(
                                wait, static_cast<tMonitorCallback>(&cStreamSys::STREAM_ReleaseHoldCallback), 0,
                                handle, 0, 0, 0);
                            return handle;
                        }
                        return gpSpeechSys->PlayPositional(mStream, name, sample->mOffset, mPosition);
                    } else {
                        otherTime -= 30;
                        otherTime += length;
                        handle = gpSpeechSys->STREAM_Queue(mStream, -1, name, sample->mOffset);
                        gpSpeechSys->MONITOR_Create(
                            otherTime, static_cast<tMonitorCallback>(&cStreamSys::STREAM_ReleaseHoldCallback), 0,
handle,
                            0, 0, 0);
                        return handle;
                    }
                }
            } else if (mSync && mSyncStream != -1) {
                otherTime -= 30;
                if (otherTime < 300) {
                    otherTime += length;
                }
                handle = gpSpeechSys->STREAM_Queue(mStream, -1, name, sample->mOffset);
                gpSpeechSys->MONITOR_Create(otherTime,
                                           static_cast<tMonitorCallback>(&cStreamSys::STREAM_ReleaseHoldCallback), 0,
                                           handle, 0, 0, 0);
                return handle;
            }
            return gpSpeechSys->PlayPositional(mStream, name, sample->mOffset, mPosition);
        }
    }
    return 0;
}

void cSpeechInstance::SetSync(int value)
{
    mSync = value;
}

void cSpeechInstance::Purge()
{
    gpSpeechSys->STREAM_Purge(mStream);
}

cSpeechSys::cSpeechSys(int MaxBanks, int numStreams)
    : cMusicSys(MaxBanks, numStreams)
{
    gpSpeechSys = this;
    for (int i = 1; i >= 0; i--) {
        mSpeechInstance[i] = 0;
    }
}

cSpeechSys::~cSpeechSys()
{
}

void cSpeechSys::SPEECH_Init()
{
    int sampleDataRate = SPCH_GetSampleDataRate(0x5622, 0x10, 1);
    int random = gpSpeechSys->SndRand();
    bxLogPrint("SPCH_Init: rNum=%d\n", random);
    SPCH_Init(speechFindBank, random, sampleDataRate);
    SPCH_InitBankTable(60);
}

// Deletes both voices and ends the speech library.
void cSpeechSys::SPEECH_Deinit()
{
    for (int i = 0; i < 2; i++) {
        if (mSpeechInstance[i]) {
            delete mSpeechInstance[i];
        }
        mSpeechInstance[i] = 0;
    }
    SPCH_Deinit();
}

int cSpeechSys::SPEECH_IsReady(int index)
{
    if (mSpeechInstance[index]) {
        return mSpeechInstance[index]->IsReady();
    }
    return 0;
}

void cSpeechSys::SPEECH_Update()
{
    for (int i = 0; i < 2; i++) {
        if (mSpeechInstance[i]) {
            mSpeechInstance[i]->Update(i);
        }
    }
}

void cSpeechSys::SPEECH_CreateChannel(int index, int stream, const char* section, float* volControl, int syncStream)
{
    SoundSys->SndAssert(!mSpeechInstance[index], "!mSpeechInstance[Channel]", "sound/newsound/speechsys.cpp",
                          448);
    mSpeechInstance[index] = new cSpeechInstance(index, stream, section, volControl, syncStream);
}

void cSpeechSys::SPEECH_LoadConfig(int index, const char* section)
{
    if (mSpeechInstance[index]) {
        mSpeechInstance[index]->LoadConfig(index, section);
    }
}

// Offers the sample to each channel until one takes it; returns what that channel did.
int cSpeechSys::SPEECH_FindBank(tSpeechSample* sample)
{
    for (int i = 0; i < 2; i++) {
        if (mSpeechInstance[i]) {
            int result = mSpeechInstance[i]->FindBank(sample);
            if (result != 0) {
                return result;
            }
        }
    }
    return 0;
}

void cSpeechSys::SPEECH_SetSync(int index, int value)
{
    if (mSpeechInstance[index]) {
        mSpeechInstance[index]->SetSync(value);
    }
}

void cSpeechSys::SPEECH_SetPosition(int index, const t4vect* value)
{
    if (mSpeechInstance[index]) {
        mSpeechInstance[index]->mPosition = value;
    }
}

void cSpeechSys::SPEECH_Play(int index)
{
    SPCH_Play(index);
}

// Lets the speech library choose and drop what is queued, then stops the stream.
void cSpeechSys::ClearAndPurge(int index)
{
    if (mSpeechInstance[index]) {
        SPEECH_Play(index);
        mSpeechInstance[index]->Purge();
    }
}

// The unit's uninitialised data.
cSpeechSys* gpSpeechSys;

} // namespace ssx::online::ssx1::sound
