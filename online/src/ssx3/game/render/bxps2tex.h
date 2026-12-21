// Copied from SSX 3 (the decomp's src/render/bxps2tex.h).
#ifndef RENDER_BXPS2TEX_H
#define RENDER_BXPS2TEX_H

#include "common.h"
#include "render/graphicsman.h"

namespace ssx::online::ssx3::game {

// The GS TEX1 register (the SDK's sceGsTex1).
struct sceGsTex1 {
    uint64_t LCM : 1;
    uint64_t Pad0 : 1;
    uint64_t MXL : 3;
    uint64_t MMAG : 1;
    uint64_t MMIN : 3;
    uint64_t MTBA : 1;
    uint64_t Pad1 : 9;
    uint64_t L : 2;
    uint64_t Pad2 : 11;
    uint64_t K : 12;
    uint64_t Pad3 : 20;
};

// The GS TEX0 register (the SDK's sceGsTex0).
struct sceGsTex0 {
    uint64_t TBP0 : 14;
    uint64_t TBW : 6;
    uint64_t PSM : 6;
    uint64_t TW : 4;
    uint64_t TH : 4;
    uint64_t TCC : 1;
    uint64_t TFX : 2;
    uint64_t CBP : 14;
    uint64_t CPSM : 4;
    uint64_t CSM : 1;
    uint64_t CSA : 5;
    uint64_t CLD : 3;
};

// One texture slot, allocated as "BTexInfo" or "NBTexInfo". Size 0x58; only what decompiled code uses is
// declared.
struct tPS2TexInfo {
    /* 0x00 */ int Unknown00; // nonzero when the record owns mData and mClut
    /* 0x04 */ char mName[0x8];
    /* 0x0C */ int Unknown0C; // the texel format; 9 keeps the texture in the second memory manager
    /* 0x10 */ int mDataSize;
    /* 0x14 */ int Unknown14; // the bytes of GS memory all levels take
    /* 0x18 */ int mClutBits; // bits per texel (4 and 8 have a clut of 4 << mClutBits bytes)
    /* 0x1C */ void* mData;
    /* 0x20 */ void* mClut;
    /* 0x24 */ int Unknown24; // the last mip level
    /* 0x28 */ int Unknown28[2]; // -1 while the matching block isn't held
    /* 0x30 */ int mBlock[2];
    /* 0x38 */ sceGsTex0 mTex0;
    /* 0x40 */ sceGsTex1 mTex1;
    /* 0x48 */ uint64_t mMipTbp[2]; // MIPTBP1 and MIPTBP2 with only the TBW fields set
};

// One entry of the texture slot table. A free slot holds the link to the next free one.
union tPS2TexSlot {
    tPS2TexInfo* pTexInfo; // July 17 name ("m_pTexInfo[texid].pTexInfo")
    tPS2TexSlot* NextFree;
};

// One block of texture memory (no type name known). Size 0x1C. mBlockAddr, mBlockSize, mSPrev and mSNext are the July 17
// asserts' names ("!(Block->mBlockAddr & VRB_USED)", "Size <= Block->mBlockSize", "Block->mSPrev != -1",
// "Prev->mSNext == BlockIdx"), at the same offsets there.
struct tTexBlock {
    /* 0x00 */ int mBlockAddr; // the block's address; bit 0 (VRB_USED): in use, bit 1 (VRB_LOCKED)
    /* 0x04 */ int mBlockSize;
    /* 0x08 */ int mId;
    /* 0x0C */ int mPrev; // below 0: a list head, see unlinkBlock
    /* 0x10 */ int mNext;
    /* 0x14 */ int mSPrev; // the free list links
    /* 0x18 */ int mSNext;
};

// Per texture ID: when it was last used and how often (no source name). Size 0x8.
struct tTexUsage {
    /* 0x0 */ int Frame;
    /* 0x4 */ int Count;
};

// Indexed by texture ID (16000 entries, as cPS2TexMan::m_pTexInfo). July 17 name (resetTextureUsage's assert
// "!((int)mTexStats & 0xf)").
void resetTextureUsage(); // unnamed (bxps2tex)
extern tTexUsage mTexStats[16000];

// A texture memory manager (no source name). Size 0x23F0; only what decompiled code uses is declared. The
// block table is used through mBlocks, which can point at its uncached address.
struct tTexMemMan {
    tTexMemMan() { mBlocks = mBlockData; } // inlined in cPS2GraphicsMan::Init's new
    tTexBlock* GetBlock(int block) { return &mBlocks[block]; }
    void init(int base, int size, tPS2TexSlot* slots); // sets the memory range up
    void copyToScratchpad();                                       // switches to the uncached block table
    void copyFromScratchpad();                                       // switches back
    int newBlock();                                        // takes an unused block record
    void unlinkBlock(int block);                              // moves a block to the unused list
    void addFreeBlock(int block);                              // puts a block on its free list
    void splitBlock(int block, int size);                    // takes a free block, splitting off the rest
    int findFree(int size);                                // finds a free block of at least size, or -1
    // Frees the cheapest used block of at least size (not locked, not id or id2), weighing the blocks used since
    // frame; false if there is none.
    bool evictCheapestBlock(int size, int id, int id2, int frame);
    void evictCheapestRun(int size, int id, int id2, int frame); // frees the cheapest run of neighbouring blocks
    void unlinkFree(int block);                              // takes a block off its free list
    void freeUnlocked(); // descriptive name
    void freeAll(); // descriptive name
    int findLargestFree(); // the largest block that isn't in use, or -1
    void freeBlock(int block); // frees a block
    int allocBlock(int size, int id, int unknown1, int unknown2, bool align); // allocates a block
    int findBlock(int id);     // the used block holding id, or -1
    void freeTexture(int id);    // frees a texture's blocks

    /* 0x0000 */ tTexBlock mBlockData[4000];
    /* 0x1FF0 */ tTexBlock* mBlocks;
    /* 0x1FF4 */ int mSize;
    /* 0x1FF8 */ tTexBlock mBucketHeads[24];
    /* 0x21D4 */ tTexBlock mFreeHeads[24];
    /* 0x23B0 */ tTexBlock mListHead;
    /* 0x23CC */ tTexBlock mUnusedHead;
    /* 0x23E8 */ tPS2TexSlot* mSlots;
    /* 0x23EC */ char Unknown23EC[0x4];
};

// The uncached address of a range, and its release (defined in their own src/inline units).
void* loadScratchpad(void* ptr, int size, int mode);
void storeScratchpad(void* ptr, int size, int mode);

// The PS2 texture slot table. The class's real name is unknown (the PSP build keeps the same counts and
// array inside cPSPGraphicsMan). Only the members used by decompiled code are declared.
class cPS2TexMan {
public:
    void func_003673D0(); // unnamed; empty on the PS2 (cPS2GraphicsMan::DrawFrame calls it)
    void NewBindTexID(int id);
    int NewNonBindTexID();
    void DeleteNonBindTexID(int id);
    void DeleteBindTexID(int id);
    void InitTexInfo();
    int AddTexture(const char* data, const char* name, unsigned int width, unsigned int height,
                   unsigned int lastLevel, eGMTexelFormat texelFormat, eGMClutFormat clutFormat, const char* clut,
                   eGMTexLockType lock, bool copy, int index);
    int AddLockedFrameTexture(int width, int height, eGMTexelFormat texelFormat);
    void SetNewTextureData(int id, const char* data, unsigned int width, unsigned int height, unsigned int depth,
                           eGMTexelFormat texelFormat, eGMClutFormat clutFormat, const char* clut, bool copy);
    void UploadMipLevels(tPS2TexInfo* info);
    void SetTextureMemType(int value);
    // Texture swizzling for upload, each in its own _Unknown unit (unnamed): whole textures (Swizzle4 4-bit,
    // Swizzle8 8-bit), their tiles (Swizzle4Tile, Swizzle8Tile) and one block (Swizzle4Block, Swizzle8Block).
    int Swizzle4Block(unsigned char* src, unsigned char* dst);
    int Swizzle8Block(unsigned char* src, unsigned char* dst);
    int Swizzle4Tile(int width, int height, unsigned char* src, unsigned char* dst);
    int Swizzle8Tile(int width, int height, unsigned char* src, unsigned char* dst);
    int Swizzle4(int width, int height, unsigned char* src, unsigned char* dst);
    int Swizzle8(int width, int height, char* buffer, char* data);
    // In its own _Unknown unit: sets two bits (35-36) of a texture's 64-bit register word at pTexInfo+0x38.
    void SetTextureFunction(int id, int value); // descriptive name
    // Negative IDs count as valid. The PSP keeps this table in cPSPGraphicsMan, whose IsValidTexture this is;
    // on the PS2 it is inlined into cPS2GraphicsMan::IsValidTexture.
    bool IsValidTexture(int id)
    {
        if (id >= 0) {
            if (id < 16000) {
                return m_pTexInfo[id].pTexInfo != 0;
            }
            return false;
        }
        return true;
    }
    void Init(); // descriptive name
    void FlushTextureMemory(); // descriptive name
    void ClearTexSlots();
    void ClearBindSlots();
    void InitTextureMemory(int base, int size); // descriptive name
    void Purge(); // descriptive name
    int AllocFrameBlock(int size); // descriptive name
    void UnlockTexture(int id); // descriptive name
    void RemoveTexture(int id); // frees a texture's slot and memory
    // Adds a DMA packet that makes the texture the render target (FRAME_1, SCISSOR_1, XYOFFSET_1).
    void AddFrameTargetPacket(int id, uint64_t*& packet);
    // Adds a DMA packet that fills the texture with colour, leaving a one-pixel border (a sprite, then SCISSOR_1).
    void AddClearPacket(int id, const tARGB& colour, uint64_t*& packet);
    void appendUploadPacket(uint64_t*& packet);
    // Adds DMA packets that upload each mip level of the texture, then a call into chain.
    void AddUploadPacket(int id, uint64_t*& chain, uint64_t*& packet);
    // Adds a DMA packet that uploads the texture's clut to its second block, then a call into chain.
    void AddClutUploadPacket(int id, uint64_t*& chain, uint64_t*& packet);
    // Adds a DMA packet that binds the texture to context 1 or 2 (TEX0, TEX1 and the MIPTBP registers), unless it
    // is already bound there.
    void AddBindPacket(int id, int context, uint64_t*& packet);
    // Makes sure the textures of both GS contexts are in GS memory, queueing their uploads in the scratchpad
    // ring, then adds their register settings to the chain (unnamed).
    void EnsureResident(int id, int otherId, int level, uint64_t*& chain, char*& upload);
    void ClearActiveTextures(); // unnamed: sets Unknown1F4C and Unknown1F54 to -1
    void EvictTexture(int id); // descriptive name
    void SetTextureFilter(int id, int mmin, int mmag, int l, int k); // sets the texture's TEX1 filtering

    // m_iNumBindTextures, m_pTexInfo and m_pNonBindFreeTexInfo are the July 17 asserts' names ("m_iNumBindTextures==0",
    // "!m_pTexInfo[texid].pTexInfo", "m_pNonBindFreeTexInfo"), at the same offsets there.
    /* 0x0 */ int m_iNumBindTextures;
    /* 0x4 */ int NumNonBindTextures;
    /* 0x0008 */ tPS2TexSlot m_pTexInfo[16000];
    /* 0x1F48 */ tPS2TexSlot* m_pNonBindFreeTexInfo; // the head of the free list
    /* 0x1F4C */ int Unknown1F4C[2];
    /* 0x1F54 */ int Unknown1F54;
    /* 0x1F58 */ int Unknown1F58;
    /* 0x1F5C */ char Unknown1F5C[0x4];
    /* 0x1F60 */ tTexMemMan mTexMem;
    /* 0x4350 */ tTexMemMan mTexMem2; // for textures whose Unknown0C is 9
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_BXPS2TEX_H */
