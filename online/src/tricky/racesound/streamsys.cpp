// Copied from SSX Tricky's decomp (sound/streamsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "streamsys.h"

namespace ssx::online::tricky::sound {
// Descriptive names: how many requests a stream can have waiting, and how many packets of sound it holds.
enum { kStreamRequests = 8, kStreamPackets = 300 };

cStreamInstance::cStreamInstance(cSndPlayOpts* opts, int memflags, int size)
{
    mFileHeader = 0;
    mHandle = -1;
    mBigHandle = 0;
    mMemAllocType = memflags;
    mQueuedTimeout = 0;
    mVolumeScale = opts->OPTS_GetVolControl();
    mBaseVol = opts->OPTS_GetVol();
    if (mVolumeScale) {
        opts->OPTS_ScaleVol(*mVolumeScale);
    }
    int bytes = SNDSTRM_overhead(kStreamRequests, kStreamPackets) + size;
    mBuffer = new char[bytes];
    mHandle = SNDSTRM_create(opts->OPTS_Current(), kStreamRequests, kStreamPackets, mBuffer, bytes);
}

cStreamInstance::cStreamInstance(int handle)
{
    mHandle = handle;
    mBuffer = 0;
    mFileHeader = 0;
    mBigHandle = 0;
}

cStreamInstance::~cStreamInstance()
{
    if (mBuffer) {
        SNDSTRM_destroy(mHandle);
        if (mBuffer) {
            delete[] mBuffer;
        }
    }
    if (mFileHeader) {
        REAL__MEM_free(mFileHeader);
    }
}

// Opens a sound file's header, if the file exists.
void cStreamInstance::SetBigFile(const char* path)
{
    if (FILE_exists(path)) {
        snprintf(mFileName, sizeof(mFileName), "%s", path);
        REAL__MEM_free(mFileHeader); // ONLINE: of the one before
        mFileHeader = FILE_loadbigheader(mFileName, mMemAllocType);
    }
}

void cStreamInstance::Set3DPosition(int Azimuth, int Elevation)
{
    SNDSYS_entercritical();
    SNDSTRM_setazimuth(mHandle, Azimuth, Elevation);
    SNDSYS_leavecritical();
}

void cStreamInstance::SetBaseVolume(int Vol)
{
    mBaseVol = Vol;
}

void cStreamInstance::SetPitch(int Pitch)
{
    SNDSYS_entercritical();
    SNDSTRM_pitchmult(mHandle, Pitch);
    SNDSYS_leavecritical();
}

void cStreamInstance::Update()
{
    if (120 < mQueuedTimeout) {
        Purge();
        mQueuedTimeout = 0;
    } else if (mVolumeScale) {
        int volume = static_cast<int>(mBaseVol * *mVolumeScale);
        if (volume > 127) {
            volume = 127;
        }
        if (volume < 0) {
            volume = 0;
        }
        SNDSYS_entercritical();
        SNDSTRM_vol(mHandle, volume);
        SNDSYS_leavecritical();
    }
}

int cStreamInstance::GetStatus(SNDSTREAMSTATUS* status)
{
    SNDSYS_entercritical();
    int result = SNDSTRM_status(mHandle, status);
    SNDSYS_leavecritical();
    return result;
}

// The state of the request that is playing now.
int cStreamInstance::GetRequestStatus(SNDREQUESTSTATUS* request, SNDSTREAMSTATUS* status)
{
    SNDSTREAMSTATUS localStatus;
    if (!status) {
        status = &localStatus;
    }
    GetStatus(status);
    SNDSYS_entercritical();
    int result = SNDSTRM_requeststatus(status->currentrequest, request);
    SNDSYS_leavecritical();
    return result;
}

float cStreamInstance::GetTime()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request, 0);
    if (request.state == REQUESTSTATE_PLAYING) {
        return request.currenttime;
    }
    return 0.0f;
}

float cStreamInstance::GetTimeRemaining()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request, 0);
    if (request.state == REQUESTSTATE_PLAYING) {
        return request.timetoend;
    }
    return 0.0f;
}

bool cStreamInstance::IsBufferFilled(int time)
{
    SNDSTREAMSTATUS status;
    GetStatus(&status);
    return status.timebuffered >= time;
}

bool cStreamInstance::IsCurrRequestedRead()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request, 0);
    return request.state == REQUESTSTATE_QUEUED;
}

bool cStreamInstance::Playing()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request, 0);
    return request.state == REQUESTSTATE_PLAYING;
}

void cStreamInstance::ReleaseHold()
{
    SNDSTREAMSTATUS status;
    GetStatus(&status);
    SNDSTRM_modifyhold(status.currentrequest, 0);
}

int cStreamInstance::GetCurrActiveSampleHandle()
{
    SNDSTREAMSTATUS status;
    GetStatus(&status);
    if (status.outstandingrequests) {
        return status.currentrequest;
    }
    return -1;
}

void cStreamInstance::ReleaseHold(int request)
{
    SNDSTRM_modifyhold(request, 0);
}

float cStreamInstance::GetRequestLength()
{
    SNDREQUESTSTATUS request;
    GetRequestStatus(&request, 0);
    if (request.state == REQUESTSTATE_PLAYING) {
        return request.currenttime + request.timetoend;
    }
    return 0.0f;
}

// Stops playback by setting the pitch to zero.
void cStreamInstance::Pause()
{
    SNDSYS_entercritical();
    SNDSTRM_pitchmult(mHandle, 0);
    SNDSYS_leavecritical();
}

// Restores the normal pitch.
void cStreamInstance::Resume()
{
    SNDSYS_entercritical();
    SNDSTRM_pitchmult(mHandle, SOUND_PITCH_NORMAL);
    SNDSYS_leavecritical();
}

// Queues a file, or the named entry of the opened sound file.
int cStreamInstance::Queue(int priority, const char* name, int offset)
{
    if (mFileHeader) {
        int entryOffset;
        BIG_locateentry(mFileHeader, name, 0, &entryOffset, 0);
        return SNDSTRM_queuefile(mHandle, priority, mFileName, offset + entryOffset);
    }
    return SNDSTRM_queuefile(mHandle, priority, name, offset);
}

// Queues an entry of the opened sound file by number.
int cStreamInstance::Queue(int priority, int index, int offset)
{
    int request;
    if (mFileHeader) {
        int entryOffset;
        BIG_locateentry(mFileHeader, 0, index, &entryOffset, 0);
        request = SNDSTRM_queuefile(mHandle, priority, mFileName, offset + entryOffset);
    } else {
        request = 0;
    }
    return request;
}

void cStreamInstance::Purge()
{
    SNDSTRM_purge(mHandle);
}

int cStreamInstance::Requests()
{
    SNDSTREAMSTATUS status;
    GetStatus(&status);
    return status.outstandingrequests;
}

cStreamSys::cStreamSys(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode)
    : cMidiSys(MaxBanks, audioMode)
{
    mNumStreams = numStreams;
    mStreamInstance = new cStreamInstance*[numStreams];
    for (int i = 0; i < mNumStreams; i++) {
        mStreamInstance[i] = 0;
    }
}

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
    if (stream >= 0 && mStreamInstance[stream]) {
        mStreamInstance[stream]->SetBigFile(path);
    }
}

void cStreamSys::STREAM_Destroy(int stream)
{
    delete mStreamInstance[stream];
    mStreamInstance[stream] = 0;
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

int cStreamSys::STREAM_Queue(int stream, int priority, const char* name, int offset)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->Queue(priority, name, offset);
    }
    return -1;
}

int cStreamSys::STREAM_Queue(int stream, int priority, int index, int offset)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->Queue(priority, index, offset);
    }
    return -1;
}

int cStreamSys::STREAM_Requests(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->Requests();
    }
    return 0;
}

void cStreamSys::STREAM_Purge(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        mStreamInstance[stream]->Purge();
    }
}

float cStreamSys::STREAM_TimeRemaining(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->GetTimeRemaining();
    }
    return 0.0f;
}

float cStreamSys::STREAM_RequestLength(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->GetRequestLength();
    }
    return 0.0f;
}

bool cStreamSys::STREAM_IsBufferFilled(int stream, int time)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->IsBufferFilled(time);
    }
    return false;
}

bool cStreamSys::STREAM_IsCurrRequestedRead(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->IsCurrRequestedRead();
    }
    return false;
}

// True once a stream request is finished, or can't be queried.
bool cStreamSys::STREAM_IsRequestedDequeued(int request)
{
    SNDREQUESTSTATUS status;
    SNDSYS_entercritical();
    int result = SNDSTRM_requeststatus(request, &status);
    SNDSYS_leavecritical();
    bool done = false;
    if (status.state == REQUESTSTATE_FINISHED || result < 0) {
        done = true;
    }
    return done;
}

// True while a stream request plays.
bool cStreamSys::STREAM_IsRequestedPlaying(int request)
{
    SNDREQUESTSTATUS status;
    SNDSYS_entercritical();
    int result = SNDSTRM_requeststatus(request, &status);
    SNDSYS_leavecritical();
    return status.state == REQUESTSTATE_PLAYING && result >= 0;
}

int cStreamSys::STREAM_Playing(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->Playing();
    }
    return false;
}

void cStreamSys::STREAM_ReleaseHold(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        mStreamInstance[stream]->ReleaseHold();
    }
}

void cStreamSys::STREAM_ReleaseHold(int stream, int request)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        mStreamInstance[stream]->ReleaseHold(request);
    }
}

void cStreamSys::STREAM_SetVolControl(int stream, float* volumeScale)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        mStreamInstance[stream]->mVolumeScale = volumeScale;
    }
}

void cStreamSys::STREAM_SetBaseVolume(int stream, int volume)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        mStreamInstance[stream]->SetBaseVolume(volume);
    }
}

int cStreamSys::STREAM_GetHandle(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->mHandle;
    }
    return -1;
}

int cStreamSys::STREAM_GetCurrActiveSampleHandle(int stream)
{
    if (stream >= 0 && mStreamInstance[stream]) {
        return mStreamInstance[stream]->GetCurrActiveSampleHandle();
    }
    return -1;
}

cStreamInstance* cStreamSys::STREAM_GetInstance(int stream)
{
    return mStreamInstance[stream];
}

int cStreamSys::STREAM_ReleaseHoldCallback(cMonitorInstance* instance)
{
    SNDSTRM_modifyhold(instance->mData1, 0);
    return 1;
}

} // namespace ssx::online::tricky::sound
