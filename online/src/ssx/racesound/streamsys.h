// Copied from SSX (2000)'s decomp (sound/streamsys.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#pragma once

#include "asyncsys.h"

namespace ssx::online::ssx1::sound {
// One playing audio stream (SSX 3's cStreamInstance, whose functions these are). This game's version is 0x5C
// bytes: the file name is 0x40 long and there is no memory type. Against Tricky's it has no IsBufferFilled,
// IsCurrRequestedRead, ReleaseHold or GetCurrActiveSampleHandle, GetRequestStatus takes the request only, and
// one function scales the base volume. Checked in sound/streamsys.
class cStreamInstance {
public:
    cStreamInstance(int handle);
    cStreamInstance(class cSndPlayOpts* opts, int memflags, int size);
    ~cStreamInstance();
    void SetBigFile(const char* path);
    void scaleBaseVolume(float scale); // scales mBaseVol (unnamed)
    void Set3DPosition(int Azimuth, int Elevation);
    void SetBaseVolume(int Vol);
    void SetPitch(int Pitch);
    void Update();
    int GetStatus(SNDSTREAMSTATUS* status);
    int GetRequestStatus(SNDREQUESTSTATUS* request);
    float GetTime();
    float GetTimeRemaining();
    bool Playing();
    float GetRequestLength();
    void Pause();
    void Resume();
    int Queue(int hold, const char* name, int offset);
    int Queue(int hold, int index, int offset);
    void Purge();
    int Requests();

    /* 0x00 */ char* mBuffer;
    /* 0x04 */ int mHandle;
    /* 0x08 */ signed char mBaseVol;
    /* 0x0C */ float* mVolumeScale; // when set, the volume is mBaseVol times this
    /* 0x10 */ char mFileName[0x40];
    /* 0x50 */ void* mBigHeader; // the sound file's header, freed with REAL__MEM_free (the name is in an assertion)
    /* 0x54 */ int mBigHandle;
    /* 0x58 */ int mQueuedTimeout; // counts the updates a request waits; the stream is purged once it passes 0x78
};

// The streaming system, the base of cSpeechSys. Only the members used by decompiled code are declared.
class cStreamSys : public cAsyncSys {
public:
    cStreamSys(int MaxBanks, int numStreams);
    ~cStreamSys();
    // Everything from here on forwards to the stream's instance and does nothing without one (SSX 3's names).
    void STREAM_CreateInstance(int stream, int memflags, int size);
    // Creates a stream under its own level of play options, with the given volume control.
    void STREAM_Create(int stream, float* volumeScale, int memflags, int size);
    void STREAM_SetBigFile(int stream, const char* path);
    void STREAM_Destroy(int stream); // deletes the stream's instance
    void STREAM_ScaleBaseVolume(int stream, float scale); // scales the stream's base volume (unnamed)
    void STREAM_Update();
    void STREAM_Pause();  // pauses every stream
    void STREAM_Resume(); // resumes every stream
    int STREAM_Queue(int stream, int hold, const char* name, int offset);
    int STREAM_Queue(int stream, int hold, int index, int offset);
    int STREAM_Requests(int stream);
    void STREAM_Purge(int stream); // stops the stream's playback
    float STREAM_TimeRemaining(int stream);
    float STREAM_RequestLength(int stream); // of the stream's current request
    int STREAM_Playing(int stream);
    int STREAM_ReleaseHoldCallback(cMonitorInstance* instance); // monitor callback: releases the hold on request mData1
    void STREAM_SetVolControl(int stream, float* volumeScale);
    void STREAM_SetBaseVolume(int stream, int volume);
    int STREAM_GetHandle(int stream);
    cStreamInstance* STREAM_GetInstance(int stream);

    // This game's offsets (checked in sound/streamsys's constructor and sound/musicsys).
    /* 0x35340 */ int mNumStreams;
    /* 0x35344 */ cStreamInstance** mStreamInstance; // "StreamArray"
};

} // namespace ssx::online::ssx1::sound
