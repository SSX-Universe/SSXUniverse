// Copied from SSX 3 (the decomp's src/sound/speechsys.h).
#ifndef SOUND_SPEECHSYS_H
#define SOUND_SPEECHSYS_H

#include "sound/soundworld.h"

namespace ssx::online::ssx3::game {

// One loaded speech bank ("SpeechBank" is the retail allocation tag). Size 0x4C; only what decompiled code
// uses is declared.
class cSpeechBank {
public:
    cSpeechBank();
    ~cSpeechBank();
    bool IsBank(int bank); // true when bank is this one's handle

    int mBank;
    char mName[0x3C];
    char* mBaseName;
    void* mData;
    int mOwnsData; // nonzero: mData is freed with the bank
};

// Loads a speech bank, or returns 0 (sound/speechsys; not decompiled yet).
cSpeechBank* LoadSpeechBank(const char* name, const char* unknown, void* data); // descriptive name. PORT: unknown (the base name, unused) was an int

// One speaking channel ("SpeechInstance" is the retail allocation tag). Size 0x904; only what decompiled
// code uses is declared.
class cSpeechInstance {
public:
    cSpeechInstance(int index, int stream, const char* unknown1, float* unknown2, int unknown3, int unknown4);
    ~cSpeechInstance();
    // The number of banks loaded by all channels (name from a July 17 assert).
    static int mNumTotalBanks;
    // Starts a library speech request (an SPCHType_SampleRequestData*) on this channel's stream: the handle, or -1.
    int FindBank(const void* unknown); // descriptive name. PORT: the request is a pointer (was int)
    void Update(int index); // descriptive name
    void Choose(int value); // descriptive name
    void LoadConfig(int index, const char* unknown1, int unknown2); // descriptive name
    // Loads the speech headers from the archive at path (also used as a scratch buffer). 0 if that fails.
    int LoadSlot(int unknown1, char* path, int index, const char* unknown2); // descriptive name
    int IsReady(); // descriptive name
    void Purge(); // descriptive name
    void AddBank(const char* name, const char* unknown, void* data); // adds a bank. PORT: unknown was an int (a pointer into a stack buffer)
    int IsPlaying(); // descriptive name
    void SetUnknown8C4(int value); // descriptive name
    void SetPriority(int value); // descriptive name

    int mIndex;
    int mStream;
    int Unknown008;
    char Unknown00C[0x60];
    char mBasePath[0x60]; // the config file's BASEPATH
    struct {
        void* mData;
        int mLoaded;
    } mSlots[4];
    int mNumSlots;
    int mNumBanks;
    cSpeechBank* mBanks[500];
    int Unknown8C4;
    // Descriptive names: what FindBank passes to cSpeechSys::PlayPositional (SPEECH_PlayEntry sets them from the
    // queued entry).
    int mPriority; // the stream queue priority
    const t4Vector* mPosition; // the queued rider's position, or 0
    int mPtr; // the play options' ptr (OPTS_Ptr): the queued rider's identity
    void* mSlotData[4][2]; // freed with MEM_free
    float mRadius; // 0 or less: the default radius
    int mTwoPlayerPan; // the queued rider's isHuman()
    int mTwoPlayerSide; // the queued rider's ViewIndex, or -1
    int mChooseNext; // Update chooses the next sample while set, else plays it (descriptive name)
};

// The speech config file's name (small data).
extern const char* kpSpeechConfigFilename;

// The speech library's request callback (sound/speechsys; calls SPEECH_FindBank).
int findSpeechBank(const void* request);

// Set while SPEECH_ClearRequests silences a channel (small data).
extern int gSpeechEnabled;

// One of the speech system's ten entries (no source name). Size 0x20.
struct tSpeechEntry {
    int mActive;
    int mTimer; // counted down by SPEECH_UpdateEntries; the entry ends at 0
    int mChannel;
    int mEventID; // the speech event (SPCHType_SampleRequestData's eventSpec.eventID) (descriptive name)
    cSoundRider* mRider; // the speaking rider, or 0
    int mPtr; // the channel's mPtr (descriptive name)
    float mRadius; // the channel's mRadius (descriptive name)
    void (*mCallback)(int);
};

// An event's id (name and fields from NFS Most Wanted's DWARF).
struct EventSpec {
    unsigned short eventID;
    unsigned char eventDatID;
    unsigned char projectID;
};

// A sample request from the speech library, as cSpeechInstance::FindBank reads it (name and fields from
// NFS Most Wanted's DWARF; the later members there are not read here).
struct SPCHType_SampleRequestData {
    int bankNum;      // the bank handle SPCH_AddBank returned
    int sampleOffset; // the sample's offset in the bank's .big, passed on as the stream offset
    int numBytes;
    EventSpec eventSpec;
};

// Looks at a bank name's suffix: 1 "_eng", 2 "_frn", 3 "_grm", 4 "_spn", else 0.
int GetLanguageFromName(const char* name); // descriptive name

// The speech system: the audio, which has its members (ssxaudio.h). ONLINE: the one that plays.
extern cSSXAudio* gpSpeechSys;

} // namespace ssx::online::ssx3::game

#endif /* SOUND_SPEECHSYS_H */
