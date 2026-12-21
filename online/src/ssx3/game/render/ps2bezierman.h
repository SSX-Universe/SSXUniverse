// Copied from SSX 3 (the decomp's src/render/ps2bezierman.h).
#ifndef RENDER_PS2BEZIERMAN_H
#define RENDER_PS2BEZIERMAN_H

#include "render/bezierman.h"
#include "render/beziercache.h"

namespace ssx::online::ssx3::game {

// One 256-byte entry of the VIF packet cache.
struct tVifCacheEntry {
    char Unknown00[0x100];
};

// An element with an empty constructor: retail keeps the set-up of a two-element constructor loop in
// cPS2BezierMan's constructor. Which member holds the pair isn't known.
struct tBezierElement {
    tBezierElement() {}

    float Unknown0; // Init sets the first to 8.0f
};

// An entry of the three patch lists.
struct tPatchEntry {
    /* 0x0 */ tPatchRecord* Patch;
    /* 0x4 */ int Flag; // the bool AddPatch is given
    /* 0x8 */ int Type; // which list: 0, 1 or 2
    /* 0xC */ short mCache; // the patch's cache entry at its level; -1 until DrawPatches gets one (July 17 assert
                            // "Patch.mCache >= 0" in ps2bezierman.cpp)
    /* 0xE */ char Unknown0E[0x2];
};

// An entry of the list for patches whose four lod bytes do not agree on one of those three levels. Type is 2 if
// any lod byte is 8, else 0. DrawPatches passes it to QueueMixedPatch as a tPatchEntry.
struct tMixedPatchEntry : public tPatchEntry {
    /* 0x10 */ unsigned char Lod[4];
};

// A patch QueuePatches queued without a pass (no source name).
struct tQueuedPatch {
    /* 0x0 */ short Textures[2]; // the patch's m_sTextures[0] and [1]
    /* 0x4 */ int Level;
    /* 0x8 */ tVifCacheEntry* Vif;
    /* 0xC */ const tPatchEntry* Entry;
};

// The patch lists' sizes and the cache's (retail: 900, 220 and 50 patches a level plus 75 mixed; 900, 220 and 140
// cached grids). PORT: a widened view and longer render distances see far more patches than the PS2's lists
// held, and a patch past the end of its list or without a cache entry is not drawn at all (holes in the course).
enum {
    kMax4x4Patches = 4096,
    kMax6x6Patches = 1024,
    kMax8x8Patches = 2048,
    kMaxMixedPatches = 2048,
    kMax8x8Cached = 4096, // the 8x8 and the mixed patches (the Terrain detail setting draws many more at 8x8)
};

// The PS2 patch renderer (the PSP's cPSPBezierMan). Size 0x9C90. Only the members used by decompiled code are
// declared.
class cPS2BezierMan : public cBezierMan {
public:
    cPS2BezierMan();
    virtual ~cPS2BezierMan();
    virtual void Init();
    virtual void Purge();
    virtual void Reset();
    virtual void SetNearLOD(float lod);
    virtual void SetFarLOD(float lod);
    virtual float GetNearLOD();
    virtual float GetFarLOD();
    virtual void SetLmapStart(int start);
    virtual void EnableWireMode(bool enable);
    virtual void EnableLightMaps(bool enable);
    virtual void EnableShadows(bool enable);
    virtual bool IsWireModeEnabled();
    virtual bool IsLightMapsEnabled();
    virtual bool IsShadowsEnabled();
    virtual void ClearPatches();
    virtual void DrawPatches();
    virtual void AddPatch(tPatchRecord* patch, const unsigned char* lod, const int* indices, bool flag);
    virtual void AddPatch(tPatchRecord* patch, const unsigned char* lod, const int* indices, bool flag,
                          tLightMats* lights);
    // The cache's first basis table and first derivative table.
    t4Vector* GetBezST() { return mCache.mBezST[0]; }
    t4Vector* GetBezdST() { return mCache.mBezdST[0]; }
    // Unnamed; Init calls it. It only clears the patch lists.
    void ClearPatchLists();
    // Unnamed: CheckProjectiveTexturesHits for the bounding box of the patch.
    unsigned int GetProjTexMask(tPatchRecord* patch); // descriptive name
    tVifCacheEntry* GetVifCache(int entry, int buffer);
    // Unnamed: queues the snow sparkles of a patch, as many as its size and the sparkle settings ask for.
    void DrawSparkles(const tPatchRecord* patch, const tPatchEntry* entry, uint64_t*& packet); // descriptive name
    // Unnamed: sets up the sparkle draw state and queues the sparkles of patch list 3 and of the mixed list's
    // entries with a type above 0 (DrawPatches).
    void QueueSparkles(uint64_t*& packet);
    // Unnamed: queues a patch whose cache entry is ready: a call of its cached VIF data and the passes the patch
    // asks for, or, with none, records it in Unknown5368 (DrawPatches).
    void QueuePatches(int level, int index, const tPatchEntry* entry, uint64_t*& packet);
    // PORT: QueuePatches' native form (ps2bezierman.cpp).
    void DrawPatchNative(int level, int index, const tPatchEntry* entry, const unsigned char* lod = 0);
    // Unnamed: QueuePatches for a level 2 patch, with an optional upload of the patch's four lod bytes and
    // control points first (DrawPatches passes the mixed list's).
    void QueueMixedPatch(int index, const tPatchEntry* entry, const unsigned char* lod, uint64_t*& packet);
    // Unnamed: writes a cache entry's VIF packet (DrawPatches).
    void BuildVifCache(int level, int index); // descriptive name
    // Unnamed: queues the reflection pass, which uploads the cache entry's normals and mSpecularMatrix, then starts a
    // VU1 program from programs (kBezierVUProgramsByLevel[level]) (DrawPatches).
    void DrawSpecularPass(const tBezierCacheEntry* cacheEntry, const tPatchRecord* patch, int level,
                       const int* programs, const tPatchEntry* entry, uint64_t*& packet);
    // Unnamed: adds a pass for each projective texture in mask, each starting a VU1 program from programs.
    void DrawProjTexPasses(int type, const int* programs, const tPatchEntry* entry, int mask,
                       uint64_t*& packet);

    /* 0x0008 */ char Unknown008[0x8];
    /* 0x0010 */ tBezierCache mCache;
    /* 0x0330 */ char Unknown330[0xC];
    /* 0x033C */ float mNearLODcm;
    /* 0x0340 */ float mFarLODcm;
    /* 0x0344 */ bool mWireModeEnabled;
    /* 0x0348 */ bool mBasePassEnabled;
    /* 0x034C */ bool mLightMapsEnabled;
    /* 0x0350 */ bool mShadowsEnabled;
    /* 0x0354 */ int mLmapStart;
    /* 0x0358 */ tBezierElement Unknown358[2];
    // Descriptive names from here on, except VifCache (no PSP or prototype names).
    /* 0x0360 */ t4Matrix mSpecularMatrix; // loaded into VU1 for the normal pass (DrawSpecularPass)
    /* 0x03A0 */ char Unknown3A0[0x40];
    // VU1 parameters that DrawSparkles copies into the sparkle packet: the spin rotation and the colour.
    /* 0x03E0 */ t4Matrix mSparkleRotation;
    /* 0x0420 */ t4Vector mSparkleColour;
    // cDetailSystem::m_PS2SparkleSize, m_PS2MinSparkleSize and m_PS2MaxSparkleSize (DrawPatches).
    /* 0x0430 */ float mSparkleSize[3];
    /* 0x043C */ int mNumSparkles; // the sparkle count, sent with mSparkleColour's quadword pair
    // Three buffers that Purge frees, named after their memory tracker labels ("4x4VifCache" etc.).
    /* 0x0440 */ tVifCacheEntry* m4x4VifCache; // 900 entries
    /* 0x0444 */ tVifCacheEntry* m6x6VifCache; // 220 entries
    /* 0x0448 */ tVifCacheEntry* m8x8VifCache; // 140 entries
    /* 0x044C */ tVifCacheEntry* VifCache[3]; // the same three buffers
    // Four patch lists, each a count and its entries; ClearPatches empties them.
    // (PORT: kMax... below; the offsets are retail's.)
    /* 0x0458 */ int mNum4x4Patches;
    /* 0x045C */ tPatchEntry m4x4Patches[kMax4x4Patches];
    /* 0x3C9C */ int mNum6x6Patches;
    /* 0x3CA0 */ tPatchEntry m6x6Patches[kMax6x6Patches];
    /* 0x4A60 */ int mNum8x8Patches;
    /* 0x4A64 */ tPatchEntry m8x8Patches[kMax8x8Patches];
    /* 0x4D84 */ int mNumMixedPatches;
    /* 0x4D88 */ tMixedPatchEntry mMixedPatches[kMaxMixedPatches];
    /* 0x5364 */ int mNumQueuedPatches;
    // Patches QueuePatches queued without a pass (the count isn't known; the array is sized to fill the class).
    /* 0x5368 */ tQueuedPatch mQueuedPatches[kMax4x4Patches + kMax6x6Patches + kMax8x8Patches];
    char Unknown9C88[0x8];
};

// Per level, the VU1 program addresses the patch passes start (filled by func_00393048; pairs of words, of which
// the passes read the first).
extern int* kBezierVUProgramsByLevel[4];
// The fourth of those tables (kBezierVUProgramsByLevel[3]), which QueueMixedPatch uses directly.
extern int64_t kBezierVUProgramsLevel3[]; // render/vifpacket.cpp's 64-bit entries, read as word pairs
// The matrix DrawPatches multiplies its camera-driven rotation by for Unknown360 (bss).
extern t4Matrix& gPatchBaseMatrix;
// The scale DrawPatches gives the camera position for the angles of that rotation (-0.0005).
extern float kBezierDepthBias;

// Unnamed: see docs/unnamed_symbols.md.
void drawWireGrid(const t3Vector* points, const t2Vector* uvs, int n);
void vuRandom(float* value);

// Unnamed, empty; Purge calls it (render/ps2bezierman).
void func_0038D660();

// Inline bodies (their out-of-line copies are in inline/ps2bezierman_394BC0).
inline void cPS2BezierMan::SetNearLOD(float lod)
{
    mNearLODcm = lod;
}

inline void cPS2BezierMan::SetFarLOD(float lod)
{
    mFarLODcm = lod;
}

inline float cPS2BezierMan::GetNearLOD()
{
    return mNearLODcm * port_terrain_detail(); // PORT: see GetFarLOD
}

inline float cPS2BezierMan::GetFarLOD()
{
    // PORT: the Terrain detail setting moves the coarser grids further out, so the seams between detail levels open
    // their small gaps where they can't be seen.
    return mFarLODcm * port_terrain_detail();
}

inline void cPS2BezierMan::SetLmapStart(int start)
{
    mLmapStart = start;
}

inline void cPS2BezierMan::EnableWireMode(bool enable)
{
    mWireModeEnabled = enable;
}

inline void cPS2BezierMan::EnableLightMaps(bool enable)
{
    mLightMapsEnabled = enable;
}

inline void cPS2BezierMan::EnableShadows(bool enable)
{
    mShadowsEnabled = enable;
}

inline bool cPS2BezierMan::IsWireModeEnabled()
{
    return mWireModeEnabled;
}

inline bool cPS2BezierMan::IsLightMapsEnabled()
{
    return mLightMapsEnabled;
}

inline bool cPS2BezierMan::IsShadowsEnabled()
{
    return mShadowsEnabled;
}

inline tVifCacheEntry* cPS2BezierMan::GetVifCache(int entry, int buffer)
{
    return &VifCache[buffer][entry];
}

} // namespace ssx::online::ssx3::game

#endif /* RENDER_PS2BEZIERMAN_H */
