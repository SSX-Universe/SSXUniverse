// Copied from SSX 3 (the decomp's src/animation/animdatabase.cpp).
#include "common.h"
#include "outside.h"
#include "animation/animdatabase.h"
#include "animation/dcmpmain.h"
#include <string.h>

namespace ssx::online::ssx3::game {

// The slots form a ring; the LRU pointer starts at the first.
// ONLINE: of the data base in use.
#define gChanCache cAnimDataBase::TheAnimDataBase->ChanCache
#define gChanCacheLRU cAnimDataBase::TheAnimDataBase->ChanCacheLRU

tCmpChanCache* gGenCacheBucket(int bucket, int numChannels)
{
    gChanCache[bucket] = new tCmpChanCache[20];
    for (int i = 0; i < 20; i++) {
        gChanCache[bucket][i].next = &gChanCache[bucket][i] + 1;
        gChanCache[bucket][i].prev = &gChanCache[bucket][i] - 1;
        gChanCache[bucket][i].animChunk = 0;
        gChanCache[bucket][i].cmpAccess.mChannels = new tCmpChannel[numChannels];
    }
    gChanCache[bucket][0].prev = &gChanCache[bucket][19];
    gChanCache[bucket][19].next = &gChanCache[bucket][0];
    return gChanCacheLRU[bucket] = gChanCache[bucket];
}

cAnimDataBase::cAnimDataBase()
{
    TheAnimDataBase = this;
    memset(DataSources, 0, sizeof(DataSources));
    initChanCache();
}

cAnimDataBase::~cAnimDataBase()
{
    TheAnimDataBase = this;
    purgeChanCache();
    TheAnimDataBase = 0;
}

void cAnimDataBase::initChanCache()
{
    for (int i = 0; i < 48; i++) {
        gChanCache[i] = 0;
        gChanCacheLRU[i] = 0;
    }
}

void cAnimDataBase::purgeChanCache()
{
    for (int i = 0; i < 48; i++) {
        if (gChanCache[i]) {
            for (int slot = 0; slot < 20; slot++) {
                if (gChanCache[i][slot].animChunk) {
                    gChanCache[i][slot].animChunk->mCacheSlot = 0xFF;
                }
                if (gChanCache[i][slot].cmpAccess.mChannels) {
                    delete[] gChanCache[i][slot].cmpAccess.mChannels;
                }
            }
            delete[] gChanCache[i];
            gChanCache[i] = 0;
            gChanCacheLRU[i] = 0;
        }
    }
}

cAdfDataSource::cAdfDataSource(void* data)
{
    Data = 0;
    populateFromData(data);
}

void cAdfDataSource::populateFromData(void* data)
{
    tAdfArchive* archive = (tAdfArchive*)data;
    Archive = archive;
    Anims = (tAdfAnimHeader*)(archive + 1);
    Chunks = (tAdfAnimChunk*)((char*)archive + archive->AnimChunkOffset);
    Tags = (tAdfTag*)((char*)archive + archive->TagOffset);
    ChannelData = (unsigned char*)archive + archive->ChannelOffset;
}

cAdfDataSource::~cAdfDataSource()
{
    if (Data) {
        delete[] static_cast<char*>(Data);
    }
}

// Finds the chunk that holds the frame and decompresses it, through the part's channel cache: a cached chunk's
// slot is moved to the back of the LRU ring, an uncached one takes the least recently used slot.
void cAdfDataSource::getFramePartData(float* out, const tAnimSourceFrame* frame, int part, int unknown, int maxChannels) const
{
    const tAdfAnimHeader* anim = &Anims[frame->AnimID.AnimID];
    float time = ps2_max(frame->Time * 30.0f, 0.0f); // ONLINE: never before its start
    float lastFrame = anim->mNumAnimFrames - 1;
    int chunkIndex;
    int framesPerChunk;
    if (lastFrame <= time) {
        time = lastFrame;
        framesPerChunk = anim->mNumFramesPerChunk;
        chunkIndex = anim->mNumChunksPerPart - 1;
    } else {
        chunkIndex = (int)time / (anim->mNumFramesPerChunk - 1);
        framesPerChunk = anim->mNumFramesPerChunk;
    }
    tAdfAnimChunk* chunk = Chunks + anim->mAnimChunkIndex + part * anim->mNumChunksPerPart + chunkIndex;
    time -= (float)(chunkIndex * (framesPerChunk - 1));
    int numChannels = ChannelData[chunk->mChannelIndex];
    if (numChannels < maxChannels) {
        maxChannels = numChannels;
    }
    maxChannels = ps2_min(maxChannels, numChannels - unknown); // ONLINE: no more than there are from the first one asked for
    if (maxChannels <= 0) {
        return;
    }
    int bucket = chunk->mPartID;
    tCmpChanCache* slot;
    if (chunk->mCacheSlot != 0xFF) {
        slot = &gChanCache[bucket][chunk->mCacheSlot];
        if (slot == gChanCacheLRU[bucket]) {
            gChanCacheLRU[bucket] = slot->next;
        } else if (gChanCacheLRU[bucket]->prev != slot) {
            slot->prev->next = slot->next;
            slot->next->prev = slot->prev;
            slot->prev = gChanCacheLRU[bucket]->prev;
            slot->next = gChanCacheLRU[bucket];
            gChanCacheLRU[bucket]->prev->next = slot;
            gChanCacheLRU[bucket]->prev = slot;
        }
        dcmpGetFrame(&slot->cmpAccess, time, unknown, maxChannels, out);
        return;
    }
    slot = gChanCacheLRU[bucket];
    int index;
    if (slot != 0 && slot->animChunk != 0) {
        index = slot->animChunk->mCacheSlot;
        slot->animChunk->mCacheSlot = 0xFF;
    } else {
        if (slot == 0) {
            slot = gGenCacheBucket(bucket, 255); // ONLINE: the most there can be, as two of a part may differ
        }
        index = slot - gChanCache[bucket];
    }
    chunk->mCacheSlot = index;
    slot->animChunk = chunk;
    gChanCacheLRU[bucket] = slot->next;
    dcmpInitFrameAccessor(&slot->cmpAccess, ChannelData + chunk->mChannelIndex, chunk->mNumChunkFrames);
    dcmpGetFrame(&slot->cmpAccess, time, unknown, maxChannels, out);
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cAnimDataBase* cAnimDataBase::TheAnimDataBase = 0;

} // namespace ssx::online::ssx3::game
