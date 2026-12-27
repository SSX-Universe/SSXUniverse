// Copied from SSX (2000)'s decomp (sound/streamsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "streamsys.h"

namespace ssx::online::ssx1::sound {
// The sound library and the file library.

// Opens a stream with a buffer of size bytes besides what the library needs, for eight requests of 300 packets.
cStreamInstance::cStreamInstance(cSndPlayOpts* opts, int memflags, int size)
{
    mBigHeader = 0;
    mHandle = -1;
    mBigHandle = 0;
    mFileName[0] = 0;
    mQueuedTimeout = 0;
    mVolumeScale = opts->OPTS_GetVolControl();
    mBaseVol = opts->OPTS_GetVol();
    if (mVolumeScale) {
        opts->OPTS_ScaleVol(*mVolumeScale);
    }
    int bytes = SNDSTRM_overhead(8, 300) + size;
    mBuffer = new char[bytes];
    mHandle = SNDSTRM_create(opts->OPTS_Current(), 8, 300, mBuffer, bytes);
}

// Wraps a stream of somebody else's.
cStreamInstance::cStreamInstance(int handle)
{
    mHandle = handle;
    mBaseVol = 127;
    mVolumeScale = 0;
    mFileName[0] = 0;
    mQueuedTimeout = 0;
    mBuffer = 0;
    mBigHeader = 0;
    mBigHandle = 0;
}

// Ends the stream and frees its buffer and the header of its archive.
cStreamInstance::~cStreamInstance()
{
    if (mBuffer) {
        SNDSTRM_destroy(mHandle);
        if (mBuffer) {
            delete[] mBuffer;
        }
    }
    if (mBigHeader) {
        REAL__MEM_free(mBigHeader);
    }
}

// Opens a sound file's header.
void cStreamInstance::SetBigFile(const char* path)
{
    SoundSys->SndAssert(!mBigHeader, "!mBigHeader", "sound/newsound/streamsys.cpp", 61);
    libc__strcpy_newlib_(mFileName, path);
    if (mBigHeader) { // ONLINE
        REAL__MEM_free(mBigHeader);
    }
    mBigHeader = FILE_loadbigheader(mFileName, 0x10);
}

// Scales the base volume.
void cStreamInstance::scaleBaseVolume(float scale)
{
    float volume = mBaseVol * scale;
    volume = SNDOPTS_FMAX(SNDOPTS_MIN(volume, 127.0f), 0.0f);
    mBaseVol = static_cast<int>(volume);
}

void cStreamInstance::Set3DPosition(int Azimuth, int Elevation)
{
    SNDSTRM_setazimuth(mHandle, Azimuth, Elevation);
}

void cStreamInstance::SetBaseVolume(int Vol)
{
    mBaseVol = Vol;
}

void cStreamInstance::SetPitch(int Pitch)
{
    SNDSTRM_pitchmult(mHandle, Pitch);
}

// Purges a stream whose request has not started for over 120 updates, and applies the volume control.
void cStreamInstance::Update()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request);
    if (request.state == 0) {
        mQueuedTimeout++;
    } else if (request.state == 2) {
        mQueuedTimeout = 0;
    }
    if (0x78 < mQueuedTimeout) {
        Purge();
    } else if (mVolumeScale) {
        int volume = static_cast<int>(mBaseVol * *mVolumeScale);
        if (volume > 127) {
            volume = 127;
        }
        if (volume < 0) {
            volume = 0;
        }
        SNDSTRM_vol(mHandle, volume);
    }
}

int cStreamInstance::GetStatus(SNDSTREAMSTATUS* status)
{
    return SNDSTRM_status(mHandle, status);
}

// The state of the request that is playing now.
int cStreamInstance::GetRequestStatus(SNDREQUESTSTATUS* request)
{
    SNDSTREAMSTATUS status;
    GetStatus(&status);
    return SNDSTRM_requeststatus(status.currentrequest, request);
}

// How far the playing request is, in milliseconds; 0 when none plays.
float cStreamInstance::GetTime()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request);
    if (request.state == 2) {
        return request.currenttime;
    }
    return 0.0f;
}

// How much of the playing request is left, in milliseconds; 0 when none plays.
float cStreamInstance::GetTimeRemaining()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request);
    if (request.state == 2) {
        return request.timetoend;
    }
    return 0.0f;
}

bool cStreamInstance::Playing()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request);
    return request.state == 2;
}

// How long the playing request is, or 0.
float cStreamInstance::GetRequestLength()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request);
    if (request.state == 2) {
        return request.currenttime + request.timetoend;
    }
    return 0.0f;
}

// Stops playback by setting the pitch to zero.
void cStreamInstance::Pause()
{
    SNDSTRM_pitchmult(mHandle, 0);
}

// Restores the normal pitch.
void cStreamInstance::Resume()
{
    SNDSTRM_pitchmult(mHandle, 0x1000);
}

// Queues a file, or the named entry of the opened sound file.
int cStreamInstance::Queue(int hold, const char* name, int offset)
{
    if (hold) {
        mQueuedTimeout = -10000;
    } else {
        mQueuedTimeout = 0;
    }
    if (mBigHeader) {
        int entryOffset;
        BIG_locateentry(mBigHeader, name, 0, &entryOffset, 0);
        return SNDSTRM_queuefile(mHandle, hold, mFileName, offset + entryOffset);
    }
    return SNDSTRM_queuefile(mHandle, hold, name, offset);
}

// Queues an entry of the opened sound file by number.
int cStreamInstance::Queue(int hold, int index, int offset)
{
    if (hold) {
        mQueuedTimeout = -10000;
    } else {
        mQueuedTimeout = 0;
    }
    int request;
    if (mBigHeader) {
        int entryOffset;
        BIG_locateentry(mBigHeader, 0, index, &entryOffset, 0);
        request = SNDSTRM_queuefile(mHandle, hold, mFileName, offset + entryOffset);
    } else {
        request = 0;
    }
    return request;
}

// Stops the stream and drops its requests.
void cStreamInstance::Purge()
{
    SNDSTRM_purge(mHandle);
    mQueuedTimeout = 0;
}

// How many requests are waiting or playing.
int cStreamInstance::Requests()
{
    SNDSTREAMSTATUS status;
    GetStatus(&status);
    return status.outstandingrequests;
}

// PORT: the speech asks for the time left of a stream -1 when it plays no second one, and retail read the word before the
// array for it.
static inline bool portHasStream(const cStreamSys* sys, int stream)
{
    return stream >= 0 && stream < sys->mNumStreams && sys->mStreamInstance[stream];
}

// 95.80%: checked against the assembly; the behaviour is the same; retail copies numStreams before the base
// constructor's call, here after it
cStreamSys::cStreamSys(int MaxBanks, int numStreams)
    : cAsyncSys(MaxBanks)
{
    mNumStreams = numStreams;
    mStreamInstance = new cStreamInstance*[numStreams];
    for (int i = 0; i < mNumStreams; i++) {
        mStreamInstance[i] = 0;
    }
}

// Deletes the streams.
cStreamSys::~cStreamSys()
{
    for (int i = 0; i < mNumStreams; i++) {
        if (mStreamInstance[i] != 0) {
            delete mStreamInstance[i];
        }
    }
    if (mStreamInstance) {
        delete[] mStreamInstance;
    }
}

void cStreamSys::STREAM_CreateInstance(int stream, int memflags, int size)
{
    if (stream < 0 || stream >= mNumStreams) { // ONLINE
        return;
    }
    delete mStreamInstance[stream]; // ONLINE: what was there
    mStreamInstance[stream] = new cStreamInstance(this, memflags, size);
}

// Creates a stream under its own level of play options, with the given volume control.
void cStreamSys::STREAM_Create(int stream, float* volumeScale, int memflags, int size)
{
    OPTS_Open();
    OPTS_VolControl(volumeScale);
    STREAM_CreateInstance(stream, memflags, size);
    OPTS_Close();
}

void cStreamSys::STREAM_SetBigFile(int stream, const char* path)
{
    if (portHasStream(this, stream)) {
        mStreamInstance[stream]->SetBigFile(path);
    }
}

void cStreamSys::STREAM_Destroy(int stream)
{
    if (stream < 0 || stream >= mNumStreams) { // ONLINE
        return;
    }
    delete mStreamInstance[stream];
    mStreamInstance[stream] = 0;
}

void cStreamSys::STREAM_ScaleBaseVolume(int stream, float scale)
{
    if (portHasStream(this, stream)) {
        mStreamInstance[stream]->scaleBaseVolume(scale);
    }
}

void cStreamSys::STREAM_Update()
{
    for (int i = 0; i < mNumStreams; i++) {
        if (mStreamInstance[i]) {
            mStreamInstance[i]->Update();
        }
    }
}

void cStreamSys::STREAM_Pause()
{
    for (int i = 0; i < mNumStreams; i++) {
        if (mStreamInstance[i]) {
            mStreamInstance[i]->Pause();
        }
    }
}

void cStreamSys::STREAM_Resume()
{
    for (int i = 0; i < mNumStreams; i++) {
        if (mStreamInstance[i]) {
            mStreamInstance[i]->Resume();
        }
    }
}

int cStreamSys::STREAM_Queue(int stream, int hold, const char* name, int offset)
{
    if (portHasStream(this, stream)) {
        return mStreamInstance[stream]->Queue(hold, name, offset);
    }
    return 0;
}

int cStreamSys::STREAM_Queue(int stream, int hold, int index, int offset)
{
    if (portHasStream(this, stream)) {
        return mStreamInstance[stream]->Queue(hold, index, offset);
    }
    return 0;
}

int cStreamSys::STREAM_Requests(int stream)
{
    if (portHasStream(this, stream)) {
        return mStreamInstance[stream]->Requests();
    }
    return 0;
}

void cStreamSys::STREAM_Purge(int stream)
{
    if (portHasStream(this, stream)) {
        mStreamInstance[stream]->Purge();
    }
}

float cStreamSys::STREAM_TimeRemaining(int stream)
{
    if (portHasStream(this, stream)) {
        return mStreamInstance[stream]->GetTimeRemaining();
    }
    return 0.0f;
}

float cStreamSys::STREAM_RequestLength(int stream)
{
    if (portHasStream(this, stream)) {
        return mStreamInstance[stream]->GetRequestLength();
    }
    return 0.0f;
}

int cStreamSys::STREAM_Playing(int stream)
{
    if (portHasStream(this, stream)) {
        return mStreamInstance[stream]->Playing();
    }
    return 0;
}

int cStreamSys::STREAM_ReleaseHoldCallback(cMonitorInstance* instance)
{
    SNDSTRM_modifyhold(instance->mData1, 0);
    return 1;
}

void cStreamSys::STREAM_SetVolControl(int stream, float* volumeScale)
{
    if (portHasStream(this, stream)) {
        mStreamInstance[stream]->mVolumeScale = volumeScale;
    }
}

void cStreamSys::STREAM_SetBaseVolume(int stream, int volume)
{
    if (portHasStream(this, stream)) {
        mStreamInstance[stream]->SetBaseVolume(volume);
    }
}

int cStreamSys::STREAM_GetHandle(int stream)
{
    if (portHasStream(this, stream)) {
        return mStreamInstance[stream]->mHandle;
    }
    return -1;
}

cStreamInstance* cStreamSys::STREAM_GetInstance(int stream)
{
    return portHasStream(this, stream) ? mStreamInstance[stream] : 0; // ONLINE
}

} // namespace ssx::online::ssx1::sound
