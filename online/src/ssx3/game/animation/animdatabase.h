// Copied from SSX 3 (the decomp's src/animation/animdatabase.h).
#ifndef ANIMATION_ANIMDATABASE_H
#define ANIMATION_ANIMDATABASE_H

#include "common.h"
#include "animation/animsequencer.h"

namespace ssx::online::ssx3::game {

// Header of a loaded .adf file; the animation headers follow it, and the other sections are found
// through the byte offsets below.
struct tAdfArchive {
    /* 0x00 */ char Header;
    /* 0x01 */ unsigned char Cookie;
    /* 0x02 */ short NumAnims;
    /* 0x04 */ unsigned int AnimChunkOffset;
    /* 0x08 */ unsigned int TagOffset;
    /* 0x0C */ unsigned int ChannelOffset;
}; // size 0x10

// One animation's header (PSP layout). Size 0x14.
struct tAdfAnimHeader {
    /* 0x00 */ unsigned int mHashName;
    /* 0x04 */ unsigned int mAnimChunkIndex;
    /* 0x08 */ unsigned short mNumParts;
    /* 0x0A */ unsigned short mNumChunksPerPart;
    /* 0x0C */ unsigned short mNumAnimFrames;
    /* 0x0E */ unsigned short mNumFramesPerChunk;
    /* 0x10 */ unsigned short mTagIndex;
    /* 0x12 */ unsigned short mNumTags;
};

// One chunk of an animation's channel data (PSP layout). Size 0x8.
struct tAdfAnimChunk {
    /* 0x0 */ unsigned int mChannelIndex;
    /* 0x4 */ unsigned char mPartID;
    /* 0x5 */ unsigned char mCacheSlot; // 0xFF when the chunk isn't cached
    /* 0x6 */ unsigned short mNumChunkFrames;
};

// How a compressed channel stores its values (PSP names; the PS2 data uses types 0-9).
enum eChanType {
    eCT_Zero = 0,
    eCT_Constant = 1,
    eCT_Linear = 2,
    eCT_Quadratic = 3,
    eCT_Cubic = 4,
    eCT_TwoLine = 5,
    eCT_QuantizeByte = 6,
    eCT_QuantizeByte2 = 7,
    eCT_QuantizeShort = 8,
    eCT_Raw = 9,
    eCT_Num = 10
};

// One compressed channel (PSP layout). Size 0x14.
struct tCmpChannel {
    /* 0x00 */ eChanType channelType;
    /* 0x04 */ union {
        struct {
            float coef0;
            float coef1;
            float coef2;
            float coef3;
        } Polynomial;
        struct {
            float offset;
            float scale;
            int dataIndex; // the channel's index among the channels of its quantized type
        } Quantized;
    } uParam;
};

// Reads the frames of one compressed chunk (PSP layout). Size 0x18.
struct tCmpFrameAccessor {
    /* 0x00 */ tCmpChannel* mChannels;
    /* 0x04 */ unsigned char* mDataQB;
    /* 0x08 */ unsigned char* mDataQB2;
    /* 0x0C */ unsigned short* mDataQS;
    /* 0x10 */ float* mDataRaw;
    /* 0x14 */ unsigned char mNumQB;
    /* 0x15 */ unsigned char mNumQB2;
    /* 0x16 */ unsigned char mNumQS;
    /* 0x17 */ unsigned char mNumRaw;
};

// One slot of the channel cache (PSP layout). Size 0x24.
struct tCmpChanCache {
    /* 0x00 */ tAdfAnimChunk* animChunk;
    /* 0x04 */ tCmpFrameAccessor cmpAccess;
    /* 0x1C */ tCmpChanCache* prev;
    /* 0x20 */ tCmpChanCache* next;
};

// Allocates one bucket of 20 cache slots, each with room for numChannels channels.
tCmpChanCache* gGenCacheBucket(int bucket, int numChannels); // the first slot

// A tagged frame of an animation (PSP layout). Size 0x4.
struct tAdfTag {
    /* 0x0 */ unsigned short mTagFrame;
    /* 0x2 */ unsigned short mTagID;
};

// One loaded animation file (.adf). Names from the PSP build. Only the members used by decompiled code
// are declared.
class cAdfDataSource {
public:
    cAdfDataSource(void* data);
    ~cAdfDataSource();
    void populateFromData(void* data);
    // Decompresses up to maxChannels channels of one part of an animation frame into out (PSP name).
    void getFramePartData(float* out, const tAnimSourceFrame* frame, int part, int unknown, int maxChannels) const;
    // The animation's length in seconds (30 frames a second).
    float getLength(int anim) const { return (Anims[anim].mNumAnimFrames - 1) * (1.0f / 30.0f); }

    int getNumAnims() const { return Archive->NumAnims; }
    int getNumFrameParts(int anim) const { return Anims[anim].mNumParts; }
    // The part that the animation's chunk for the given part slot belongs to.
    int getFramePartID(int anim, int part) const
    {
        const tAdfAnimHeader* header = &Anims[anim];
        return Chunks[header->mAnimChunkIndex + part * header->mNumChunksPerPart].mPartID;
    }
    unsigned int getHashName(int anim) const { return Anims[anim].mHashName; }
    int getNumTags(int anim) const { return Anims[anim].mNumTags; }
    unsigned short getTagID(int anim, int tag) const { return Tags[Anims[anim].mTagIndex + tag].mTagID; }
    // The time of one of the animation's tags in seconds.
    float getTagTime(int anim, int tag) const
    {
        return Tags[Anims[anim].mTagIndex + tag].mTagFrame * (1.0f / 30.0f);
    }

    /* 0x00 */ void* Data;
    /* 0x04 */ tAdfArchive* Archive;
    /* 0x08 */ tAdfAnimHeader* Anims;
    /* 0x0C */ tAdfAnimChunk* Chunks;
    /* 0x10 */ tAdfTag* Tags;
    /* 0x14 */ unsigned char* ChannelData;
};

// Every loaded animation file. Only the members used by decompiled code are declared.
class cAnimDataBase {
public:
    cAnimDataBase();
    ~cAnimDataBase();
    // Empties the channel cache tables.
    void initChanCache();
    float getLength(tAnimID anim) const { return DataSources[anim.SourceID]->getLength(anim.AnimID); }
    void addSource(unsigned char sourceID, cAdfDataSource* source) { DataSources[sourceID] = source; }
    static cAnimDataBase* getAnimDataBase() { return TheAnimDataBase; }
    cAdfDataSource* getSource(unsigned char sourceID) const { return DataSources[sourceID]; }
    void removeSource(unsigned char sourceID)
    {
        DataSources[sourceID] = 0;
        purgeChanCache();
    }
    void purgeChanCache();

    int getNumTags(tAnimID anim) const { return DataSources[anim.SourceID]->getNumTags(anim.AnimID); }
    int getNumFrameParts(tAnimID anim) const { return getSource(anim.SourceID)->getNumFrameParts(anim.AnimID); }
    int getFramePartID(tAnimID anim, int part) const
    {
        return getSource(anim.SourceID)->getFramePartID(anim.AnimID, part);
    }
    void getFramePartData(float* out, const tAnimSourceFrame* frame, int part, int unknown, int maxChannels) const
    {
        getSource(frame->AnimID.SourceID)->getFramePartData(out, frame, part, unknown, maxChannels);
    }
    unsigned short getTagID(tAnimID anim, int tag) const
    {
        return DataSources[anim.SourceID]->getTagID(anim.AnimID, tag);
    }
    float getTagTime(tAnimID anim, int tag) const
    {
        return DataSources[anim.SourceID]->getTagTime(anim.AnimID, tag);
    }

    /* 0x000 */ cAdfDataSource* DataSources[255];
    tCmpChanCache* ChanCache[48]; // ONLINE: gChanCache and gChanCacheLRU, for each data base
    tCmpChanCache* ChanCacheLRU[48];

    static cAnimDataBase* TheAnimDataBase;
};

} // namespace ssx::online::ssx3::game

#endif /* ANIMATION_ANIMDATABASE_H */
