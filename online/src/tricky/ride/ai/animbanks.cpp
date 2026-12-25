// Copied from SSX Tricky's decomp (ai/boardersequence.cpp): changed only to run in SSX Online (// ONLINE:); the banks of a race.
#include "ai/animbanks.h"
#include "ai/riderstats.h"
#include "bx/core/hashname.h"
#include "main/gamedata.h"
#include "outside.h"
#include "ai/boarderhandler.h"
#include "input/input.h"

namespace ssx::online::tricky::ride {
#include "ai/animbanks_data.inc"

enum { kNumAnimations = sizeof(kAnimationNames) / sizeof(kAnimationNames[0]) };

const char* getAnimBankName(int bank)
{
    return kAnimBankNames[bank];
}

std::vector<int> getAnimBanks(int rider, int board)
{
    std::vector<int> banks = { kAnimBank_Common, kAnimBank_Kaori, kAnimBank_Eddie, kAnimBank_Luther, kAnimBank_Marisol,
        kAnimBank_Psymon, kAnimBank_Brodi, kAnimBank_JP, kAnimBank_BX, kAnimBank_Alpine, kAnimBank_Freestyle };
    static const int kUberRiders[RIDER_COUNT] = { 0, 7, 6, 2, 5, 4, 3, 1, 8, 9, 10, 11 }; // by tRiderId
    int first = board == kBoard_Alpine ? kAnimBank_AlpineUber : board == kBoard_BX ? kAnimBank_BXUber : kAnimBank_FreestyleUber;
    banks.push_back(first + kUberRiders[rider]);
    return banks;
}

cAnimBankMan::cAnimBankMan() : Keys(kNumAnimations, kAnimIDInvalid)
{
}

void cAnimBankMan::add(int bank, const char* data, size_t size)
{
    if (has(bank)) {
        return;
    }
    if (static_cast<int>(Entries.size()) <= bank) {
        Entries.resize(bank + 1);
    }
    tFile file;
    file.Data.reset(new int[(size + 3) / 4]);
    memcpy(file.Data.get(), data, size);
    tAnimBankEntry& entry = Entries[bank];
    entry.setData(reinterpret_cast<char*>(file.Data.get()));
    Files.push_back(std::move(file));

    // tAnimBankEntry::mapNames
    static const std::vector<int> hashes = [] {
        std::vector<int> all;
        for (int i = 0; i < kNumAnimations; i++) {
            all.push_back(static_cast<int>(bxStringHash(kAnimationNames[i])));
        }
        return all;
    }();
    for (short i = 0; i < entry.Header->Count; i++) {
        int hash = entry.Records[i].NameHash;
        if (hash) {
            for (int j = 0; j < kNumAnimations; j++) {
                if (hash == hashes[j]) {
                    Keys[j] = { static_cast<unsigned short>(bank), static_cast<unsigned short>(i) };
                    break;
                }
            }
        }
    }
}

tAnimKey cAnimBankMan::getPlayedKey(int index) const
{
    tAnimKey key = Keys[index];
    if (key == kAnimIDInvalid) {
        for (int i = 0; i < kNumAnimations; i++) {
            if (Keys[i] != kAnimIDInvalid) {
                key = Keys[i];
                break;
            }
        }
    }
    return key;
}

tSequenceAnim* cAnimBankMan::createAnim(tAnimKey key)
{
    tSequenceAnim* anim = Entries[key.Bank].createAnim(key.Anim);
    anim->BankIndex = key.Bank;
    anim->AnimIndex = key.Anim;
    int count = anim->Frames->ChildCount;
    for (int i = 0; i < count; i++) {
        tSequenceAnim* child = Entries[key.Bank].createAnim(key.Anim + i + 1);
        anim->Children[i] = child;
        child->AnimIndex = key.Anim + i + 1;
        child->BankIndex = key.Bank;
    }
    return anim;
}

// ONLINE: an animation that isn't loaded, which the game looks for in the middle of nowhere, has nothing to say.
float cAnimBankMan::getMarkTime(tAnimKey key, int mark)
{
    if (key == kAnimIDInvalid) {
        return 0.0f;
    }
    tSequenceFrames* record = &Entries[key.Bank].Records[key.Anim];
    int last = record->Count - 1;
    if (last <= 0) {
        last = 1;
    }
    return static_cast<float>(record->Marks[mark]) / last;
}

int cAnimBankMan::getSoundFrame(tAnimKey key, int index)
{
    if (key == kAnimIDInvalid) {
        return -1;
    }
    int frame = Entries[key.Bank].Records[key.Anim].SoundFrames[index];
    return frame == tSequenceFrames::kNone ? -1 : frame;
}

void cAnimBankMan::setSound(tAnimKey key, int index, int sound)
{
    if (key == kAnimIDInvalid) {
        return;
    }
    if (sound == -1) {
        Entries[key.Bank].Records[key.Anim].SoundFrames[index] = tSequenceFrames::kNone;
    } else {
        Entries[key.Bank].Records[key.Anim].Sounds[index] = sound;
    }
}

void cAnimBankMan::getPosition(tAnimKey key, t4Vector& position)
{
    if (key == kAnimIDInvalid) {
        position = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        return;
    }
    tAnimBankEntry& entry = Entries[key.Bank];
    tAnimTrack track;
    float* out = position.Array.M;
    tSequenceFrames* frames = &entry.Records[key.Anim];
    if (frames->ChildCount) {
        frames++;
    }
    int* offsets = reinterpret_cast<int*>(entry.TrackOffsets) + frames->FirstTrack;
    track.Data = entry.TrackData + *offsets++;
    out[0] = track.getValue(0.0f);
    track.Data = entry.TrackData + *offsets++;
    out[1] = track.getValue(0.0f);
    track.Data = entry.TrackData + *offsets++;
    out[2] = track.getValue(0.0f);
    out[3] = 0.0f;
}

void setAnimID(cBoarderSequence* sequence, int index, int animation)
{
    tAnimKey key = gAnimBankMan.getPlayedKey(animation);
    if (sequence->Keys[index] == key) {
        return;
    }
    sequence->Keys[index] = key;
    if (sequence->Animations[index]) {
        sequence->Animations[index]->destroy();
    }
    sequence->Animations[index] = gAnimBankMan.createAnim(key);
    sequence->clearHoldFrame();
}

} // namespace ssx::online::tricky::ride
