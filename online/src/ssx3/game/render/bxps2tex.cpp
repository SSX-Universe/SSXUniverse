// Copied from SSX 3 (the decomp's src/render/bxps2tex.cpp).
#include "common.h"
#include <bit>
#include "render/dmautil.h"
#include "outside.h"
#include "render/bxps2tex.h"

// eamath.h's floor(log2(x)) (the decomp's include/eamath.h): -1 for 0.
static inline int INLINE_intlog2(unsigned int x) { return x ? 31 - std::countl_zero(x) : -1; }
static inline int INLINE_intlog2(int x) { return INLINE_intlog2((unsigned int)(x ^ (x >> 31))); }
#include "eamath.h"

namespace ssx::online::ssx3::game {

// A texture memory DMA packet (0x22 quadwords).

// The bytes a width x height texture level of the given depth takes in GS memory: at least one page, rounded up
// to 256 bytes. No source name; retail has it inlined in every upload and bind packet builder.
static inline int texLevelSize(int width, int height, int depth)
{
    int pageWidth;
    int pageHeight;
    switch (depth) {
    case 4:
        pageWidth = 0x80;
        pageHeight = 0x80;
        break;
    case 8:
        pageWidth = 0x80;
        pageHeight = 0x40;
        break;
    case 15:
    case 16:
        pageWidth = 0x40;
        pageHeight = 0x40;
        break;
    case 24:
    case 32:
    default:
        pageWidth = 0x40;
        pageHeight = 0x20;
        break;
    }
    if (width >= pageWidth)
        pageWidth = width;
    if (height >= pageHeight)
        pageHeight = height;
    int size = pageWidth * pageHeight * depth / 8;
    size += -size & 0xFF;
    return size;
}

// The same for one mip level of a texture.
static inline int texLevelSize(const tPS2TexInfo* info, int level)
{
    return texLevelSize((1 << info->mTex0.TW) >> level, (1 << info->mTex0.TH) >> level, info->mClutBits);
}

// A GS packet (DMA and GIF tags with their register data) that the texture upload packets chain to.
uint64_t gTexUploadPacket[68] = {
    0x0000000000000000, 0x1100000000000000, 0x0000000000000000, 0x5000000100000000,
    0x1000000000008000, 0x000000000000000E, 0x0000000000000000, 0x1300000000000000,
    0x0000000000000000, 0x0600000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000,
    0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0600800000000000,
    0x0000000000000000, 0x1100000000000000, 0x0000000000000000, 0x5000000100000000,
    0x1000000000008000, 0x000000000000000E, 0x0000000000000000, 0x1300000000000000
};

void tTexMemMan::init(int base, int size, tPS2TexSlot* slots)
{
    mSize = size;
    mBlocks[0].mBlockAddr = base;
    mBlocks[0].mBlockSize = size;
    mBlocks[0].mPrev = -1;
    mBlocks[0].mNext = -1;
    mBlocks[0].mId = -1;
    for (int i = 1; i < 3999; i++) {
        mBlocks[i].mBlockAddr &= ~1;
        mBlocks[i].mNext = i + 1;
    }
    mBlocks[3999].mNext = -1;
    for (int j = 0; j < 24; j++) {
        mBucketHeads[j].mSNext = -1;
        mBucketHeads[j].mSPrev = -1;
        mFreeHeads[j].mSNext = -1;
        mFreeHeads[j].mSPrev = -1;
    }
    mListHead.mNext = 0;
    mListHead.mPrev = -1;
    mListHead.mSPrev = -1;
    mListHead.mSNext = -1;
    addFreeBlock(0);
    mUnusedHead.mPrev = -1;
    mUnusedHead.mNext = 1;
    mUnusedHead.mSPrev = -1;
    mUnusedHead.mSNext = -1;
    mSlots = slots;
}

int tTexMemMan::newBlock()
{
    int block = mUnusedHead.mNext;
    mUnusedHead.mNext = mBlocks[block].mNext;
    return block;
}

void tTexMemMan::unlinkBlock(int block)
{
    tTexBlock* entry = &mBlocks[block];
    int prev = entry->mPrev;
    tTexBlock* before;
    if (prev < 0) {
        if ((prev & 0x70000000) == 0x10000000)
            before = &mBucketHeads[prev & 0xFFFFFFF];
        else
            before = &mFreeHeads[prev & 0xFFFFFFF];
    } else {
        before = &mBlocks[prev];
    }
    before->mNext = entry->mNext;
    if (entry->mNext >= 0)
        mBlocks[entry->mNext].mPrev = entry->mPrev;
    entry->mNext = mUnusedHead.mNext;
    mUnusedHead.mNext = block;
}

// Used blocks are kept in address order, free ones in size order. A head's link holds its bucket with a tag in the
// top bits (0x9 used, 0xA free).
void tTexMemMan::addFreeBlock(int block)
{
    tTexBlock* entry = &mBlocks[block];
    tTexBlock* heads;
    int tag;
    if (entry->mBlockAddr & 1) {
        heads = mBucketHeads;
        tag = 0x90000000;
    } else {
        heads = mFreeHeads;
        tag = 0xA0000000;
    }
    int bucket = INLINE_intlog2(entry->mBlockSize) - 6;
    tTexBlock* head = &heads[bucket];
    int first = head->mSNext;
    if (first == -1) {
        head->mSNext = block;
        entry->mSPrev = bucket | tag;
        entry->mSNext = first;
        return;
    }
    for (int i = first; i >= 0; i = mBlocks[i].mSNext) {
        tTexBlock* cur = &mBlocks[i];
        int next = cur->mSNext;
        if (next == -1) {
            cur->mSNext = block;
            entry->mSPrev = i;
            entry->mSNext = next;
            return;
        }
        if ((heads == mBucketHeads && cur->mBlockAddr > entry->mBlockAddr) || (heads == mFreeHeads && cur->mBlockSize >= entry->mBlockSize)) {
            int prev = cur->mSPrev;
            entry->mSNext = i;
            entry->mSPrev = prev;
            tTexBlock* before;
            if (prev < 0) {
                if ((prev & 0x70000000) == 0x10000000)
                    before = &mBucketHeads[prev & 0xFFFFFFF];
                else
                    before = &mFreeHeads[prev & 0xFFFFFFF];
            } else {
                before = &mBlocks[prev];
            }
            before->mSNext = block;
            mBlocks[entry->mSNext].mSPrev = block;
            return;
        }
    }
}

void tTexMemMan::unlinkFree(int block)
{
    tTexBlock* entry = &mBlocks[block];
    int prev = entry->mSPrev;
    tTexBlock* before;
    if (prev < 0) {
        if ((prev & 0x70000000) == 0x10000000)
            before = &mBucketHeads[prev & 0xFFFFFFF];
        else
            before = &mFreeHeads[prev & 0xFFFFFFF];
    } else {
        before = &mBlocks[prev];
    }
    before->mSNext = entry->mSNext;
    if (entry->mSNext >= 0)
        mBlocks[entry->mSNext].mSPrev = entry->mSPrev;
}

void tTexMemMan::splitBlock(int block, int size)
{
    tTexBlock* entry = &mBlocks[block];
    unlinkFree(block);
    if (size == entry->mBlockSize || mUnusedHead.mNext == -1) {
        entry->mBlockAddr |= 1;
    } else {
        int rest = newBlock();
        tTexBlock* split = &mBlocks[rest];
        split->mBlockAddr = entry->mBlockAddr + size;
        split->mBlockSize = entry->mBlockSize - size;
        split->mId = -1;
        split->mPrev = block;
        split->mNext = entry->mNext;
        if (split->mNext >= 0)
            mBlocks[split->mNext].mPrev = rest;
        entry->mNext = rest;
        addFreeBlock(rest);
        entry->mBlockSize = size;
        entry->mBlockAddr |= 1;
    }
    addFreeBlock(block);
}

void tTexMemMan::freeBlock(int block)
{
    tTexBlock* entry = &mBlocks[block];
    int id = entry->mId;
    if (id != 0x7FFFFFFF) {
        tPS2TexInfo* info = mSlots[id].pTexInfo;
        if ((entry->mBlockAddr >> 2) & 1) {
            info->Unknown28[1] = -1;
            info->mBlock[1] = -1;
        } else {
            info->Unknown28[0] = -1;
            info->mBlock[0] = -1;
        }
    }
    entry->mBlockAddr &= ~0x3F;
    unlinkFree(block);
    addFreeBlock(block);
    // Merge with the free neighbours.
    while (true) {
        int prev = entry->mPrev;
        if (prev >= 0 && (mBlocks[prev].mBlockAddr & 1) == 0) {
            block = prev;
            entry = &mBlocks[prev];
        } else if (entry->mNext < 0 || (mBlocks[entry->mNext].mBlockAddr & 1)) {
            break;
        }
        unlinkFree(block);
        unlinkFree(entry->mNext);
        int next = entry->mNext;
        entry->mBlockSize += mBlocks[next].mBlockSize;
        unlinkBlock(next);
        addFreeBlock(block);
    }
}

void tTexMemMan::freeUnlocked()
{
    int i = mListHead.mNext;
    while (i >= 0) {
        tTexBlock* entry = &mBlocks[i];
        int next;
        for (next = entry->mNext; next >= 0; next = mBlocks[next].mNext) {
            if (mBlocks[next].mBlockAddr & 1)
                break;
        }
        if (entry->mBlockAddr & 1) {
            if (((entry->mBlockAddr >> 1) & 1) == 0)
                freeBlock(i);
        }
        i = next;
    }
}

void tTexMemMan::freeAll()
{
    int i = mListHead.mNext;
    while (i >= 0) {
        tTexBlock* entry = &mBlocks[i];
        int next;
        for (next = entry->mNext; next >= 0; next = mBlocks[next].mNext) {
            if (mBlocks[next].mBlockAddr & 1)
                break;
        }
        if (entry->mBlockAddr & 1) {
            if ((entry->mBlockAddr >> 1) & 1)
                entry->mBlockAddr &= ~2;
            freeBlock(i);
        }
        i = next;
    }
}

int tTexMemMan::findFree(int size)
{
    for (int bucket = INLINE_intlog2(size) - 6; bucket < 24; bucket++) {
        for (int i = mFreeHeads[bucket].mSNext; i >= 0; i = mBlocks[i].mSNext) {
            if (mBlocks[i].mBlockSize >= size)
                return i;
        }
    }
    return -1;
}

int tTexMemMan::findLargestFree()
{
    int bestSize = 0;
    int best = -1;
    for (int i = mListHead.mNext; i >= 0; i = mBlocks[i].mNext) {
        if (!(mBlocks[i].mBlockAddr & 1) && mBlocks[i].mBlockSize >= bestSize) {
            bestSize = mBlocks[i].mBlockSize;
            best = i;
        }
    }
    return best;
}

bool tTexMemMan::evictCheapestBlock(int size, int id, int id2, int frame)
{
    int bucket = INLINE_intlog2(size) - 6;
    int best = -1;
    int bestCost = 0x7FFFFFFF;
    for (int i = mBucketHeads[bucket].mSNext; i >= 0; i = mBlocks[i].mSNext) {
        tTexBlock* entry = &mBlocks[i];
        int blockSize = entry->mBlockSize;
        if (blockSize < size || ((entry->mBlockAddr >> 1) & 1) || entry->mId == id || entry->mId == id2)
            continue;
        tTexUsage* usage = &mTexStats[entry->mId];
        int cost = frame < usage->Frame ? blockSize * usage->Count : 0;
        if (cost < bestCost) {
            bestCost = cost;
            best = i;
        }
    }
    if (best >= 0) {
        freeBlock(best);
        return true;
    }
    return false;
}

void tTexMemMan::evictCheapestRun(int size, int id, int id2, int frame)
{
    int best = -1;
    int bestCost = 0x7FFFFFFF;
    // The run is [start, end); blocks that are locked or hold id or id2 can't be part of one.
    int start = mListHead.mNext;
    tTexBlock* first = &mBlocks[start];
    int flags;
    if (start >= 0 && ((flags = first->mBlockAddr) & 1)) {
        do {
            if (((flags >> 1) & 1) == 0 && first->mId != id && first->mId != id2)
                break;
            start = first->mNext;
            first = &mBlocks[start];
        } while (start >= 0 && ((flags = first->mBlockAddr) & 1));
    }
    int end = start;
    tTexBlock* last = first;
    int total = 0;
    int cost = 0;
    while (end >= 0 && bestCost > 0) {
        if (total >= size) {
            if (cost < bestCost) {
                best = start;
                bestCost = cost;
            }
            total -= first->mBlockSize;
            tTexUsage* usage = &mTexStats[first->mId];
            if ((first->mBlockAddr & 1) && frame < usage->Frame)
                cost -= first->mBlockSize * usage->Count;
            start = first->mNext;
            first = &mBlocks[start];
        } else if ((last->mBlockAddr & 1) && (((last->mBlockAddr >> 1) & 1) || last->mId == id || last->mId == id2)) {
            start = last->mNext;
            first = &mBlocks[start];
            if (start >= 0 && ((flags = first->mBlockAddr) & 1)) {
                do {
                    if (((flags >> 1) & 1) == 0 && first->mId != id && first->mId != id2)
                        break;
                    start = first->mNext;
                    first = &mBlocks[start];
                } while (start >= 0 && ((flags = first->mBlockAddr) & 1));
            }
            end = start;
            last = first;
            total = 0;
            cost = 0;
        } else {
            total += last->mBlockSize;
            tTexUsage* usage = &mTexStats[last->mId];
            if ((last->mBlockAddr & 1) && frame < usage->Frame)
                cost += last->mBlockSize * usage->Count;
            end = last->mNext;
            last = &mBlocks[end];
        }
    }
    if (total >= size && cost < bestCost) {
        best = start;
        bestCost = cost;
    }

    int blocks[4000];
    int count = 0;
    int freed = 0;
    for (int i = best; freed < size; i = mBlocks[i].mNext) {
        if (mBlocks[i].mBlockAddr & 1)
            blocks[count++] = i;
        freed += mBlocks[i].mBlockSize;
    }
    for (int j = 0; j < count; j++)
        freeBlock(blocks[j]);
}

int tTexMemMan::allocBlock(int size, int id, int unknown1, int unknown2, bool align)
{
    if (align)
        size += -size & 0x1FFF;
    if (size <= 0xFF)
        size = 0x100;
    while (true) {
        int block = findFree(size);
        if (block >= 0) {
            splitBlock(block, size);
            mBlocks[block].mId = id;
            return block;
        }
        if (!evictCheapestBlock(size, id, unknown1, unknown2))
            evictCheapestRun(size, id, unknown1, unknown2);
    }
}

int tTexMemMan::findBlock(int id)
{
    for (int i = mListHead.mNext; i >= 0; i = mBlocks[i].mNext) {
        if ((mBlocks[i].mBlockAddr & 1) && mBlocks[i].mId == id)
            return i;
    }
    return -1;
}

void tTexMemMan::freeTexture(int id)
{
    tPS2TexInfo* info = mSlots[id].pTexInfo;
    if (info->mBlock[0] >= 0)
        freeBlock(info->mBlock[0]);
    if (info->mBlock[1] >= 0)
        freeBlock(info->mBlock[1]);
}

// Uploads each mip level through a temporary buffer.
void cPS2TexMan::UploadMipLevels(tPS2TexInfo* info)
{
    char* buffer = new char[info->mDataSize];
    int width = 1 << info->mTex0.TW;
    int height = 1 << info->mTex0.TH;
    int bits = info->mClutBits;
    char* data = static_cast<char*>(info->mData);
    for (int level = 0; level <= info->Unknown24; level++) {
        int size = width * height * bits / 8;
        if (size <= 0xFF)
            size = 0x100;
        MEM_copy(buffer, data, size);
        Swizzle8(width, height, buffer, data);
        data += size;
        width >>= 1;
        height >>= 1;
    }
    delete[] buffer;
    info->Unknown0C = 10;
}

void cPS2TexMan::SetTextureMemType(int value)
{
    Unknown1F58 = value;
}

void cPS2TexMan::Init()
{
    Unknown1F58 = 0;
    InitTexInfo();
    for (int i = 1; i >= 0; i--)
        Unknown1F4C[i] = -1;
    Unknown1F54 = -1;
    mTexMem.init(0, 0x4000000, m_pTexInfo);
    mTexMem2.init(0, 0x1000, m_pTexInfo);
}

void cPS2TexMan::FlushTextureMemory()
{
    mTexMem2.freeAll();
    mTexMem.freeAll();
    for (int i = 1; i >= 0; i--)
        Unknown1F4C[i] = -1;
    Unknown1F54 = -1;
}

void cPS2TexMan::InitTexInfo()
{
    m_iNumBindTextures = 0;
    NumNonBindTextures = 0;
    MEM_fill(m_pTexInfo, 0, sizeof(m_pTexInfo));
    m_pNonBindFreeTexInfo = &m_pTexInfo[1500];
    for (int i = 0; i < 14499; i++)
        m_pNonBindFreeTexInfo[i].NextFree = &m_pNonBindFreeTexInfo[i + 1];
}

// Takes a slot off the free list and gives it a new texture record. Returns the slot index.
int cPS2TexMan::NewNonBindTexID()
{
    tPS2TexSlot* slot = m_pNonBindFreeTexInfo;
    int id = slot - m_pTexInfo;
    m_pNonBindFreeTexInfo = slot->NextFree;
    NumNonBindTextures++;
    m_pTexInfo[id].pTexInfo = new tPS2TexInfo;
    return id;
}

void cPS2TexMan::DeleteNonBindTexID(int id)
{
    delete m_pTexInfo[id].pTexInfo;
    m_pTexInfo[id].NextFree = m_pNonBindFreeTexInfo;
    m_pNonBindFreeTexInfo = &m_pTexInfo[id];
    NumNonBindTextures--;
}

void cPS2TexMan::ClearTexSlots()
{
    // An empty loop over the 500 non-bind slots; retail keeps it (the body was compiled out).
    for (int i = 499; i >= 0; i--) {
    }
}

void cPS2TexMan::NewBindTexID(int id)
{
    m_pTexInfo[id].pTexInfo = new tPS2TexInfo;
    m_iNumBindTextures++;
}

void cPS2TexMan::DeleteBindTexID(int id)
{
    delete m_pTexInfo[id].pTexInfo;
    m_pTexInfo[id].pTexInfo = 0;
    m_iNumBindTextures--;
}

void cPS2TexMan::ClearBindSlots()
{
    // As ClearTexSlots, over the 1500 bind slots.
    for (int i = 1499; i >= 0; i--) {
    }
}

void cPS2TexMan::InitTextureMemory(int base, int size)
{
    mTexMem2.init(base, size, m_pTexInfo);
}

void cPS2TexMan::Purge()
{
    ClearTexSlots();
    ClearBindSlots();
    mTexMem.freeUnlocked();
    mTexMem2.freeUnlocked();
    for (int i = 1; i >= 0; i--)
        Unknown1F4C[i] = -1;
    Unknown1F54 = -1;
}

void cPS2TexMan::func_003673D0() {}

int cPS2TexMan::AllocFrameBlock(int size)
{
    int block = mTexMem.allocBlock(size, -1, -1, -1, true);
    tTexBlock* entry = &mTexMem.mBlocks[block];
    entry->mBlockAddr |= 0x22;
    entry->mId = 0x7FFFFFFF;
    return entry->mBlockAddr >> 13;
}

// 99.81%, see docs/problematic_functions.md.
// Bits per texel of a GS pixel format (0 for an unknown one).
static inline int psmDepth(int psm)
{
    switch (psm) {
    case 0:
    case 1:
    case 0x30:
    case 0x31:
        return 32;
    case 2:
    case 0xA:
    case 0x32:
    case 0x3A:
        return 16;
    case 0x13:
    case 0x1B:
        return 8;
    case 0x14:
    case 0x24:
    case 0x2C:
        return 4;
    }
    return 0;
}

// Bytes per clut entry for a clut format (0 when there is no clut).
static inline int clutEntrySize(int format)
{
    switch (format) {
    case 0:
        return 0;
    case 1:
        return 4;
    case 2:
        return 2;
    }
    return 0;
}

// TEX0's CPSM for a clut format: PSMCT32 or PSMCT16.
static inline int clutPsm(int format)
{
    switch (format) {
    case 0:
        return 0;
    case 1:
        return 0;
    case 2:
        return 2;
    }
    return 0;
}

int cPS2TexMan::AddTexture(const char* data, const char* name, unsigned int width, unsigned int height,
                           unsigned int lastLevel, eGMTexelFormat texelFormat, eGMClutFormat clutFormat,
                           const char* clut, eGMTexLockType lock, bool copy, int index)
{
    int id;
    if (index < 0) {
        id = NewNonBindTexID();
    } else {
        NewBindTexID(index);
        id = index;
    }
    tPS2TexInfo* info = m_pTexInfo[id].pTexInfo;
    strncpy(info->mName, name, 8);
    info->Unknown00 = copy;
    info->Unknown0C = texelFormat;
    info->Unknown28[0] = -1;
    info->mBlock[0] = -1;
    info->Unknown28[1] = -1;
    info->Unknown24 = lastLevel;
    info->mBlock[1] = -1;
    int psm;
    switch (texelFormat) {
    case GM_TEXEL_RGB888:
        psm = 1; // PSMCT24
        break;
    case GM_TEXEL_ARGB1555:
        psm = 2; // PSMCT16
        break;
    case GM_TEXEL_INDEX8:
    case GM_TEXEL_INDEX8S:
        psm = 0x13; // PSMT8
        break;
    case GM_TEXEL_INDEX4:
    case GM_TEXEL_INDEX4S:
        psm = 0x14; // PSMT4
        break;
    case GM_TEXEL_ARGB8888:
    default:
        psm = 0; // PSMCT32
        break;
    }
    int depth = psmDepth(psm);
    info->mClutBits = depth;
    if (depth <= 0)
        return -1;

    if (data) {
        int dataSize = 0;
        int memSize = 0;
        for (int level = 0; level <= static_cast<int>(lastLevel); level++) {
            int levelWidth = width >> level;
            int levelHeight = height >> level;
            int size = levelWidth * levelHeight * depth / 8;
            if (size < 0x100)
                size = 0x100;
            dataSize += size;
            memSize += texLevelSize(levelWidth, levelHeight, depth);
        }
        info->Unknown14 = memSize;
        info->mDataSize = dataSize;
        if (info->Unknown00) {
            info->mData = new char[dataSize];
            MEM_copy(info->mData, data, dataSize);
        } else {
            info->mData = const_cast<char*>(data);
        }
    } else {
        info->mData = 0;
        info->mDataSize = 0;
        info->Unknown14 = texLevelSize(width, height, depth);
    }

    int entrySize;
    if (clut && (entrySize = clutEntrySize(clutFormat)) != 0) {
        {
            int entries = info->Unknown0C == 11 || info->Unknown0C == 12 ? 0x10 : 0x100;
            if (info->Unknown00) {
                info->mClut = new char[0x400];
                MEM_copy(info->mClut, clut, entries * entrySize);
            } else {
                info->mClut = const_cast<char*>(clut);
            }
        }
    } else {
        info->mClut = 0;
    }

    // TEX1: mipmapped textures filter trilinearly with a fixed LOD bias.
    int lcm = 0;
    int l = 0;
    int k = -0xB9;
    int mmin = 5;
    if (lastLevel == 0) {
        lcm = 1;
        l = lastLevel;
        k = 0;
        mmin = 1;
    }
    // TEX0: TBW, PSM, TW, TH, TCC, CPSM, and CLD for the clut formats
    uint64_t* tex0 = reinterpret_cast<uint64_t*>(&info->mTex0);
    int tw = INLINE_intlog2(width - 1);
    int th = INLINE_intlog2(height - 1);
    int cpsm = clutPsm(clutFormat);
    *tex0 =
        (static_cast<uint64_t>((width + 63) >> 6) << 14) | (static_cast<int64_t>(psm) << 20) |
        (static_cast<int64_t>(tw + 1) << 26) | (static_cast<int64_t>(th + 1) << 30) | 0x400000000 |
        (static_cast<int64_t>(cpsm) << 51) | (static_cast<int64_t>(depth <= 8) << 61);
    *reinterpret_cast<uint64_t*>(&info->mTex1) = lcm | (static_cast<int64_t>(lastLevel) << 2) | 0x20 | (mmin << 6) |
                                                      (static_cast<int64_t>(l) << 19) | (static_cast<int64_t>(k) << 32);
    if (lastLevel != 0) {
        // MIPTBP1 and MIPTBP2: the buffer widths of levels 1-6
        info->mMipTbp[0] = (static_cast<uint64_t>((width + 127) >> 7) << 14) |
                           (static_cast<uint64_t>((width + 255) >> 8) << 34) |
                           (static_cast<uint64_t>((width + 511) >> 9) << 54);
        info->mMipTbp[1] = (static_cast<uint64_t>((width + 1023) >> 10) << 14) |
                           (static_cast<uint64_t>((width + 2047) >> 11) << 34) |
                           (static_cast<uint64_t>((width + 4095) >> 12) << 54);
    }

    if (lock == GM_TEXTYPE_LOCKED) {
        int block = mTexMem.allocBlock(info->Unknown14, id, -1, -1, true);
        tTexBlock* entry = mTexMem.GetBlock(block);
        entry->mBlockAddr |= 2;
        info->Unknown28[0] = entry->mBlockAddr >> 8;
        info->mBlock[0] = block;
    } else if (lock == GM_TEXTYPE_WINDOW) {
        int block = mTexMem.allocBlock(info->Unknown14 + 0x2000, id, -1, -1, true);
        tTexBlock* entry = mTexMem.GetBlock(block);
        entry->mBlockAddr |= 0x22;
        int tbp = entry->mBlockAddr >> 8;
        info->mBlock[0] = block;
        tbp += -tbp & 0x1F;
        info->Unknown28[0] = tbp;
    }

    if (info->Unknown00) {
        if (info->Unknown0C == 9) {
            if (mTexMem2.mSize < info->Unknown14 && lock == GM_TEXTYPE_DYNAMIC)
                UploadMipLevels(info);
            else
                info->mTex0.PSM = 0x1B; // PSMT8H
        }
    } else if (info->Unknown0C == 9) {
        info->mTex0.PSM = 0x1B; // PSMT8H
    }
    return id;
}

void cPS2TexMan::UnlockTexture(int id)
{
    tPS2TexInfo* info = m_pTexInfo[id].pTexInfo;
    if (info->Unknown28[0] != -1) {
        tTexMemMan* memory = info->Unknown0C != 9 ? &mTexMem : &mTexMem2;
        memory->GetBlock(info->mBlock[0])->mBlockAddr &= ~2;
    }
}

void cPS2TexMan::RemoveTexture(int id)
{
    tPS2TexInfo* info = m_pTexInfo[id].pTexInfo;
    if (info->Unknown28[0] != -1) {
        tTexMemMan* memory = info->Unknown0C != 9 ? &mTexMem : &mTexMem2;
        memory->freeBlock(info->mBlock[0]);
    }
    if (info->Unknown28[1] != -1)
        mTexMem.freeBlock(info->mBlock[1]);
    if (info->Unknown00) {
        if (info->mData)
            delete[] static_cast<char*>(info->mData);
        if (info->mClut)
            delete[] static_cast<char*>(info->mClut);
    }
    if (id < 1500)
        DeleteBindTexID(id);
    else
        DeleteNonBindTexID(id);
    int none = -1;
    for (int i = 1; i >= 0; i--)
        Unknown1F4C[i] = none;
    Unknown1F54 = -1;
}

int cPS2TexMan::AddLockedFrameTexture(int width, int height, eGMTexelFormat texelFormat)
{
    return AddTexture(0, "LockTex", width, height, 0, texelFormat, GM_CLUT_NONE, 0,
                      GM_TEXTYPE_WINDOW, false, -1);
}

void cPS2TexMan::SetNewTextureData(int id, const char* data, unsigned int width, unsigned int height,
                                   unsigned int depth, eGMTexelFormat texelFormat, eGMClutFormat clutFormat,
                                   const char* clut, bool copy)
{
    tPS2TexInfo* info = m_pTexInfo[id].pTexInfo;
    if (copy) {
        if (data)
            MEM_copy(info->mData, data, info->mDataSize);
        if (clut)
            MEM_copy(info->mClut, clut, 4 << info->mClutBits);
    }
    EvictTexture(id);
}

// The larger of two ints (no source name; retail needs the level size as one inlined call).
static inline int maxInt(int a, int b)
{
    return a >= b ? a : b;
}

void cPS2TexMan::EvictTexture(int id)
{
    tPS2TexInfo* info = m_pTexInfo[id].pTexInfo;
    if (info->Unknown28[0] != -1) {
        if (info->Unknown0C != 9)
            mTexMem.freeTexture(id);
        else
            mTexMem2.freeTexture(id);
    }
    for (int i = 0; i < 2; i++)
        Unknown1F4C[i] = -1;
    Unknown1F54 = -1;
}

void cPS2TexMan::SetTextureFilter(int id, int mmin, int mmag, int l, int k)
{
    tPS2TexInfo* info = m_pTexInfo[id].pTexInfo;
    info->mTex1.L = l;
    info->mTex1.K = k;
    info->mTex1.MMIN = mmin;
    info->mTex1.MMAG = mmag;
}

// Sets the texture function (GS TEX0 TFX) of a texture.
void cPS2TexMan::SetTextureFunction(int id, int tfx)
{
    if (id != -1) {
        m_pTexInfo[id].pTexInfo->mTex0.TFX = tfx;
    }
}

} // namespace ssx::online::ssx3::game
