// Copied from SSX Tricky's decomp (sound/speechsys.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_SPEECHSYS_H
#define TRICKY_SOUND_SOUND_SPEECHSYS_H

#include "musicsys.h"
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
// One loaded speech bank ("SpeechBank" is its allocation tag). Size 0x8C; Tricky's layout, not SSX 3's.
class cSpeechBank {
public:
    cSpeechBank();
    ~cSpeechBank();
    int IsBank(int bank);

    int mBank;
    char mName[0x80];
    void* mData;
    int mOwnsData; // nonzero: mData is freed with the bank
};

// The speech library's callback for a sample request: the bank holding it, or -1.
// PORT: the request is a pointer, to the library's own record (games/tricky/port; as SSX 3's port)
int findSpeechBank(const void* request);

// Makes a speech bank from its header, which is loaded from the bank's .hdr file when none is given. Returns 0 if there
// is no such file.
cSpeechBank* LoadSpeechBank(const char* name, void* header);

class cSpeechInstance;

// Descriptive names: the channels, and how many banks the speech library has room for.
enum { NUM_SPEECH_CHANNELS = 2, MAX_SPEECH_BANKS = 300 };

// A sample request for a channel: the bank and the offset in its data file (descriptive).
struct tSpeechSample {
    int mBank;
    int mOffset;
};

// The speech system.
class cSpeechSys : public cMusicSys {
public:
    cSpeechSys(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode);
    ~cSpeechSys();
    // Slot 14, filled by cBXAudio (SSX 3's name): plays a file on a stream at a position.
    virtual int PlayPositional(int stream, const char* name, int offset, t4vect* position, int priority, void* ptr,
                               float radius) = 0;
    void SPEECH_Init(); // starts the speech library and gives it its bank memory
    // Descriptive name: Deletes the speech channels and frees the bank memory.
    void SPEECH_Deinit();
    // Descriptive name: loads the settings of a speech channel.
    void SPEECH_LoadConfig(int index, const char* section);
    // Descriptive name: Finds a speech sample's bank in the channels and queues the sample.
    int SPEECH_FindBank(tSpeechSample* sample);
    // Descriptive name: turns a channel's timing against the other stream on or off.
    void SPEECH_SetSync(int index, int sync);
    // Descriptive name: -1 holds a channel's samples until they are released.
    void SPEECH_SetHold(int index, int hold);
    // Descriptive name: Sets the position, speaker and callback for a channel's speech request.
    void SPEECH_SetRequest(int index, t4vect* position, void (*callback)(int), int speaker, float radius);
    // Descriptive name: Clears the four requests of a speech channel.
    void SPEECH_ClearRequests(int index);
    // Descriptive name: Clears the channel's four requests, then purges its speech instance.
    void ClearAndPurge(int index);
    // Descriptive name: tells whether a speech channel is playing.
    int SPEECH_IsPlaying(int index);
    // Descriptive name: the stream of a speech channel, or -1.
    int SPEECH_GetStreamHandle(int index);
    // Descriptive name: Tells whether a speech channel has room for the next sample.
    int SPEECH_IsReady(int index);
    // Descriptive name: Updates the two speech channels.
    void SPEECH_Update();
    // Descriptive name: Creates a speech channel.
    void SPEECH_CreateChannel(int index, int stream, const char* section, float* volControl, int syncStream);

    cSpeechInstance** mSpeechInstance; // a two-pointer new[] array
    void* mBankMem; // "bank mem", set by the speech library start-up
    void (*mQueueSpeechCallback)(int);
    int mCallbackIndex;
};

// The speech system, set by its constructor. Descriptive name.
extern cSpeechSys* gpSpeechSys;
// Descriptive name: The number of speech banks loaded by all channels.
extern int gNumSpeechBanksLoaded;
// Descriptive name: Set while a speech channel's queue is played out.
extern int gPlayingOutSpeech;

// One speaking channel ("SpeechInstance" is its allocation tag). Tricky's layout, not SSX 3's.
class cSpeechInstance {
public:
    cSpeechInstance(int index, int stream, const char* section, float* volControl, int syncStream);
    void LoadConfig(int index, const char* section); // reads the channel's section of the speech config
    ~cSpeechInstance();
    // Descriptive name: Tells whether the channel has room for the next speech sample.
    int IsReady();
    // Descriptive name: finds the bank of a speech sample and queues the sample, or times it against the other stream.
    int FindBank(tSpeechSample* sample);
    // Descriptive name: Plays the channel's next speech when it is ready.
    void Update(int channel);
    void AddBank(const char* name, void* header);
    void Purge();
    int IsPlaying();
    // Descriptive name: turns the timing against the other stream on or off.
    void SetSync(int sync);
    // Descriptive name: -1 holds the samples until they are released.
    void SetHold(int hold);
    // Descriptive name. That the original had this function is a guess.
    void SetPosition(t4vect* position, void* speaker)
    {
        mPosition = position;
        mPtr = speaker;
    }

    int mStream;
    int mSyncStream; // descriptive name: the stream this one's samples are timed against, or -1
    char Unknown008[0x60]; // a text that only the constructor touches: it empties it
    char mBasePath[0x60]; // SSX 3's name
    struct {
        void* mData;
        bool mLoaded; // whether mData was loaded by itself, not found in the headers file
    } mSlots[4];
    int mNumSlots;
    int mNumBanks;
    cSpeechBank* mBanks[150];
    int mSync; // descriptive name: whether they are
    int mHold; // descriptive name: -1 holds the samples until they are released
    t4vect* mPosition;
    void* mPtr; // who speaks (a tSpeaker), or NARRATOR_CAN_STOP; the sound keeps it as its user pointer
    void* mSlotData[4]; // freed with REAL__MEM_free
    float mRadius; // size 0x36C
};

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_SPEECHSYS_H */
