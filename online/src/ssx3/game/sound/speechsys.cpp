// Copied from SSX 3 (the decomp's src/sound/speechsys.cpp).
#include "sound/ssxaudio.h"
#include "sound/fileparser.h"
#include "lib/spch/spch.h"
#include "ssx/core/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace ssx::online::ssx3::game {

int findSpeechBank(const void* request)
{
    int result;
    if (!gSpeechEnabled)
        result = gpSpeechSys->SPEECH_FindBank(request);
    else
        result = -1;
    return result;
}

cSpeechBank::cSpeechBank()
{
    mOwnsData = 0;
    mBank = -1;
    mData = 0;
    mName[0] = 0;
}

cSpeechBank::~cSpeechBank()
{
    if (mBank >= 0) // ONLINE: one the library took; the file is the sound library's
        SPCH_FreeBank(mBank);
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int cSpeechInstance::mNumTotalBanks = 0;
int gSpeechEnabled = 0;

// ONLINE: whether all of a bank header that the speech library can reach is in its file (with its margin): its samples,
// their cycle bits and repeat queue (SLOT_DATA) and the table of which samples each sub-bank has
// (iSPCH_CheckTemplateSample), which can be large. The header's fields are those of VOXBANKHDR (lib/spch/spchpriv.h).
static bool SpeechBankFits(const void* data)
{
    const unsigned char* s = static_cast<const unsigned char*>(data);
    if (!SoundWorld->Library->FILE_holds(s, 0xC)) {
        return false;
    }
    const size_t flags = s[4], width = s[5], count = s[6], limit = s[0xA] | s[0xB] << 8;
    const size_t n = flags & 0xF;
    size_t need = ((width * (n + 2) + 15) & 0x3FFC) + n * 4;
    need += flags & 0x80 ? (width + 7) / 8 + 1 : 0;
    need += count ? count + 1 : 0;
    need += limit != 0xFFFF ? (width * (limit + 1) + 7) / 8 : 0;
    return SoundWorld->Library->FILE_holds(s, need);
}

cSpeechBank* LoadSpeechBank(const char* name, const char* unknown, void* data)
{
    char path[0x50];
    bool ownsData = data == 0;
    sprintf(path, "%s.hdr", name);
    if (!data) {
        size_t size = 0;
        data = const_cast<char*>(SoundWorld->Library->FILE_loadz(path, &size));
        if (!data)
            return 0;
    }
    if (!SpeechBankFits(data)) // ONLINE
        return 0;
    cSpeechBank* bank = new cSpeechBank;
    bank->mOwnsData = ownsData;
    bank->mData = data;
    bank->mBank = SPCH_AddBank(data);
    strcpy(bank->mName, name);
    char* slash = strrchr(bank->mName, '\\');
    if (!slash)
        bank->mBaseName = bank->mName;
    else
        bank->mBaseName = slash + 1;
    return bank;
}

bool cSpeechBank::IsBank(int bank)
{
    return bank == mBank;
}

cSpeechInstance::cSpeechInstance(int index, int stream, const char* unknown1, float* unknown2, int unknown3, int unknown4)
{
    mStream = stream;
    mChooseNext = 1;
    Unknown008 = unknown4;
    mIndex = index;
    mNumSlots = 0;
    mNumBanks = 0;
    Unknown8C4 = 0;
    mPriority = 0;
    mPosition = 0;
    mPtr = 0;
    mRadius = 0;
    Unknown00C[0] = 0;
    for (int i = 0; i < 4; i++) {
        mSlots[i].mData = 0;
        mSlots[i].mLoaded = 0;
    }
    // unknown2 is the stream's volume control
    gpSpeechSys->STREAM_Create(mStream, unknown2, 0, 0x20000);
    LoadConfig(index, unknown1, unknown3);
}

cSpeechInstance::~cSpeechInstance()
{
    int i;
    for (i = 0; i < mNumBanks; i++) {
        if (mBanks[i])
            delete mBanks[i];
    }
    mNumTotalBanks -= mNumBanks;
    for (i = 0; i < mNumSlots; i++) {
        if (mSlots[i].mLoaded) { // ONLINE: the files are the sound library's
            mSlots[i].mLoaded = 0;
            mSlots[i].mData = 0;
        }
    }
    gpSpeechSys->STREAM_Destroy(mStream);
}

void cSpeechInstance::Update(int index)
{
    if (IsReady()) {
        if (mChooseNext) {
            gpSpeechSys->UpdateQueuedSpeech();
            if (SPCH_Choose(index))
                mChooseNext = 0;
        } else {
            SPCH_Play(index);
            mChooseNext = 1;
        }
    } else {
        mChooseNext = 1;
    }
}

void cSpeechInstance::Choose(int value)
{
    if (SPCH_Choose(value))
        mChooseNext = 0;
}

int cSpeechInstance::LoadSlot(int unknown1, char* path, int index, const char* unknown2)
{
    int slot = 0;
    if (!unknown1)
        slot++;
    size_t size = 0;
    mSlotData[mNumSlots][slot] = const_cast<char*>(SoundWorld->Library->FILE_loadz(path, &size));
    if (mSlotData[mNumSlots][slot]) {
        char directory[0x60];
        directory[0] = 0;
        if (unknown1) {
            sprintf(path, "%seventdat\\events.evt", mBasePath);
            const char* file = path;
            int length = strlen(path);
            for (int i = 0; i < length; i++) {
                if (path[i] == '|') {
                    int n = i + 1;
                    file = path + n;
                    strncpy(directory, path, n);
                    directory[n] = 0;
                    break;
                }
            }
            mSlots[mNumSlots].mData = const_cast<char*>(SoundWorld->Library->BIG_locate(static_cast<const char*>(mSlotData[mNumSlots][slot]), file));
            mSlots[mNumSlots].mLoaded = 0;
            if (!mSlots[mNumSlots].mData) {
                mSlotData[mNumSlots][slot] = 0;
                return 0;
            }
            SPCH_AddEventDB(mSlots[mNumSlots].mData, index);
        } else {
            directory[1] = 0;
            directory[0] = '|';
        }
        int count = SoundWorld->Library->BIG_count(static_cast<const char*>(mSlotData[mNumSlots][slot]));
        for (int i = 0; i < count; i++) {
            char bank[0x60];
            const char* name = 0;
            char* data = const_cast<char*>(SoundWorld->Library->BIG_entry(static_cast<const char*>(mSlotData[mNumSlots][slot]), i, &name));
            if (!data) // ONLINE: one that isn't all there
                continue;
            if (data != mSlots[mNumSlots].mData) {
                snprintf(bank, sizeof(bank), "%s%s", directory, name);
                int length = strlen(bank);
                if (length < 5) // ONLINE: a name with more than its ending
                    continue;
                bank[length - 4] = 0;
                int end = length - 4;
                while (end >= 0 && bank[end] != '\\')
                    end--;
                AddBank(bank, bank + end + 1, data);
            }
        }
    } else {
        sprintf(path, "%seventdat\\events.evt", mBasePath);
        size_t size = 0;
        mSlots[mNumSlots].mData = const_cast<char*>(SoundWorld->Library->FILE_loadz(path, &size));
        if (!mSlots[mNumSlots].mData)
            return 0;
        mSlots[mNumSlots].mLoaded = 1;
        SPCH_AddEventDB(mSlots[mNumSlots].mData, index);
    }
    return 1;
}

void cSpeechInstance::LoadConfig(int index, const char* unknown1, int unknown2)
{
    FileParser file(kpSpeechConfigFilename, 0x100);
    if (file.FindPartialSection(unknown1)) {
        file.SkipSectionNames();
        char value[0x100];
        char bigFile[0x40];
        char bankPath[0x80];
        while (!file.IsEOF()) {
            char* key = file.GetName();
            if (strcasecmp("BIGFILE", key) == 0) {
                file.AssignString("BIGFILE", bigFile);
                gpSpeechSys->STREAM_SetBigFile(mStream, bigFile);
            }
            if (strcasecmp("BASEPATH", key) == 0) {
                file.AssignString("BASEPATH", mBasePath);
                sprintf(value, "%sheaders.big", mBasePath);
                if (mNumSlots >= 4) { // ONLINE: the channel has four
                    break;
                }
                if (!LoadSlot(1, value, index, unknown1))
                    break;
                if (unknown2) {
                    sprintf(value, "%slanghead.big", mBasePath);
                    LoadSlot(0, value, index, unknown1);
                }
                mNumSlots++;
            }
            if (strcasecmp("BANK", key) == 0) {
                // Retail reads the value into one buffer and formats the other.
                file.AssignString("BANK", value);
                snprintf(bankPath, sizeof(bankPath), "%s%s", mBasePath, value); // ONLINE: the value read (the game formats another buffer)
                AddBank(bankPath, value, 0);
            }
        }
    }
}

int cSpeechInstance::IsReady()
{
    int state = gpSpeechSys->STREAM_Requests(mStream);
    if (state == 0)
        return 1;
    if (state == 1) {
        if (gpSpeechSys->STREAM_Playing(mStream))
        {
            bool soon = static_cast<int>(gpSpeechSys->STREAM_TimeRemaining(mStream)) < 500;
            int result = 0;
            if (soon)
                result = state;
            return result;
        }
    }
    return 0;
}

void cSpeechInstance::Purge()
{
    gpSpeechSys->STREAM_Purge(mStream);
}

void cSpeechInstance::AddBank(const char* name, const char* unknown, void* data)
{
    if (mNumBanks >= 500) { // the library's table, which the game makes for 500 (SPEECH_Init)
        log::Warn("SSX 3: more than 500 speech banks; {} is left out", name);
        return;
    }
    mBanks[mNumBanks] = LoadSpeechBank(name, unknown, data);
    if (mBanks[mNumBanks]) {
        mNumBanks++;
        mNumTotalBanks++;
    }
}

int GetLanguageFromName(const char* name)
{
    int language = 0;
    int length = strlen(name);
    if (name[length - 4] == '_') {
        if (name[length - 3] == 'e' && name[length - 2] == 'n' && name[length - 1] == 'g') {
            language = 1;
        } else if (name[length - 3] == 'f' && name[length - 2] == 'r' && name[length - 1] == 'n') {
            language = 2;
        } else if (name[length - 3] == 'g' && name[length - 2] == 'r' && name[length - 1] == 'm') {
            language = 3;
        } else if (name[length - 3] == 's' && name[length - 2] == 'p') {
            language = 4;
            if (name[length - 1] != 'n')
                language = 0;
        }
    }
    return language;
}

int cSpeechInstance::FindBank(const void* unknown)
{
    const SPCHType_SampleRequestData* request = reinterpret_cast<const SPCHType_SampleRequestData*>(unknown);
    int bank = -1;
    if (request->bankNum >= 0 && request->bankNum < mNumBanks && mBanks[request->bankNum]->IsBank(request->bankNum)) { // ONLINE: one of its own
        bank = request->bankNum;
    } else {
        for (int i = 0; i < mNumBanks; i++) {
            if (mBanks[i]->IsBank(request->bankNum)) {
                bank = i;
            }
        }
    }
    if (bank >= 0 && gpSpeechSys->SPEECH_PlayEntry(mIndex, request->eventSpec.eventID)) {
        char path[0x100];
        int lang = GetLanguageFromName(mBanks[bank]->mName);
        snprintf(path, sizeof(path), "%s%s%s.dat", "data/", gpSpeechSys->mBigFiles[lang], mBanks[bank]->mName);
        int identifier = gpSpeechSys->GetSpeechVolumeIdentifier(mIndex, mBanks[bank]->mBaseName);
        log::Detail("SSX 3: {} at {} is said", mBanks[bank]->mBaseName, request->sampleOffset); // ONLINE
        // ONLINE: the stream plays its requests one after another by itself, each as loud as its kind is when it is asked
        // for: the game's monitors set that as each one starts.
        float* volume = gpSpeechSys->UpdateSpeechVolume(mIndex, identifier, mPtr);
        if (volume) {
            gpSpeechSys->STREAM_SetVolControl(mStream, volume);
        }
        return gpSpeechSys->PlayPositional(mStream, path, request->sampleOffset, const_cast<t4Vector*>(mPosition),
                                        gpSpeechSys->STREAM_Requests(mStream) ? -1 : mPriority, 0, mRadius, mTwoPlayerPan, mTwoPlayerSide);
    }
    return -1;
}

int cSpeechInstance::IsPlaying()
{
    return gpSpeechSys->STREAM_Playing(mStream);
}

void cSpeechInstance::SetUnknown8C4(int value)
{
    Unknown8C4 = value;
}

void cSpeechInstance::SetPriority(int value)
{
    mPriority = value;
}

// The constructor's: the game's cSpeechSys is one of the audio's bases.
void cSSXAudio::SPEECH_Begin()
{
    mCallbackIndex = -1;
    mBankMem = 0;
    mQueueSpeechCallback = 0;
    gpSpeechSys = this;
    mSpeechInstance = new cSpeechInstance*[2];
    for (int i = 0; i < 2; i++) {
        mSpeechInstance[i] = 0;
    }
    SPEECH_ClearEntries();
    strcpy(mBigFiles[0], "audio/speech.big");
    strcpy(mBigFiles[1], "audio/english.big");
    strcpy(mBigFiles[2], "audio/french.big");
    strcpy(mBigFiles[3], "audio/german.big");
    strcpy(mBigFiles[4], "audio/spanish.big");
}

// The destructor's.
void cSSXAudio::SPEECH_End()
{
    delete[] mSpeechInstance;
    mSpeechInstance = 0;
    if (gpSpeechSys == this) {
        gpSpeechSys = 0;
    }
}

void cSSXAudio::SPEECH_Update()
{
    for (int i = 0; i < 2; i++) {
        if (mSpeechInstance[i])
            mSpeechInstance[i]->Update(i);
    }
    SPEECH_UpdateEntries();
}

// The race's clock, for the library (TIMER_gettick).
static int SpeechTick()
{
    return static_cast<int>(SoundWorld->Library->TIMER_gettick());
}

void cSSXAudio::SPEECH_Init()
{
    int sampleDataRate = SPCH_GetSampleDataRate(0x5622, 0x10, 1);
    int random = SndRand();
    SPCH_Init(findSpeechBank, random, sampleDataRate);
    int size = SPCH_GetBankPtrMemSize(500);
    mBankMem = malloc(size);
    SPCH_InitBankMem(500, mBankMem);
    SPCH_GetExtVecs()->spchGetTick = SpeechTick;
}

void cSSXAudio::SPEECH_Deinit()
{
    for (int i = 0; i < 2; i++) {
        delete mSpeechInstance[i];
        mSpeechInstance[i] = 0;
    }
    SPCH_Deinit();
    free(mBankMem);
    mBankMem = 0;
}

int cSSXAudio::SPEECH_IsReady(int index)
{
    if (mSpeechInstance[index])
        return mSpeechInstance[index]->IsReady();
    return 0;
}

void cSSXAudio::SPEECH_CreateChannel(int index, int stream, const char* unknown1, float* unknown2, int unknown3, int unknown4)
{
    mSpeechInstance[index] = new cSpeechInstance(index, stream, unknown1, unknown2, unknown3, unknown4);
}

void cSSXAudio::SPEECH_LoadConfig(int index, const char* unknown)
{
    if (mSpeechInstance[index])
        mSpeechInstance[index]->LoadConfig(index, unknown, 0);
}

int cSSXAudio::SPEECH_FindBank(const void* unknown)
{
    for (int i = 0; i < 2; i++) {
        if (mSpeechInstance[i]) {
            int result = mSpeechInstance[i]->FindBank(unknown);
            if (result >= 0) {
                if (mCallbackIndex == i)
                    mQueueSpeechCallback(result);
                return result;
            }
        }
    }
    return -1;
}

void cSSXAudio::SPEECH_SetUnknown8C4(int index, int value)
{
    if (mSpeechInstance[index])
        mSpeechInstance[index]->SetUnknown8C4(value);
}

void cSSXAudio::SPEECH_SetPriority(int index, int value)
{
    if (mSpeechInstance[index])
        mSpeechInstance[index]->SetPriority(value);
}

void cSSXAudio::SPEECH_Purge(int index)
{
    if (mSpeechInstance[index])
        mSpeechInstance[index]->Purge();
}

int cSSXAudio::SPEECH_IsPlaying(int index)
{
    if (mSpeechInstance[index])
        return mSpeechInstance[index]->IsPlaying();
    return 0;
}

int cSSXAudio::SPEECH_GetStreamHandle(int index)
{
    if (mSpeechInstance[index])
        return mSpeechInstance[index]->mStream;
    return -1;
}

void cSSXAudio::SPEECH_ClearEntries()
{
    for (int i = 9; i >= 0; i--)
        mEntries[i].mActive = 0;
}

// Adds a speech entry for channel/id in the first free slot (0 if there is none); an entry already there is
// refreshed (its timer reset) when refresh is set.
int cSSXAudio::SPEECH_AddEntry(int channel, int id, cSoundRider* unknown3, int unknown4, float unknown5, int unknown6,
                                     bool refresh)
{
    if (unknown3 && unknown3->Guest && unknown4 == unknown3->getIdentity()) { // ONLINE: not what others say of them
        SoundWorld->Remarks.push_back({id, unknown3});
        return 0;
    }
    tSpeechEntry* entries = mEntries;
    int freeIndex = -1;
    for (int i = 0; i < 10; i++) {
        if (mEntries[i].mActive) {
            if (mEntries[i].mChannel == channel && mEntries[i].mEventID == id) {
                if (!refresh) {
                    return 0;
                }
                mEntries[i].mTimer = 180;
                return 1;
            }
        } else if (freeIndex == -1) {
            freeIndex = i;
        }
    }
    if (freeIndex == -1) {
        return 0;
    }
    tSpeechEntry* entry = entries + freeIndex;
    entry->mActive = 1;
    mEntries[freeIndex].mTimer = 180;
    mEntries[freeIndex].mChannel = channel;
    mEntries[freeIndex].mEventID = id;
    mEntries[freeIndex].mRider = unknown3;
    mEntries[freeIndex].mPtr = unknown4;
    mEntries[freeIndex].mRadius = unknown5;
    mEntries[freeIndex].mCallback = 0; // ONLINE: nobody gives one (unknown6 is 0)
    return 1;
}

int cSSXAudio::SPEECH_PlayEntry(int channel, int id)
{
    for (int i = 0; i < 10; i++) {
        if (mEntries[i].mActive && mEntries[i].mChannel == channel && mEntries[i].mEventID == id) {
            const t4Vector* position = 0;
            int human = 0;
            int view = -1;
            if (mEntries[i].mRider) {
                position = &mEntries[i].mRider->getPosition();
                human = !mEntries[i].mRider->isComputer();
                view = mEntries[i].mRider->ViewIndex;
            }
            mSpeechInstance[channel]->mPosition = position;
            mSpeechInstance[channel]->mTwoPlayerPan = human;
            mSpeechInstance[channel]->mTwoPlayerSide = view;
            mSpeechInstance[channel]->mRadius = mEntries[i].mRadius;
            mSpeechInstance[channel]->mPtr = mEntries[i].mPtr;
            void (*callback)(int) = mEntries[i].mCallback;
            if (callback) {
                mQueueSpeechCallback = callback;
                mCallbackIndex = channel;
            } else {
                mQueueSpeechCallback = 0;
                mCallbackIndex = -1;
            }
            return 1;
        }
    }
    return 0;
}

void cSSXAudio::SPEECH_RemoveEntry(int channel, int value)
{
    for (int i = 0; i < 10; i++) {
        if (mEntries[i].mActive && mEntries[i].mChannel == channel && mEntries[i].mEventID == value) {
            mQueueSpeechCallback = 0;
            mCallbackIndex = -1;
            mSpeechInstance[channel]->mRadius = 0;
            mSpeechInstance[channel]->mPosition = 0;
            mSpeechInstance[channel]->mPtr = 0;
            mEntries[i].mActive = 0;
        }
    }
}

void cSSXAudio::SPEECH_UpdateEntries()
{
    for (int i = 0; i < 10; i++) {
        if (mEntries[i].mActive && --mEntries[i].mTimer <= 0)
            mEntries[i].mActive = 0;
    }
}

void cSSXAudio::SPEECH_Choose(int index)
{
    mSpeechInstance[index]->Choose(index);
}

const char* kpSpeechConfigFilename = "data\\config\\speech.inf";
cSSXAudio* gpSpeechSys = 0;

} // namespace ssx::online::ssx3::game
