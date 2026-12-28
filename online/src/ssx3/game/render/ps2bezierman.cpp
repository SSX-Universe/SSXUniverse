// Copied from SSX 3 (the decomp's src/render/ps2bezierman.cpp).
#include "common.h"
#include "render/ps2bezierman.h"
#include "bx/bxvertex.h"
#include "render/ps2graphicsman.h"
#include "render/rendertoggles.h"
#include "outside.h"
#include "eamath.h"
#include "world/worldcache.h"
#include "render/detailsystem.h"
#include "render/bxps2tex.h"
#include "render/bxps2ds.h"

namespace ssx::online::ssx3::game {

// PORT: the native renderer draws a cached patch grid (port/game/graphics_patch.cpp) in place of the VIF packets
// that called the VU1 bezier programs.
void portDrawPatchGrid(cPS2GraphicsMan* graphics, const t3Vector* pos, const t2Vector* uv, const t2Vector* lightUV, int n);
void portStitchPatchEdges(t3Vector* pos, t2Vector* uv, t2Vector* lightUV, int n, const unsigned char* lod);
void portDrawPatchProjTex(cPS2GraphicsMan* graphics, const t3Vector* pos, int n, const tShdwRend& projTex,
                          const t3Vector& boxMin, const t3Vector& boxMax);
void portDrawPatchSparkles(cPS2GraphicsMan* graphics, const t4Vector* bm, int count, const t4Matrix& rotation,
                           const t4Vector& colour, const float* sizes);
void portDrawPatchSpecular(cPS2GraphicsMan* graphics, const t3Vector* pos, const t3Vector* normals, int n,
                           const t4Matrix& specular, int texture, int blend, int mesh = -1);
// ONLINE: port/graphics_patch.cpp's meshes.
bool portPatchInShadow(cPS2GraphicsMan* graphics, const t3Vector& boxMin, const t3Vector& boxMax);
bool portPatchMeshReady(int level, int index, const unsigned char* lod, bool normals);
void portMakePatchMesh(int level, int index, const unsigned char* lod, const t3Vector* pos, const t2Vector* uv,
                       const t2Vector* lightUV, const t3Vector* normals, int n);
void portDrawPatchMesh(cPS2GraphicsMan* graphics, int level, int index);
int portPatchMeshId(int level, int index);

extern int64_t kBezierVUProgramsLevel0[]; // render/vifpacket.cpp's type (PS2 long)
extern int64_t kBezierVUProgramsLevel1[]; // render/vifpacket.cpp's type (PS2 long)
extern int64_t kBezierVUProgramsLevel2[]; // render/vifpacket.cpp's type (PS2 long)
extern int64_t kBezierVUProgramsLevel3[]; // render/vifpacket.cpp's type (PS2 long)
// Each table holds 64-bit entries that the code reads as pairs of 32-bit words (as on the PS2).
int* kBezierVUProgramsByLevel[4] = {(int*)kBezierVUProgramsLevel0, (int*)kBezierVUProgramsLevel1, (int*)kBezierVUProgramsLevel2,
                                    (int*)kBezierVUProgramsLevel3};

cPS2BezierMan::cPS2BezierMan()
{
    Init();
}

cPS2BezierMan::~cPS2BezierMan()
{
    Purge();
}

cBezierMan* cBezierMan::construct()
{
    return new cPS2BezierMan;
}

// Texture coordinates for the 6x6 and 8x8 patch grids, in the block after the base matrix gPatchBaseMatrix (the 6x6 table
// has room for eight columns; see docs/unnamed_symbols.md).
struct tBezierUvTables {
    /* 0x00 */ char Unknown00[0x40]; // gPatchBaseMatrix, the base matrix
    /* 0x40 */ t2Vector Grid6[8][6];
    /* 0x1C0 */ t2Vector Grid8[8][8];
};

void cPS2BezierMan::Init()
{
    mCache.Init(kMax4x4Patches, kMax6x6Patches, kMax8x8Cached, 0, 0x92, 0x5D);
    m4x4VifCache = new tVifCacheEntry[kMax4x4Patches];
    m6x6VifCache = new tVifCacheEntry[kMax6x6Patches];
    m8x8VifCache = new tVifCacheEntry[kMax8x8Cached];
    VifCache[0] = m4x4VifCache;
    mLmapStart = 0;
    VifCache[1] = m6x6VifCache;
    mNearLODcm = 3000.0f;
    VifCache[2] = m8x8VifCache;
    mWireModeEnabled = true;
    mBasePassEnabled = true;
    mLightMapsEnabled = true;
    mShadowsEnabled = true;
    mFarLODcm = 15000.0f;
    Unknown358[0].Unknown0 = 8.0f;
    ClearPatchLists();
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 6; j++) {
            reinterpret_cast<tBezierUvTables*>(&gPatchBaseMatrix)->Grid6[j][i] = t2Vector(j * 0.2f, i * 0.2f);
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            reinterpret_cast<tBezierUvTables*>(&gPatchBaseMatrix)->Grid8[j][i] =
                t2Vector(j * (1.0f / 7.0f), i * (1.0f / 7.0f));
        }
    }
}

void cPS2BezierMan::Purge()
{
    func_0038D660();
    if (m4x4VifCache) {
        delete[] m4x4VifCache;
    }
    if (m6x6VifCache) {
        delete[] m6x6VifCache;
    }
    if (m8x8VifCache) {
        delete[] m8x8VifCache;
    }
}

void cPS2BezierMan::Reset()
{
    mCache.Reset();
}

void cPS2BezierMan::ClearPatches()
{
    mNum4x4Patches = 0;
    mNum6x6Patches = 0;
    mNum8x8Patches = 0;
    mNumMixedPatches = 0;
}

// Puts the patch on the list for its lod level when all four lod bytes agree, else on the mixed list. A full
// list drops the patch.
void cPS2BezierMan::AddPatch(tPatchRecord* patch, const unsigned char* lod, const int* indices, bool flag,
                             tLightMats* lights)
{
    if (lod[0] == lod[2] && lod[1] == lod[3] && lod[0] == lod[1]) {
        switch (lod[0]) {
        case 4:
            if (mNum4x4Patches < kMax4x4Patches) {
                tPatchEntry* entry = &m4x4Patches[mNum4x4Patches++];
                entry->Flag = flag;
                entry->Patch = patch;
                entry->Type = 0;
                entry->mCache = patch->m_sCacheRecord[0];
            }
            break;
        case 6:
            if (mNum6x6Patches < kMax6x6Patches) {
                tPatchEntry* entry = &m6x6Patches[mNum6x6Patches++];
                entry->Flag = flag;
                entry->Type = 1;
                entry->Patch = patch;
                entry->mCache = patch->m_sCacheRecord[1];
            }
            break;
        case 8:
            if (mNum8x8Patches < kMax8x8Patches) {
                tPatchEntry* entry = &m8x8Patches[mNum8x8Patches++];
                entry->Flag = flag;
                entry->Type = 2;
                entry->Patch = patch;
                entry->mCache = patch->m_sCacheRecord[2];
            }
            break;
        }
    } else if (mNumMixedPatches < kMaxMixedPatches) {
        tMixedPatchEntry* entry = &mMixedPatches[mNumMixedPatches++];
        entry->Flag = flag;
        entry->Patch = patch;
        entry->Type = (lod[0] == 8 || lod[1] == 8 || lod[2] == 8 || lod[3] == 8) ? 2 : 0;
        entry->mCache = patch->m_sCacheRecord[2];
        for (int i = 0; i < 4; i++) {
            entry->Lod[i] = lod[i];
        }
    }
}

void cPS2BezierMan::AddPatch(tPatchRecord* patch, const unsigned char* lod, const int* indices, bool flag)
{
    if (!cRenderToggles::m_DisablePatches) {
        AddPatch(patch, lod, indices, flag, 0);
    }
}

// The fractional part of x (DrawPatches wraps its angles to [0, 2 pi) with it).
static inline float DrawPatches_frac(float x) { return x - static_cast<int>(x); }

// The byte hash of a key that the defer manager's tables use.
static inline unsigned char DrawPatches_hash(int key)
{
    return ((key << 5) + key) ^ ((((key >> 8) << 5) + key) >> 8) ^ ((((key >> 16) << 5) + key) >> 16) ^
           ((((key >> 24) << 5) + key) >> 24);
}

static inline unsigned char DrawPatches_texHash(const cDrawStateList* list, cTexKey key)
{
    int texHash = static_cast<short>(key.Value) | (((static_cast<int>(key.Value) >> 16) + 2) << 16);
    return DrawPatches_hash(ps2_ptr_cast<int>(list) ^ texHash);
}

// Finds the defer entry for the draw state list and textures, or adds it.
static inline tDeferEntry* DrawPatches_find(cPS2DeferManager* deferMan, const cDrawStateList* list,
                                                   cTexKey key, unsigned char hash, int unknown)
{
    tDeferEntry* entry = deferMan->Find(list, key, hash, unknown);
    if (entry != 0) {
        return entry;
    }
    tDeferEntry* newEntry = &deferMan->mStates[deferMan->mUsedStates++];
    newEntry->DrawStateList = list;
    newEntry->TexKey = key;
    newEntry->ViewState = unknown;
    newEntry->ChainHead = 0;
    newEntry->Unknown14 = 0;
    newEntry->mImmState = 0;
    entry = newEntry;
    int sortKey = getSortKey(list, key);
    entry->Next = deferMan->Buckets[hash];
    deferMan->Buckets[hash] = entry;
    deferMan->SortSlots[deferMan->NumSortSlots].Key = sortKey;
    deferMan->SortSlots[deferMan->NumSortSlots++].Head = entry;
    return entry;
}

// 99.94% (same behaviour): two spill slots and the two matrix addresses of `b * a` (v0/v1) differ. See
// docs/problematic_functions.md. Each cache loop has its own counter (one function-scope `i` swapped s1/s2 in the
// mixed-patch loop).
void cPS2BezierMan::DrawPatches()
{
    cPS2GraphicsMan* graphics = static_cast<cPS2GraphicsMan*>(GrMan);
    uint64_t*& packet = graphics->VifPtr;
    mNumQueuedPatches = 0;
    graphics->SetTextureClamp(0);
    graphics->m_pCurrentDrawState->Unknown0[0] |= 0x30;
    cPS2DeferManager* deferMan = graphics->mpDeferMan;
    if (graphics->NetMatrixValid == 0) {
        graphics->ComputeNetMatrix();
    }
    int unknown = deferMan->mCurViewState;
    t4Matrix view = graphics->GetView();
    int viewIndex = graphics->mViewIndex;
    t4Matrix camera = view;
    camera.transposeInverse();
    t4Vector position = camera.getOffset();

    float angleA = position.y * kBezierDepthBias;
    float angleB = position.x * kBezierDepthBias;
    angleA = DrawPatches_frac(angleA * 0.15915494f) * 6.2831855f;
    angleB = DrawPatches_frac(angleB * 0.15915494f) * 6.2831855f;
    float sinA, cosA, sinB, cosB;
    EA::Math::fSinCos(angleA, sinA, cosA);
    EA::Math::fSinCos(angleB, sinB, cosB);
    {
        t4Matrix a(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, sinA, -cosA, 0.0f, 0.0f, cosA, sinA, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
        t4Matrix b(sinB, 0.0f, cosB, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -cosB, 0.0f, sinB, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
        t4Matrix rotation = b * a;
        mSpecularMatrix = rotation * gPatchBaseMatrix;
    }

    float spinX = position.y * cDetailSystem::m_SpinScale;
    float spinY = position.x * cDetailSystem::m_SpinScale;
    float spinZ = position.z * cDetailSystem::m_SpinScale;
    spinX = DrawPatches_frac(spinX * 0.15915494f) * 6.2831855f;
    spinY = DrawPatches_frac(spinY * 0.15915494f) * 6.2831855f;
    spinZ = DrawPatches_frac(spinZ * 0.15915494f) * 6.2831855f;
    float sinX, cosX, sinY, cosY, sinZ, cosZ;
    EA::Math::fSinCos(spinX, sinX, cosX);
    EA::Math::fSinCos(spinY, sinY, cosY);
    EA::Math::fSinCos(spinZ, sinZ, cosZ);
    mSparkleRotation.setIdentity();
    mSparkleRotation.rotate(t4Vector::XAxis, spinX);
    mSparkleRotation.rotate(t4Vector::YAxis, spinY);
    mSparkleRotation.rotate(t4Vector::ZAxis, spinZ);
    // The sizes are read through the cDetailSystem reference accessors, which keeps the loads below the
    // mSparkleColour store.
    mSparkleColour = t4Vector(128.0f, 128.0f, 128.0f, 128.0f);
    mSparkleSize[0] = cDetailSystem::PS2SparkleSize();
    mSparkleSize[1] = cDetailSystem::PS2MinSparkleSize();
    mSparkleSize[2] = cDetailSystem::PS2MaxSparkleSize();

    graphics->PushDrawState();
    graphics->SetDrawLayer(2);
    graphics->SetAlphaSort(0, 0);
    graphics->SetPixelTest(1, 0, 0x14);
    graphics->SetBlendMode(1);
    graphics->m_pCurrentDrawState->Unknown0[1] = (graphics->m_pCurrentDrawState->Unknown0[1] & ~0xF80) | 0x400;
    mCache.markUsed(mNum4x4Patches, m4x4Patches, 0, viewIndex);
    mCache.markUsed(mNum6x6Patches, m6x6Patches, 1, viewIndex);
    mCache.markUsed(mNum8x8Patches, m8x8Patches, 2, viewIndex);
    mCache.markUsed(mNumMixedPatches, mMixedPatches, 2, viewIndex);
    if (viewIndex == 0 && SSXApp->Game->ViewMan->m_uiCurrentView == 0) { // ONLINE: once for all views
        mCache.Age();
    }
    graphics->m_pCurrentDrawState->Unknown0[0] = (graphics->m_pCurrentDrawState->Unknown0[0] & ~0x3C0) | 0x40;
    graphics->m_pCurrentDrawState->UnknownC &= 0xC0000000;
    graphics->m_pCurrentDrawState->Unknown8 =
        (graphics->m_pCurrentDrawState->Unknown8 & ~0x1F) | (deferMan->mActivePortIndex & 0x1F);
    sDrawState* state = graphics->m_pCurrentDrawState;
    const cDrawStateList* list = deferMan->Find(
        state, DrawPatches_hash(state->Unknown0[0] ^ state->Unknown0[1] ^ state->Unknown8 ^ state->UnknownC));

    for (int i = 0; i < mNum8x8Patches; i++) {
        tPatchEntry* entry = &m8x8Patches[i];
        tPatchRecord* patch = entry->Patch;
        if (entry->mCache < 0) {
            entry->mCache = mCache.CachePatch(patch, 2, viewIndex, (patch->m_iFlags & 0x600000) != 0);
            if (entry->mCache >= 0) {
                BuildVifCache(2, entry->mCache);
            }
        }
        QueuePatches(2, entry->mCache, entry, packet);
    }
    for (int i = 0; i < mNum6x6Patches; i++) {
        tPatchEntry* entry = &m6x6Patches[i];
        tPatchRecord* patch = entry->Patch;
        if (entry->mCache < 0) {
            entry->mCache = mCache.CachePatch(patch, 1, viewIndex, (patch->m_iFlags & 0x600000) != 0);
            if (entry->mCache >= 0) {
                BuildVifCache(1, entry->mCache);
            }
        }
        QueuePatches(1, entry->mCache, entry, packet);
    }
    for (int i = 0; i < mNum4x4Patches; i++) {
        tPatchEntry* entry = &m4x4Patches[i];
        tPatchRecord* patch = entry->Patch;
        if (entry->mCache < 0) {
            entry->mCache = mCache.CachePatch(patch, 0, viewIndex, false);
            if (entry->mCache >= 0) {
                BuildVifCache(0, entry->mCache);
            }
        }
        QueuePatches(0, entry->mCache, entry, packet);
    }
    graphics->m_pCurrentDrawState->Unknown0[0] = (graphics->m_pCurrentDrawState->Unknown0[0] & ~0x3C0) | 0x80;
    graphics->m_pCurrentDrawState->UnknownC &= 0xC0000000;
    for (int i = 0; i < mNumMixedPatches; i++) {
        tMixedPatchEntry* entry = &mMixedPatches[i];
        tPatchRecord* patch = entry->Patch;
        if (entry->mCache < 0) {
            entry->mCache = mCache.CachePatch(patch, 2, viewIndex, (patch->m_iFlags & 0x600000) != 0);
            if (entry->mCache >= 0) {
                BuildVifCache(2, entry->mCache);
            }
        }
        QueueMixedPatch(entry->mCache, entry, entry->Lod, packet);
    }

    // ONLINE: QueuePatches draws each patch natively (DrawPatchNative), so none are queued for VIF calls.

    graphics->PopDrawState();
    graphics->SetTexture(-1, 0);
    graphics->SetTexture(-1, 1);
    graphics->m_pCurrentDrawState->Unknown0[0] &= ~0x3C0;
    graphics->m_pCurrentDrawState->UnknownC &= 0xC0000000;
    QueueSparkles(packet);
}

// Draws a square grid of n x n points as n strips along its rows, then n strips along its columns, with
// texture coordinates from uvs and a flat grey colour.
void drawWireGrid(const t3Vector* points, const t2Vector* uvs, int n)
{
    cGraphicsMan* graphics = GrMan;
    tBxVertex verts[64];
    for (int row = 0; row < n; row++) {
        for (int i = 0; i < n; i++) {
            int index = row * n + i;
            t4Vector position(points[index], 1.0f);
            verts[i].p = position;
            verts[i].u = uvs[index].x;
            verts[i].v = uvs[index].y;
            verts[i].one = 1.0f;
            verts[i].b = 0x80;
            verts[i].g = 0x80;
            verts[i].r = 0x80;
            verts[i].a = 0x80;
        }
        graphics->RenderLineStrip(n, verts, 0);
    }
    for (int column = 0; column < n; column++) {
        for (int i = 0; i < n; i++) {
            int index = i * n + column;
            t4Vector position(points[index], 1.0f);
            verts[i].p = position;
            verts[i].u = uvs[index].x;
            verts[i].v = uvs[index].y;
            verts[i].one = 1.0f;
            verts[i].b = 0x80;
            verts[i].g = 0x80;
            verts[i].r = 0x80;
            verts[i].a = 0x80;
        }
        graphics->RenderLineStrip(n, verts, 0);
    }
}

// Writes cache entry index's VIF packet for a level: DMA references that unpack the entry's position, UV and
// lightmap UV grids (mCache.m4x4PosCache etc.) into VU memory, then a DMA return.
void cPS2BezierMan::BuildVifCache(int level, int index)
{
    // PORT: no VIF data; the native draw reads the cache's grids directly.
    (void)level;
    (void)index;
    return;
}

unsigned int cPS2BezierMan::GetProjTexMask(tPatchRecord* patch)
{
    return static_cast<cPS2GraphicsMan*>(GrMan)
        ->CheckProjectiveTexturesHits(t4Vector(patch->m_fvMin, 1.0f), t4Vector(patch->m_fvMax, 1.0f));
}

// Queues the DMA data from start to end with the current draw state on the defer manager (no source name; retail
// has it inlined in these passes).
static inline void queueDeferPacket(cPS2GraphicsMan* graphics, uint64_t* start, uint64_t* end, int flag)
{
    cPS2DeferManager* deferMan = graphics->mpDeferMan;
    sDrawState* state = graphics->m_pCurrentDrawState;
    if (deferMan->mNumSubmitDMA < 0xA28) {
        int port = deferMan->mActivePortIndex & 0x1F;
        state->Unknown8 = (state->Unknown8 & ~0x1F) | port;
        int unknown = deferMan->mCurViewState;
        tDeferPacket* deferPacket = ps2_ptr_cast<tDeferPacket*>(
            reinterpret_cast<char*>(deferMan->Packets) + (deferMan->mNumSubmitDMA++ << 7));
        deferPacket->DrawState = *state;
        deferPacket->Start = start;
        deferPacket->End = end;
        deferPacket->ViewState = unknown;
        deferPacket->Flag = flag;
    }
}

void cPS2BezierMan::QueuePatches(int level, int index, const tPatchEntry* entry, uint64_t*& packet)
{
    (void)packet;
    DrawPatchNative(level, index, entry);
    return;
}

void cPS2BezierMan::QueueMixedPatch(int index, const tPatchEntry* entry, const unsigned char* lod,
                                  uint64_t*& packet)
{
    // PORT: drawn at level 2 throughout (the VU program stitched the edges to the neighbours' lods).
    (void)lod;
    (void)packet;
    DrawPatchNative(2, index, entry, lod);
    return;
}

// Queues a pass over the patch with its texture 2 (or the specular texture): a packet that unpacks the cache
// entry's normal grid (mCache.m4x4NrmCache etc.), loads mSpecularMatrix and calls the cached VIF data.
// 99.75%: the 0x20000000 tag and the mSpecularMatrix address swap registers (see docs/problematic_functions.md).
void cPS2BezierMan::DrawSpecularPass(const tBezierCacheEntry* cacheEntry, const tPatchRecord* patch, int level,
                                  const int* programs, const tPatchEntry* entry,
                                  uint64_t*& packet)
{
    cPS2GraphicsMan* graphics = static_cast<cPS2GraphicsMan*>(GrMan);
    graphics->PushDrawState();
    int index = cacheEntry->NrmBlock;
    t3Vector* normals;
    switch (level) {
    case 0:
        normals = mCache.m4x4NrmCache + index * 16;
        break;
    case 1:
        normals = mCache.m6x6NrmCache + index * 36;
        break;
    case 2:
        normals = mCache.m8x8NrmCache + index * 64;
        break;
    default:
        normals = 0;
        break;
    }
    graphics->SetTexture(-1, 0);
    int textureId = patch->m_sTextures[2];
    if (textureId < 0) {
        textureId = graphics->mSpecTexID;
    }
    graphics->SetTexture(textureId, 1);
    graphics->SetTextureClamp(3, 1);
    if (patch->m_iFlags & 0x400000) {
        graphics->SetBlendMode(17, 1);
    } else {
        graphics->SetBlendMode(2, 1);
    }
    int n = level * 2 + 4;
    int count = n * n;
    uint64_t* start = packet;
    uint64_t* p = ps2_ptr_cast<uint64_t*>((start));
    p[0] = 0x10000001;
    p[1] = 0;
    p[2] = 0x4040404020000000;
    p[3] = static_cast<uint64_t>(static_cast<unsigned int>(count << 16 | 0x78008040)) << 32;
    p[4] = ((count * 3) >> 2 | DMA_TAG_REF) | static_cast<uint64_t>(ps2_ptr_cast<unsigned int>(normals)) << 32;
    p[5] = 0;
    p[6] = 0x10000006;
    p[7] = 0;
    p[8] = 0x20000000;
    p[9] = (uint64_t)0x6C048080 << 32;
    *reinterpret_cast<t4Matrix*>(&p[10]) = mSpecularMatrix;
    int extra = entry->Flag;
    p[18] = 0;
    p[19] = (uint64_t)(programs[(extra + 8) * 2] | VIF_MSCAL) << 32;
    p += 20;
    uint64_t* end = ps2_ptr_cast<uint64_t*>((p));
    packet = end;
    queueDeferPacket(graphics, start, end, 1);
    packet += 2;
    graphics->PopDrawState();
}

// Adds one pass over the patch for each projective texture in mask: a packet that loads the texture's matrix and
// calls the cached VIF data, queued with the defer manager like cPS2GraphicsMan::AddDMAToWorld (the callers pass 2
// as type).
void cPS2BezierMan::DrawProjTexPasses(int type, const int* programs, const tPatchEntry* entry,
                                  int mask, uint64_t*& packet)
{
    cPS2GraphicsMan* graphics = static_cast<cPS2GraphicsMan*>(GrMan);
    int extra = entry->Flag;
    for (unsigned int i = 0; i < (unsigned int)graphics->mNumShdw; i++) {
        if ((mask >> i) & 1) {
            tShdwRend* info = &graphics->mShdwRend[i];
            uint64_t* start = packet;
            graphics->SetTexture(info->mShdwTexID, 1);
            uint64_t* p = ps2_ptr_cast<uint64_t*>((start));
            sDrawState* drawState = graphics->m_pCurrentDrawState;
            drawState->Unknown0[0] = (drawState->Unknown0[0] & ~0x30) | 0x30;
            p[0] = DMA_TAG_CNT | 6;
            p[1] = 0;
            p[2] = 0x20000000;
            p[3] = (uint64_t)0x6C048080 << 32;
            *reinterpret_cast<t4Matrix*>(&p[4]) = info->mShdwProjMat;
            p[12] = 0;
            p[13] = (uint64_t)(programs[(extra + 6) * 2] | VIF_MSCAL) << 32;
            p += 14;
            uint64_t* end = ps2_ptr_cast<uint64_t*>((p));
            packet = end;
            queueDeferPacket(graphics, start, end, 1);
            packet += 2;
        }
    }
}

void cPS2BezierMan::ClearPatchLists()
{
    ClearPatches();
}

void func_0038D660() {}

// Replaces *value with the next number of the VU0 random sequence, seeded by its old bits.
void vuRandom(float* value)
{
    *value = EA::Math::fVURandom(*value);
}

// The VU1 microprogram the sparkle packet starts (an address in VU1 micro memory).
extern char D_1460[];

// Copies n quadwords from source to p and moves p past them.
static inline void func_0038D690_copy(uint64_t*& p, const void* source, int n)
{
    tQuadWord* dest = reinterpret_cast<tQuadWord*>(p);
    tQuadWord* end = dest + n;
    const tQuadWord* src = static_cast<const tQuadWord*>(source);
    while (dest != end) {
        *dest++ = *src++;
    }
    p = reinterpret_cast<uint64_t*>(dest);
}

// PORT: whether retail would have an edge of the patch at the finest level (cTerrainPatchPass::addPatch). Only those
// patches sparkle, however far the Terrain detail setting takes the fine grids.
static bool isNearPatch(const tPatchRecord* patch, const t4Vector& eye, float nearLOD)
{
    const t3Vector* corners = reinterpret_cast<const t3Vector*>(patch->Unknown170);
    float dist[4];
    for (int i = 0; i < 4; i++) {
        const float x = eye.x - corners[i].x, y = eye.y - corners[i].y, z = eye.z - corners[i].z;
        dist[i] = x * x + y * y + z * z;
    }
    const float nearest = 2.0f * nearLOD * nearLOD;
    return dist[0] + dist[1] <= nearest || dist[2] + dist[3] <= nearest || dist[0] + dist[2] <= nearest ||
           dist[1] + dist[3] <= nearest;
}

void cPS2BezierMan::QueueSparkles(uint64_t*& packet)
{
    // PORT: retail's draw state and patch loop, with each patch's sparkles drawn natively (the VU1 program that made
    // them from the patch isn't in the decomp; portDrawPatchSparkles rebuilds it).
    (void)packet;
    if (cRenderToggles::m_DisableSparkles == 0) {
        cPS2GraphicsMan* graphics = static_cast<cPS2GraphicsMan*>(GrMan);
        graphics->PushDrawState();
        graphics->SetTexture(graphics->getEffectTexMap(graphics->m_SnowSparkleTextureId[eRSCamera0]), 0);
        graphics->SetBlendMode(0x15);
        graphics->SetDrawLayer(4);
        graphics->SetPixelTest(1, 3, 0x5C);
        graphics->SetDepthMask(1);
        if (graphics->NetMatrixValid == 0) {
            graphics->ComputeNetMatrix();
        }
        graphics->SetAlphaSort(2, 0);
        t4Matrix camera = graphics->GetView();
        camera.transposeInverse();
        const t4Vector eye = camera.getOffset();
        for (int i = 0; i < mNum8x8Patches + mNumMixedPatches; i++) {
            const tPatchEntry* entry = i < mNum8x8Patches ? &m8x8Patches[i]
                                                          : reinterpret_cast<const tPatchEntry*>(
                                                                &mMixedPatches[i - mNum8x8Patches]);
            if (i >= mNum8x8Patches && mMixedPatches[i - mNum8x8Patches].Type <= 0) {
                continue;
            }
            const tPatchRecord* patch = entry->Patch;
            if (!(patch->m_iFlags & 0x800000) || !isNearPatch(patch, eye, mNearLODcm)) {
                continue;
            }
            t3Vector diagonal = patch->m_fvMin - patch->m_fvMax;
            int count = (int)(diagonal * diagonal * (cDetailSystem::m_PS2SparkleCount * 3.3333333e-7f) *
                              graphics->m_SnowSparkleDensity[eRSCamera0]);
            if (entry->Type < 2) {
                count /= 2;
            }
            if (count > 0) {
                portDrawPatchSparkles(graphics, reinterpret_cast<const t4Vector*>(&patch->m_fBm0), count,
                                      mSparkleRotation, mSparkleColour, mSparkleSize);
            }
        }
        graphics->PopDrawState();
    }
    return;
}

// PORT: QueuePatches without packets: the patch's textures and clamp mode, then its cached grid as native strips.
void cPS2BezierMan::DrawPatchNative(int level, int index, const tPatchEntry* entry, const unsigned char* lod)
{
    if (index < 0 || level < 0 || level > 2) {
        return;
    }
    cPS2GraphicsMan* graphics = static_cast<cPS2GraphicsMan*>(GrMan);
    const tPatchRecord* patch = entry->Patch;
    graphics->SetTexture(patch->m_sTextures[0], 0);
    graphics->SetTexture(patch->m_sTextures[1], 1);
    switch (patch->m_iFlags & 0x180000) {
    case 0x80000:
        graphics->SetTextureClamp(2);
        break;
    case 0x100000:
        graphics->SetTextureClamp(1);
        break;
    case 0x180000:
        graphics->SetTextureClamp(3);
        break;
    default:
        graphics->SetTextureClamp(0);
        break;
    }
    int n = level * 2 + 4;
    int count = n * n;
    const t3Vector* pos = (&mCache.m4x4PosCache)[level] + index * count;
    // A mixed patch (its edges at different levels of detail) is drawn at the finest level; the VU program fitted
    // its coarser edges to the neighbours' grids, which portStitchPatchEdges does natively so no cracks open.
    const t2Vector* uv = (&mCache.m4x4UVCache)[level] + index * count;
    const t2Vector* lightUV = (&mCache.m4x4LMUVCache)[level] + index * count;
    // The reflection pass (DrawSpecularPass): the patch's texture 2, or the course's specular texture, added over
    // it at coordinates from its normals through mSpecularMatrix. Only patches cached with normals have one.
    const tBezierCacheEntry* cacheEntry = &mCache.mCacheRecord[level][index];
    const bool specular = (patch->m_iFlags & 0x600000) && cacheEntry->NrmBlock >= 0 && cRenderToggles::m_DisablePatchReflection == 0;
    const t3Vector* normals = specular ? (&mCache.m4x4NrmCache)[level] + cacheEntry->NrmBlock * count : 0;
    // ONLINE: from the graphics card, unless a rider's shadow has to go over it, which has to lie on the very same points.
    const bool mesh = graphics->m_pCurrentDrawState->m_textureState.m_texid[1] >= 0 &&
                      !portPatchInShadow(graphics, patch->m_fvMin, patch->m_fvMax);
    const bool ready = mesh && portPatchMeshReady(level, index, lod, normals != 0);
    t3Vector stitched[64];
    t2Vector stitchedUV[64];
    t2Vector stitchedLightUV[64];
    if (lod && count <= 64 && !ready) {
        for (int i = 0; i < count; i++) {
            stitched[i] = pos[i];
            stitchedUV[i] = uv[i];
            stitchedLightUV[i] = lightUV[i];
        }
        portStitchPatchEdges(stitched, stitchedUV, stitchedLightUV, n, lod);
        pos = stitched;
        uv = stitchedUV;
        lightUV = stitchedLightUV;
    }
    if (mesh) {
        if (!ready) portMakePatchMesh(level, index, lod, pos, uv, lightUV, normals, n);
        portDrawPatchMesh(graphics, level, index);
    } else {
        portDrawPatchGrid(graphics, pos, uv, lightUV, n);
    }
    if (specular) {
        int texture = patch->m_sTextures[2] >= 0 ? patch->m_sTextures[2] : graphics->mSpecTexID;
        portDrawPatchSpecular(graphics, pos, normals, n, mSpecularMatrix, texture,
                              (patch->m_iFlags & 0x400000) ? 17 : 2, mesh ? portPatchMeshId(level, index) : -1);
    }
    // The projected textures (rider shadows), as DrawProjTexPasses: one more pass each that reaches the patch (the
    // native pass tests that itself; retail's CheckProjectiveTexturesHits uses the shadow matrices).
    for (int i = 0; i < graphics->mNumShdw; i++) {
        portDrawPatchProjTex(graphics, pos, n, graphics->mShdwRend[i], patch->m_fvMin, patch->m_fvMax);
    }
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
float kBezierDepthBias = -0.0005f;

} // namespace ssx::online::ssx3::game
