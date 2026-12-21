// Copied from SSX 3 (the decomp's src/render/graphicsman.h).
#ifndef RENDER_GRAPHICSMAN_H
#define RENDER_GRAPHICSMAN_H

#include "common.h"
#include <string.h>
#include "vector.h"
#include "argb.h"
#include "render/garbageman.h"

namespace ssx::online::ssx3::game {

// The textures of a draw state (PSP name; the PS2 has two ids). Size 0x4.
struct sTextureState {
    sTextureState()
    {
        for (unsigned int i = 0; i < 2; i++) {
            m_texid[i] = -1;
        }
    }
    // PSP names: the default ids (none) that SetDefaults copies, set up by the graphics manager's constructor.
    static sTextureState s_defaultTextureState;
    static void initDefaults()
    {
        for (unsigned int i = 0; i < 2; i++) {
            s_defaultTextureState.m_texid[i] = -1;
        }
    }
    void SetDefaults() { *this = s_defaultTextureState; }

    /* 0x0 */ short m_texid[2];
};

// The graphics manager's draw layers (PSP values).
enum eGMDrawLayer {
    GM_DRAWLAYER_BACKGROUND = 0,
    GM_DRAWLAYER_SHADOW = 1,
    GM_DRAWLAYER_TRACK = 2,
    GM_DRAWLAYER_TRACK_BASE_SETUP = 3,
    GM_DRAWLAYER_TRACK_BASE_PATCHES = 4,
    GM_DRAWLAYER_TRACK_HIDETAIL_PATCHES = 5,
    GM_DRAWLAYER_TRACK_LODETAIL_PATCHES = 6,
    GM_DRAWLAYER_TRACK_MODELS = 7,
    GM_DRAWLAYER_TRAIL = 8,
    GM_DRAWLAYER_GAME = 9,
    GM_DRAWLAYER_VISIBILITY = 10,
    GM_DRAWLAYER_POSTGAME = 11,
    GM_DRAWLAYER_FX = 12,
    GM_DRAWLAYER_SCREENFX = 13,
    GM_DRAWLAYER_SCREENTINT = 14,
    GM_DRAWLAYER_OVERLAY0 = 15,
    GM_DRAWLAYER_OVERLAY1 = 16,
    GM_DRAWLAYER_OVERLAY2 = 17,
    GM_DRAWLAYER_OVERLAY3 = 18,
    GM_DRAWLAYER_OVERLAY4 = 19,
    GM_DRAWLAYER_OVERLAY5 = 20,
    GM_DRAWLAYER_OVERLAY6 = 21,
    GM_DRAWLAYER_OVERLAY7 = 22,
    GM_DRAWLAYER_OVERLAY8 = 23,
    GM_DRAWLAYER_OVERLAY9 = 24,
    GM_DRAWLAYER_OVERLAY10 = 25,
    GM_DRAWLAYER_OVERLAY11 = 26,
    GM_DRAWLAYER_OVERLAY12 = 27,
    GM_DRAWLAYER_OVERLAY13 = 28,
    GM_DRAWLAYER_OVERLAY14 = 29,
    GM_DRAWLAYER_OVERLAY15 = 30,
    GM_DRAWLAYER_OVERLAY16 = 31,
    GM_DRAWLAYER_OVERLAY17 = 32,
    GM_DRAWLAYER_OVERLAY18 = 33,
    GM_DRAWLAYER_OVERLAY19 = 34,
    GM_DRAWLAYER_OVERLAY20 = 35,
    GM_DRAWLAYER_OVERLAY21 = 36,
    GM_DRAWLAYER_OVERLAY22 = 37,
    GM_DRAWLAYER_MAX = 38,
};

// Texel formats (PSP names). Only the values the PS2 handles are listed: AddTexture maps them to the GS pixel
// storage modes (ARGB8888 to PSMCT32, ARGB1555 to PSMCT16, RGB888 to PSMCT24, INDEX8(S) to PSMT8 and
// INDEX4(S) to PSMT4).
enum eGMTexelFormat {
    GM_TEXEL_ARGB8888 = 0,
    GM_TEXEL_ARGB1555 = 2,
    GM_TEXEL_RGB888 = 8,
    GM_TEXEL_INDEX8 = 9,
    GM_TEXEL_INDEX8S = 10,
    GM_TEXEL_INDEX4 = 11,
    GM_TEXEL_INDEX4S = 12,
};

// Palette formats (PSP names); only the ones the PS2 code passes are listed.
enum eGMClutFormat {
    GM_CLUT_NONE = 0,
    GM_CLUT_ARGB8888 = 1,
};

class cIrradiance;
class cFont;
struct tARGB;
struct tSnowBoxData;
struct tBoardWakeVertex;

// The draw state field masks are per-context functions in the PSP build (DS_x_MASK(int context), e.g.
// DS_ABLEND_MASK(c) = 0x1F << (c * 5 + 2), the shift blendMode uses here). The alpha test reference is the second
// word's bits 12-19.
inline int DS_ATESTREF_MASK(int context) { return 0xFF << (context * 8 + 12); }

// One entry of the graphics manager's draw state stack. Size 0x14; of the packed GS settings only the draw
// layer is decoded.
struct sDrawState {
    sDrawState() { memset(this, 0, 0x10); }
    static sDrawState s_defaultDrawState;
    int getDrawLayer() const { return static_cast<unsigned int>(Unknown8 & 0x3E0) >> 5; }
    void setDrawLayer(int layer)
    {
        int mask = ~0x3E0;
        Unknown8 = (Unknown8 & mask) | ((layer << 5) & 0x3E0);
    }
    // Packed GS settings in the second word (PSP method names).
    int depthTestMode() const { return static_cast<unsigned int>(Unknown0[1] & 0x1800000) >> 23; }
    void depthTestMode(int mode)
    {
        int mask = ~0x1800000;
        Unknown0[1] = (Unknown0[1] & mask) | ((mode << 23) & 0x1800000);
    }
    void alphaTestMode(int mode)
    {
        int value = (mode << 20) & 0x300000;
        int mask = ~0x300000;
        Unknown0[1] = (Unknown0[1] & mask) | value;
    }
    // As the PSP writes it: both masks from DS_ATESTREF_MASK(0). The out-of-line mask call leaves a register
    // holding 0xFF000 that cse then shares with a later equal mask in the same block (RenderModel's alphaFix),
    // which is what lets loop.c hoist that mask in retail.
    void alphaTestRef(int ref)
    {
        Unknown0[1] = (Unknown0[1] & ~DS_ATESTREF_MASK(0)) | ((ref << 12) & DS_ATESTREF_MASK(0));
    }
    void depthMaskMode(int mode)
    {
        int value = (mode << 22) & 0x400000;
        int mask = ~0x400000;
        Unknown0[1] = (Unknown0[1] & mask) | value;
    }
    void blendMode(int mode)
    {
        int mask = ~0x7C;
        Unknown0[1] = (Unknown0[1] & mask) | ((mode << 2) & 0x7C);
    }
    void alphaSortMode(int mode)
    {
        int mask = ~0x3;
        Unknown0[1] = (Unknown0[1] & mask) | (mode & 0x3);
    }
    void alphaSortRef(unsigned int ref)
    {
        int mask = ~0x1FFFFC00;
        Unknown8 = (Unknown8 & mask) | ((ref << 10) & 0x1FFFFC00);
    }
    // The first word's bits 2-3.
    void textureClampMode(int mode) { Unknown0[0] = (Unknown0[0] & ~0xC) | ((mode << 2) & 0xC); }

    // Per-context settings (PSP names; the PS2 has two contexts): the blend mode in the second word's bits
    // 2-6 and 7-11, the fixed alpha in the first word's bits 12-19 and 20-27, the clamp mode in its bits 2-3
    // and 4-5.
    void blendMode(int mode, unsigned int context)
    {
        int shift = context * 5 + 2;
        Unknown0[1] = (Unknown0[1] & ~(0x1F << shift)) | ((mode << shift) & (0x1F << shift));
    }
    void alphaFix(int alpha, unsigned int context)
    {
        int shift = context * 8 + 12;
        Unknown0[0] = (Unknown0[0] & ~(0xFF << shift)) | ((alpha << shift) & (0xFF << shift));
    }
    void clampMode(int mode, unsigned int context)
    {
        int shift = context * 2 + 2;
        Unknown0[0] = (Unknown0[0] & ~(3 << shift)) | ((mode << shift) & (3 << shift));
    }
    sTextureState& textureState() { return m_textureState; } // PSP name
    void viewport(int index) { Unknown8 = (Unknown8 & ~0x1F) | (index & 0x1F); } // PSP name
    // Fields that the defaults clear but nothing decompiled reads yet (descriptive names).
    void clearUnknown0Bits0() { Unknown0[0] &= ~0x3; }
    void clearUnknown0Bits6() { Unknown0[0] &= ~0x3C0; }
    void clearUnknown0Bits10() { Unknown0[0] &= ~0xC00; }
    void clearUnknownC() { UnknownC &= 0xC0000000; }

    // PSP names: the defaults every draw state starts from, set up by the graphics manager's constructor.
    static void initDefaults()
    {
        memset(&s_defaultDrawState, 0, 0x10);
        s_defaultDrawState.depthTestMode(1);
        s_defaultDrawState.depthMaskMode(0);
        s_defaultDrawState.alphaTestMode(3);
        s_defaultDrawState.alphaTestRef(0);
        s_defaultDrawState.alphaSortMode(0);
        s_defaultDrawState.setDrawLayer(4); // the game layer (9 in the PSP's eGMDrawLayer)
        s_defaultDrawState.viewport(0);
        s_defaultDrawState.clearUnknown0Bits0();
        s_defaultDrawState.clearUnknown0Bits10();
        s_defaultDrawState.clearUnknown0Bits6();
        s_defaultDrawState.clearUnknownC();
        for (unsigned int i = 0; i < 2; i++) {
            s_defaultDrawState.blendMode(5, i);
            s_defaultDrawState.alphaFix(0, i);
        }
        for (unsigned int i = 0; i < 2; i++) {
            s_defaultDrawState.clampMode(0, i);
        }
        s_defaultDrawState.textureState().SetDefaults();
    }
    void SetDefaults() { *this = s_defaultDrawState; }

    /* 0x0 */ int Unknown0[2];
    /* 0x8 */ int Unknown8; // bits 0-4: the scissor index (cPS2GraphicsMan::AddDMAToWorld); bits 5-9: the draw layer
    /* 0xC */ unsigned int UnknownC;
    /* 0x10 */ sTextureState m_textureState;
};

class cDynamicColourEmitter;
struct tParticleEmitter;
class cDynamicEmitter;
class cGridMesh;
struct tRect;
struct tScreenGrabHandle;

// The graphics manager. Same layout as the PSP build up to m_ScreenTintOffsetB; the PS2 build has no
// m_SmallTextureId[8], so mFarPlane, mNumViews and mViewIndex are 0x20 lower. Only the members used by
// decompiled code are declared.
// How the picture is fitted to the TV (PSP names).
enum GMDisplayFormat {
    GM_FULLSCREEN = 0,
    GM_WIDESCREEN = 1,
    GM_ANIMORPHIC = 2,
};

struct SHAPE;

// How a texture added to the graphics manager is held (PSP names).
enum eGMTexLockType {
    GM_TEXTYPE_DYNAMIC = 0,
    GM_TEXTYPE_LOCKED = 1,
    GM_TEXTYPE_LOCKED8H = 2,
    GM_TEXTYPE_WINDOW = 3,
    GM_TEXTYPE_VRAM = 4,
};

struct tTVDisplayFormat { // size 0x14
    /* 0x00 */ GMDisplayFormat mDisplayFormat;
    /* 0x04 */ float mfTVYOffset;
    /* 0x08 */ float mfTVYScale;
    /* 0x0C */ float mfXAspectAdjust;
    /* 0x10 */ float mfYAspectAdjust;
};

struct tInstanceRecord;
struct tMdfBlendedMatrix;
struct tMaterialBlockRecord;

enum eGMFilterMode {
    GM_FILTER_NONE = 0,
    GM_FILTER_LINEAR = 1,
    GM_FILTER_NUMSTATES = 2,
};

struct tMdfModelHeader;
struct tColourUVVertex;
struct BoardTrailInfoT;
struct tGlobalBuffer;
struct tResourceID;

// x to the integer power n (PSP name; out of line there).
inline float ipowf(float x, int n)
{
    if (x == 0.0f) {
        return 0.0f;
    }
    if (n < 0) {
        x = 1.0f / x;
        n = -n;
    }
    float result = 1.0f;
    while (n != 0) {
        if (n & 1) {
            result *= x;
        }
        n >>= 1;
        x *= x;
    }
    return result;
}

// One texture a front-end rider holds (PSP name and layout). Size 0xC.
struct tTextureRef {
    /* 0x0 */ int TextureID; // below 0: none
    /* 0x4 */ char Name[8];
};

class cGraphicsMan {
public:
    // Makes the matrix's weights those of a near-equal matrix in the history, or adds it.
    void AddBlendedMatrix(tMdfBlendedMatrix& matrix);
    void UploadTextures();
    void PurgeTextures();
    void SetNumViews(int numViews);
    int GetNumViews() const;
    void SetViewIndex(int viewIndex);
    int GetViewIndex() const;

    void setSpecularTextureId(int value, eRenderStateQueryId id);
    int getSpecularTextureId(eRenderStateQueryId id) const;
    void setPatchSpecularTextureId(int value, eRenderStateQueryId id);
    int getPatchSpecularTextureId(eRenderStateQueryId id) const;
    void setSnowSparkleTextureId(int value, eRenderStateQueryId id);
    int getSnowSparkleTextureId(eRenderStateQueryId id) const;
    void setRimTextureId(int value, eRenderStateQueryId id);
    int getRimTextureId(eRenderStateQueryId id) const;
    void setisInNIS(int value, eRenderStateQueryId id);
    int getisInNIS(eRenderStateQueryId id) const;
    void setSnowSparkleDensity(float value, eRenderStateQueryId id);
    float getSnowSparkleDensity(eRenderStateQueryId id) const;
    void setDrawDistance(float value, eRenderStateQueryId id);
    float getDrawDistance(eRenderStateQueryId id) const;
    void setFogDensity(float value, eRenderStateQueryId id);
    float getFogDensity(eRenderStateQueryId id) const;
    void setFogColourR(float value, eRenderStateQueryId id);
    float getFogColourR(eRenderStateQueryId id) const;
    void setFogColourG(float value, eRenderStateQueryId id);
    float getFogColourG(eRenderStateQueryId id) const;
    void setFogColourB(float value, eRenderStateQueryId id);
    float getFogColourB(eRenderStateQueryId id) const;
    void setFogNear(float value, eRenderStateQueryId id);
    float getFogNear(eRenderStateQueryId id) const;
    void setFogFar(float value, eRenderStateQueryId id);
    float getFogFar(eRenderStateQueryId id) const;
    void setScreenTintScaleR(float value, eRenderStateQueryId id);
    float getScreenTintScaleR(eRenderStateQueryId id) const;
    void setScreenTintScaleG(float value, eRenderStateQueryId id);
    float getScreenTintScaleG(eRenderStateQueryId id) const;
    void setScreenTintScaleB(float value, eRenderStateQueryId id);
    float getScreenTintScaleB(eRenderStateQueryId id) const;
    void setScreenTintOffsetR(float value, eRenderStateQueryId id);
    float getScreenTintOffsetR(eRenderStateQueryId id) const;
    void setScreenTintOffsetG(float value, eRenderStateQueryId id);
    float getScreenTintOffsetG(eRenderStateQueryId id) const;
    void setScreenTintOffsetB(float value, eRenderStateQueryId id);
    float getScreenTintOffsetB(eRenderStateQueryId id) const;
    void InitTextureFiles(int numFiles, const char** files);
    void ResetBlendedMatrixHistory();
    // Unnamed (see docs/unnamed_symbols.md): copies count texture references into mTexRefs.
    void SetTextureRefs(int count, const tTextureRef* refs);
    // PSP name: the texture id of a 4 character name from the texture refs, loading it from the shape files when new.
    int GetTextureID(char* name);
    void PushDrawState()
    {
        m_pCurrentDrawState[1] = m_pCurrentDrawState[0];
        m_pCurrentDrawState++;
    }
    void PopDrawState() { m_pCurrentDrawState--; }
    // Descriptive name: true when the current draw state differs from the one last sent to the GS.
    bool DrawStateChanged()
    {
        for (int i = 0; i < 4; i++) {
            if (reinterpret_cast<int*>(CurrentDrawState())[i] != reinterpret_cast<const int*>(ActiveDrawState())[i]) {
                return true;
            }
        }
        for (unsigned int i = 0; i < 2; i++) {
            if (CurrentDrawState()->m_textureState.m_texid[i] != ActiveDrawState()->m_textureState.m_texid[i]) {
                return true;
            }
        }
        return false;
    }
    sDrawState* CurrentDrawState() { return m_pCurrentDrawState; }
    const sDrawState* CurrentDrawState() const { return m_pCurrentDrawState; } // PSP name
    void SetDrawLayer(int layer) { CurrentDrawState()->setDrawLayer(layer); }
    void SetPixelTest(int depthTest, int alphaTest, unsigned int alphaRef)
    {
        CurrentDrawState()->depthTestMode(depthTest);
        CurrentDrawState()->alphaTestMode(alphaTest);
        CurrentDrawState()->alphaTestRef(alphaRef);
    }
    // PSP name; the PS2 packs five bits per context into the second word.
    void SetBlendMode(int mode) { CurrentDrawState()->blendMode(mode); }
    void SetBlendMode(int mode, unsigned int context)
    {
        unsigned int shift = context * 5 + 2;
        int* bits = &CurrentDrawState()->Unknown0[1];
        *bits = (*bits & ~(0x1F << shift)) | ((mode << shift) & (0x1F << shift));
    }
    void SetAlphaSort(int mode, unsigned int ref)
    {
        CurrentDrawState()->alphaSortMode(mode);
        CurrentDrawState()->alphaSortRef(ref);
    }
    void SetDepthMask(int mode) { CurrentDrawState()->depthMaskMode(mode); }
    // PSP name; the PS2 packs two bits per texture stage into the first word.
    void SetTextureClamp(int mode) { CurrentDrawState()->textureClampMode(mode); }
    void SetTextureClamp(int mode, unsigned int stage)
    {
        unsigned int shift = stage * 2 + 2;
        int* bits = &CurrentDrawState()->Unknown0[0];
        *bits = (*bits & ~(3 << shift)) | ((mode << shift) & (3 << shift));
    }
    void SetConstantColour(tARGB colour, int id) { m_constantColours[id] = colour; } // PSP name
    // Unnamed: the getter next to it; colour is not read.
    tARGB GetConstantColour(tARGB colour, int id) { return m_constantColours[id]; } // descriptive name
    int GetDrawLayer() const { return CurrentDrawState()->getDrawLayer(); } // PSP name
    // Descriptive names (no PSP or prototype counterpart): the draw state's other packed settings.
    void SetAlphaSortKey(unsigned int key)
    {
        CurrentDrawState()->UnknownC = (CurrentDrawState()->UnknownC & 0xC0000000) | (key & 0x3FFFFFFF);
    }
    int GetBlendMode() const { return static_cast<unsigned int>(CurrentDrawState()->Unknown0[1] & 0x7C) >> 2; }
    int GetAlphaSort() const { return CurrentDrawState()->Unknown0[1] & 0x3; }
    unsigned int GetAlphaSortKey() const
    {
        return static_cast<unsigned int>(CurrentDrawState()->Unknown8 & 0x1FFFFC00) >> 10;
    }
    int GetNumTexRefs() const { return mNumTexRefs; } // PSP name
    const tTextureRef* GetTexRef(int index) const { return &mTexRefs[index]; } // PSP name
    static cGraphicsMan* getGraphicsMan() { return TheGraphicsMan; } // PSP name
    void SetSpecID(int id) { mSpecTexID = id; } // PSP name
    void SetPatchSpecID(int id) { mPatchSpecTexID = id; } // PSP name
    void SetCharSpecID(int index, int id) { mCharSpecTexID[index] = id; } // PSP name
    // Descriptive names: the getters that go with the PSP setters above.
    int GetSpecID() { return mSpecTexID; }
    int GetPatchSpecID() { return mPatchSpecTexID; }
    int GetCharSpecID(int index) { return mCharSpecTexID[index]; }
    void SetTexture(int textureId, unsigned int stage) { short* texid = m_pCurrentDrawState->m_textureState.m_texid; texid[stage] = textureId; }
    void SetDrawState(const sDrawState& state) { *m_pCurrentDrawState = state; }
    void SetDefaultDrawState() { SetDrawState(sDrawState::s_defaultDrawState); }
    int getEffectTexMap(int effect) const { return m_EffectTexMap[effect]; }
    void setEffectTexMap(int effect, int textureId) { m_EffectTexMap[effect] = textureId; }

    // Retail vtable 0x00493950 (0x00493260 is cPS2GraphicsMan's). Only the slots decompiled code calls are named; the others hold their place.
    cGraphicsMan(); // PSP name
    virtual ~cGraphicsMan();
    virtual void Init() = 0;
    virtual void Purge() = 0;
    virtual bool SetDisplayMode(int mode) = 0; // slot 4 (PSP name, PSP order: Init, Purge, SetDisplayMode)
    // slots 5-7 (names from retail's cPS2GraphicsMan): the current display mode, a mode's name, the mode count
    virtual int GetDisplayMode() = 0;
    virtual const char* GetDisplayModeName(int mode) = 0;
    virtual int GetNumDisplayModes() = 0;
    virtual void SetDTV(bool dtv); // slot 8 (PSP name)
    virtual bool GetDTV() const; // slot 9 (PSP name and order)
    virtual unsigned int GetScreenWidth() = 0;  // slot 10 (PSP name)
    virtual unsigned int GetScreenHeight() = 0; // slot 11 (PSP name)
    virtual void SetScreenOffset(int x, int y); // slot 12 (retail vtable entry and PSP name)
    virtual int GetScreenXOffset();             // slot 13 (retail vtable entry and PSP name)
    virtual int GetScreenYOffset();             // slot 14 (retail vtable entry and PSP name)
    virtual void SetScreenClearColour(const tRGB& colour) = 0;
    virtual void SetAIUpdatesPerRender(int updates); // slot 16 (July 17 and PSP name; empty on the PS2)
    virtual bool IsRenderReady(); // slot 17
    virtual bool IsRenderIdle(); // slot 18: the video driver waits until it returns true
    // Sends a draw state to the GS whatever was sent last (PSP name).
    virtual void FlushRenderer(); // slot 19 (PSP name, from cGame::updateStreamLoading)
    virtual void DrawFrame() = 0; // slot 20 (PSP name)
    virtual void PushViewport() = 0; // slot 21 (PSP name)
    virtual void PopViewport() = 0;
    virtual void SetViewportWindow(float x, float y, float w, float h, bool flag) = 0; // slot 23 (PSP name and order)
    // slots 24 and 25 (PSP names, from the calls in cAvalanche::render)
    virtual void SetViewportWindow(const tRect& rect, bool flag) = 0;
    virtual void SetViewportPerspective(float fov, float nearPlane, float farPlane) = 0;
    virtual void SetViewportOrthographic(float left, float top, float right, float bottom, float nearZ,
                                         float farZ, bool unknown1, bool unknown2) = 0; // slot 26 (PSP name)
    virtual void SetViewportZBias(float bias, const t4Vector& pos) = 0; // slot 27 (PSP name and signature)
    virtual tRect GetViewportWindow() = 0; // slot 28 (PSP name, from cSplashManager::render)
    virtual float GetViewportFOV() = 0; // slot 29 (PSP name and order; returns the FOV cRider::updateLOD uses)
    // slot 30: writes the viewport's field of view and near and far planes (cLensFxMan::ProcessLens)
    virtual void GetViewportPerspective(float& fov, float& zNear, float& zFar) = 0;
    virtual void PushView() = 0; // slot 31 (PSP name)
    virtual void PopView() = 0;
    virtual void SetView(float fov, float nearPlane, float farPlane, const t4Vector& position) = 0;
    virtual void SetView(const t4Matrix& view) = 0; // slot 34 (PSP name)
    virtual const t4Matrix& GetView() = 0; // slot 35: the view matrix (cLensFxMan::ProcessLens)
    virtual void AppendView(const t4Matrix& view) = 0;
    virtual void IdentityView() = 0; // slot 37 (PSP name, from the PSP call in cTransitionMan::render)
    virtual void TranslateView(const t4Vector& translation) = 0;
    virtual void RotateView(float angle, const t4Vector& axis) = 0;
    virtual void SetTVDisplayFormat(GMDisplayFormat format) = 0; // slot 40 (PSP name): cVidEngine restores its saved one
    virtual void SetTVDisplayFormat(const tTVDisplayFormat& format) = 0; // slot 41 (PSP name)
    virtual const tTVDisplayFormat& GetTVDisplayFormat() = 0; // slot 42 (PSP name)
    virtual t4Matrix GetNetMatrix() = 0; // slot 43 (PSP name)
    // Slots 44-61 follow the PSP cGraphicsMan declaration order (anchored by AddTexture, RemoveTexture and the
    // screen grab slots); the PS2 overrides' code agrees with each name.
    virtual void InitTextures(int memType) = 0;      // slot 44 (PSP name)
    virtual void SetTextureMemType(int memType) = 0; // slot 45 (PSP name)
    virtual int AddTexture(const SHAPE* shape, const char* name, eGMTexLockType lockType, bool flag, int index) = 0; // slot 46 (PSP name)
    // slot 47 (PSP name and signature): makes a texture from raw pixels and a palette. The formats are
    // eGMTexelFormat and eGMClutFormat values.
    virtual int AddTexture(const char* data, const char* name, unsigned int width, unsigned int height,
                           unsigned int unknown, int texelFormat, int clutFormat, const char* clut,
                           eGMTexLockType lockType, bool flag, int index) = 0;
    // slot 48 (PSP name, by its order and arguments): replaces a texture with a shape
    virtual void SetNewTextureData(int textureId, const SHAPE* shape, bool copy) = 0;
    // slot 49 (PSP name): replaces a texture's pixels. The formats are eGMTexelFormat and eGMClutFormat values.
    virtual void SetNewTextureData(int textureId, const char* data, unsigned int width, unsigned int height,
                                   unsigned int depth, int texelFormat, int clutFormat, const char* clut, bool copy) = 0;
    virtual void RemoveTexture(int textureId) = 0;
    virtual bool IsValidTexture(int textureId) = 0;                               // slot 51 (PSP name)
    virtual int AddLockedFrameTexture(int width, int height, int texelFormat) = 0; // slot 52 (PSP name)
    virtual bool LockFrameToTexture(int textureId, bool flag) = 0; // slot 53 (PSP name and order)
    virtual bool RestoreFrameLock() = 0; // slot 54 (PSP name and order)
    virtual void ShadowClearLockTexture(int textureId, const tARGB& colour) = 0; // slot 55 (PSP name and order)
    virtual unsigned int GetTextureWidth(int textureId) = 0;  // slot 56 (PSP name)
    virtual unsigned int GetTextureHeight(int textureId) = 0; // slot 57 (PSP name)
    virtual tARGB GetTexel(unsigned int texture, float u, float v, eGMFilterMode filter); // slot 58 (vtable 0x00493950)
    virtual void CreateScreenGrabTexture(tScreenGrabHandle& handle, unsigned int width,
                                         unsigned int height); // slot 59 (PSP name)
    virtual void RemoveScreenGrabTexture(tScreenGrabHandle& handle) {} // slot 60 (PSP name)
    // slot 61 (PSP name, from the PSP call in cTransitionMan::render)
    virtual void TakeScreenGrab(const tScreenGrabHandle& handle) {}
    virtual void SetActiveDrawState(const sDrawState& state) {} // slot 62 (PSP name)
    virtual void ForceActiveDrawState(const sDrawState& state); // slot 63: sends a draw state to the GS
    // slot 64 (PSP name): the draw state last sent to the GS
    virtual const sDrawState* ActiveDrawState() const { return &m_activeDrawState; }
    virtual void SetActiveTexture(int textureId, unsigned int stage) {} // slot 65 (PSP name and order)
    virtual void ClearProjTextures() {} // slot 66 (July 17 prototype name)
    // slot 67 (PSP name): adds one projected texture's position, two matrices and values.
    virtual void AddProjectiveTexture(const t4Vector& position, const t4Matrix& matrix1, const t4Matrix& matrix2,
                                      float value, int textureId) {}
    virtual void SetLightMats(const struct tLightMats& mats) = 0; // slot 68 (name from cPS2GraphicsMan)
    // slot 69: PSP name, placed by its use (cFERider::render passes a lighting set).
    virtual void SetIrradiance(const cIrradiance& irradiance, int unknown) = 0;
    virtual cIrradiance& GetIrradiance() = 0;
    // slot 71 (name from cPS2GraphicsMan): draws a list of the menu system's vertices as a strip.
    virtual void DrawMenuStrip(int numVertices, const struct tBxVertex* vertices, int unknown) = 0;
    // slot 72 (PSP name and signature): the PSP cUIVector::render2D calls cGraphicsMan::RenderIndexedTriList(int, int,
    // const unsigned char*, const t3Vector*, const t2Vector*, const tARGB*, const t3Vector&) where the PS2 one calls
    // this slot with the same seven arguments.
    virtual void RenderIndexedTriList(int numTriangles, int numVertices, const unsigned char* triangles,
                                      const t3Vector* positions, const t2Vector* uvs, const tARGB* colours,
                                      const t3Vector& offset);
    // slot 73: PSP name (the PSP tActiveAvalanche::render calls cPSPGraphicsMan::RenderLineStrip(int, const tBxVertex*,
    // bool) where the PS2 calls this slot; the PSP method order RenderTriStrip, RenderEyeTriStrip, RenderLineStrip x2,
    // RenderSpline fits slots 71-75). The PSP takes a const tBxVertex* and a bool; tBxVertex has the
    // tBxVertex layout.
    virtual void RenderLineStrip(int numVertices, const struct tBxVertex* vertices, int unknown) = 0;
    virtual void RenderLineStrip(int numVertices, char* vertices, float width) {} // slot 74 (PSP name and signature)
    // slot 75 (PSP name and slot): draws the cubic with the matrix as a strip of up to 20 points of the colour
    // (retail has no overrun check). cPS2GraphicsMan overrides it.
    virtual void RenderSpline(const t4Matrix& matrix, const tARGB& colour, int count);
    virtual cGridMesh* CreateGridMesh(int width, int height, int flags) = 0; // slot 76 (PSP name and signature)
    virtual void DeleteGridMesh(cGridMesh* mesh);
    // slot 78 (PSP name, from the PSP's slot order DeleteGridMesh, DrawSprite, DrawRotatedSprite): the PS2 call
    // in cBoardSparkFX::render draws one sprite at a position, with a size, a UV range and a colour.
    virtual void DrawSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0, const t2Vector& uv1,
                            const tARGB& colour) = 0;
    // slot 79: draws a rotated textured quad, count times (PSP signature)
    virtual void DrawRotatedSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0,
                                   const t2Vector& uv1, const tARGB& colour, float rotation, int count) = 0;
    // slot 80 (PSP name): draws str with font at a screen position
    virtual void DrawString3D(cFont& font, float x, float y, const char* str, float scaleX, float scaleY,
                              float uScale, float vScale, const tARGB& colour, float z) = 0;
    // slot 81: the same for a UTF-16 string (cFont::text's overload calls it)
    virtual void DrawString3D(cFont& font, float x, float y, const unsigned short* str, float scaleX, float scaleY,
                              float uScale, float vScale, const tARGB& colour, float z) = 0;
    // slot 82 (PSP name, from the PSP call in cStaticEmitter::render)
    virtual void RenderParticleEmitter(const tParticleEmitter& emitter) = 0;
    // slot 83: the same for a cDynamicEmitter (PSP name and call)
    virtual void RenderDynamicParticleEmitter(const cDynamicEmitter* emitter) = 0;
    // slot 84 (PSP name, cPSPGraphicsMan): from the PSP call in cDynamicColourEmitter::render
    virtual void RenderDynamicParticleEmitter(const cDynamicColourEmitter* emitter) = 0;
    // slots 85 and 86 (PSP names, cPSPGraphicsMan; PSP method order): cSnowBox::render's two box types
    virtual void RenderSnowBoxFlakes(const tSnowBoxData& data) = 0;
    virtual void RenderSnowBoxFluffs(const tSnowBoxData& data) = 0;
    virtual void DrawSphere(const t4Vector& center, float radius, const tARGB& colour, int detail) = 0; // PSP name and signature (the PS2 symbol DrawSphere__15cPS2GraphicsManRC8t4VectorfRC5tARGBi)
    // slots 88 and 89 (PSP names and signatures; empty in the base class on the PS2)
    virtual void RenderBoardTrail(const t3Vector& offset, tColourUVVertex* verts, unsigned short* strip1, int count1,
                                  unsigned short* strip2, int count2, unsigned short* strip3, int count3) {}
    virtual void RenderMultipleBoardTrails(BoardTrailInfoT* trails, int count) {}
    // slot 90: draws the board wake strips (the PSP's RenderBoardWake is slot 88 there; cBoardWakeFX::render
    // calls this one, which takes no offset vector).
    virtual void RenderBoardWake(tBoardWakeVertex** verts, int numSegs, int currentLine, int maxLines, int numLines,
                                 float taperStart, float taperStep) {}
    // slots 91 and 92 (PSP names and order, after RenderBoardWakeWithOffset): nonzero when a point is outside the
    // view, and a point's screen position (cSunHalo::Process).
    virtual int GetOutCode(const t4Vector& pos) = 0;
    virtual t4Vector GetScreenCoord(const t4Vector& pos) = 0;
    // slot 93 (PSP name): how a box under a transform is clipped; 1 means it is entirely outside the view.
    virtual int ClipBoundBox(const t4Vector& min, const t4Vector& max, const t4Matrix& transform) = 0;
    virtual void DeformMeshMatrix(t4Matrix& matrix);
    // slot 95 (PSP name and signature): draws an instance's model.
    virtual void RenderModel(const tInstanceRecord* instance, const tMaterialBlockRecord* materials,
                             const t4Matrix& transform, float alpha, const t4Matrix* animMats,
                             const t4Matrix* animMats2, int flags) = 0;
    // slot 96 (PSP name and signature): draws an instance's model with no material block.
    virtual void RenderModel(const tInstanceRecord* instance, const t4Matrix* animMats, const t4Matrix* textureMat,
                             int flags);
    // slot 97 (PSP name and signature): the corners, UVs and colours of one quad of an instance's mesh.
    virtual void GetMeshQuad(const tInstanceRecord* instance, int quad, t3Vector* verts, t2Vector* uvs,
                             tARGB* colours) = 0;
    virtual void SetShinyBoarder(bool shiny) {}
    // slot 99 (PSP name, called by cAnimModel::render; the PS2 passes no matrix list)
    virtual void DrawCharModel(const tMdfModelHeader* header, const char* data, float scale, bool flag, int unknown) = 0;
    // slot 100 (PSP name, next after DrawCharModel as on the PSP; cAnimModel::rendershadow).
    virtual void DrawCharShadowModel(const tMdfModelHeader* header, const char* data, const tARGB& shade) {}
    // slot 101 (PSP name and signature, next after DrawCharShadowModel as on the PSP; cRider::RenderShadow)
    virtual void SetShadowCharMatrices(const t4Matrix& uvProjMat, const t4Vector& uvScale, const t4Vector& uvTrans) = 0;
    virtual void SectionLoaded(unsigned int section) {} // cWorldView::update: a section has loaded
    // slots 103-108 (PSP names and signatures, in the PSP order between SectionLoaded and ResolveCharModel)
    virtual void InitGlobalBuffer(tGlobalBuffer* buffer, const tResourceID* id) {}
    virtual void PurgeGlobalBuffer(const tResourceID* id) {}
    virtual void InitGlobalRGBBuffer(tGlobalBuffer* buffer, const tResourceID* id) {}
    virtual void PurgeGlobalRGBBuffer(const tResourceID* id) {}
    virtual void PurgeMeshData() {}
    virtual void RemapModelMaterialId(tMdfModelHeader* header, char* from, char* to, int count) {}
    // slot 109 (PSP name and signature)
    virtual void ResolveCharModel(tMdfModelHeader* header, char* data, int* parts, int& numParts,
                                  tMdfBlendedMatrix* table, float* weights) {}
    virtual void InitCharModelPart(tMdfModelHeader* header, int part, tMdfBlendedMatrix* table,
                                   const t4Matrix* matrices) {} // slot 110 (July 17 and PSP name)
    // slot 111 (PSP name and signature, just before PurgeCharModel as on the PSP; cAnimModel::render)
    virtual void GenerateBlendedMatrices(const t4Matrix* matrices, int* unknown, const tMdfBlendedMatrix* table,
                                         int count, t4Matrix* out) {}
    virtual void PurgeCharModel(tMdfModelHeader* header) {} // slot 112 (PSP name: ~cAnimModel calls it here)
    virtual void PurgeCharModels() {} // slot 113 (PSP name and order)
    virtual int getCurrentFrameCount() { return 0; } // slot 114 (PSP name)
    virtual void UpdateFullScreenEffects(int view) {}
    virtual void RenderFullScreenEffects(int view) {}
    // slot 117: sets the function called with data as a frame is drawn; 0, 0 removes it (cLensFxMan)
    virtual void SetLensFXCallBack(void (*callback)(void* data), void* data) = 0;
    virtual void update() = 0;
    virtual void loadexecpurge() {}
    virtual void PlatformPurgeTextures() = 0; // slot 120 (PSP name, the last two cGraphicsMan virtuals)
    virtual void PlatformUploadTextures() = 0; // slot 121 (PSP name): what UploadTextures calls

    // Light falloff helpers (PSP names; inlined into cWorldLightMan::GetIntensity on the PS2).
    // Descriptive name (the companion of the PSP's getIntensityInv): the falloff at a distance.
    static float getIntensity(float distance, int decayRate)
    {
        switch (decayRate) {
        case 1:
            if (distance < 100.0f) {
                return 1.0f;
            }
            return 100.0f / distance;
        case 2:
            if (distance < 100.0f) {
                return 1.0f;
            }
            return 10000.0f / (distance * distance);
        case 3:
            if (distance < 100.0f) {
                return 1.0f;
            }
            return 1000000.0f / (distance * distance * distance);
        }
        return 1.0f;
    }
    static float getIntensityInv(float invDistance, int decayRate)
    {
        invDistance *= 100.0f;
        if (invDistance < 1.0f) {
            switch (decayRate) {
            case 1:
                return invDistance;
            case 2:
                return invDistance * invDistance;
            case 3:
                return invDistance * invDistance * invDistance;
            }
        }
        return 1.0f;
    }
    static float calcLightPowf(float x, int n)
    {
        switch (n) {
        case 0:
            return 1.0f;
        case 1:
            return x;
        case 2:
            return x * x;
        case 3:
            return x * x * x;
        case 4:
            return x * x * x * x;
        }
        return ipowf(x, n);
    }
    static float adjustDistanceIntensity(float maxDistance, float distance)
    {
        const float fadeEnd = 5000.0f;
        const float fadeStart = fadeEnd * 0.75f;
        if (maxDistance < fadeEnd) {
            return 1.0f;
        }
        if (distance <= fadeStart) {
            return 1.0f;
        }
        return 1.0f - (distance - fadeStart) * (1.0f / (fadeEnd - fadeStart));
    }

    // Creates the platform graphics manager.
    static cGraphicsMan* construct();
    static cGraphicsMan* TheGraphicsMan;
    void SkipNextPageFlip() { mSkipNextPageFlip = true; } // PSP name

    /* 0x000 */ t2Vector m_screenOffset;
    /* 0x008 */ int m_AIUpdatesPerRender;
    /* 0x00C */ int m_SpecularTextureId[kNumRenderStateQueryIds];
    /* 0x02C */ int m_PatchSpecularTextureId[kNumRenderStateQueryIds];
    /* 0x04C */ int m_SnowSparkleTextureId[kNumRenderStateQueryIds];
    /* 0x06C */ int m_RimTextureId[kNumRenderStateQueryIds];
    /* 0x08C */ int m_isInNIS[kNumRenderStateQueryIds];
    /* 0x0AC */ float m_SnowSparkleDensity[kNumRenderStateQueryIds];
    /* 0x0CC */ float m_DrawDistance[kNumRenderStateQueryIds];
    /* 0x0EC */ float m_FogDensity[kNumRenderStateQueryIds];
    /* 0x10C */ float m_FogColourR[kNumRenderStateQueryIds];
    /* 0x12C */ float m_FogColourG[kNumRenderStateQueryIds];
    /* 0x14C */ float m_FogColourB[kNumRenderStateQueryIds];
    /* 0x16C */ float m_FogNear[kNumRenderStateQueryIds];
    /* 0x18C */ float m_FogFar[kNumRenderStateQueryIds];
    /* 0x1AC */ float m_ScreenTintScaleR[kNumRenderStateQueryIds];
    /* 0x1CC */ float m_ScreenTintScaleG[kNumRenderStateQueryIds];
    /* 0x1EC */ float m_ScreenTintScaleB[kNumRenderStateQueryIds];
    /* 0x20C */ float m_ScreenTintOffsetR[kNumRenderStateQueryIds];
    /* 0x22C */ float m_ScreenTintOffsetG[kNumRenderStateQueryIds];
    /* 0x24C */ float m_ScreenTintOffsetB[kNumRenderStateQueryIds];
    /* 0x26C */ float mFarPlane;
    /* 0x270 */ int mNumViews;
    /* 0x274 */ int mViewIndex;
    /* 0x278 */ int mNumTextureFiles; // PSP names from here to m_drawStateStack (0x20 later there)
    /* 0x27C */ const char** mTextureFiles;
    /* 0x280 */ tTextureRef mTexRefs[256]; // copied in by SetTextureRefs
    /* 0xE80 */ int mNumTexRefs;
    /* 0xE84 */ sDrawState* m_pCurrentDrawState; // the top of the draw state stack
    /* 0xE88 */ sDrawState m_drawStateStack[4];
    /* 0xED8 */ sDrawState m_activeDrawState; // the draw state last sent to the GS
    /* 0xEEC */ sTextureState* m_pCurrentTextureState; // PSP names
    /* 0xEF0 */ sTextureState m_textureStateStack[4];
    /* 0xF00 */ sTextureState m_activeTextureState;
    /* 0xF04 */ tARGB m_constantColours[2]; // PSP names
    /* 0xF24 */ tARGB m_lastConstantColours[2];
    /* 0xF44 */ bool mSkipNextPageFlip; // PSP name (0xF50 there, also just before m_blendedMatrixHistory)
    // The blended matrices seen so far (PSP names), so that near-equal ones share their weights.
    /* 0xF48 */ tMdfBlendedMatrix* m_blendedMatrixHistory;
    /* 0xF4C */ int m_blendedMatrixHistorySize;
    /* 0xF50 */ int m_EffectTexMap[86]; // _EffectTexMap[86] in the PSP build
    /* 0x10A8 */ int mSpecTexID;          // PSP names; the PSP has them right after _EffectTexMap too
    /* 0x10AC */ int mPatchSpecTexID;
    /* 0x10B0 */ int mCharSpecTexID[10]; // PSP name; // cFXLoader copies m_EffectTexMap[71..80] here
    // vtable pointer at 0x10D8
};

// The graphics manager pointer that its constructor sets (see docs/unnamed_symbols.md).
extern cGraphicsMan* GrMan;

// Inline bodies; their out-of-line copies are in inline/graphicsman_393FA8.cpp.

inline void cGraphicsMan::SetDTV(bool dtv) {}

// The base graphics manager has no DTV mode (PSP name).
inline bool cGraphicsMan::GetDTV() const
{
    return false;
}

inline void cGraphicsMan::SetScreenOffset(int x, int y)
{
    m_screenOffset.x = x;
    m_screenOffset.y = y;
}

inline int cGraphicsMan::GetScreenXOffset()
{
    return (int)m_screenOffset.x;
}

inline int cGraphicsMan::GetScreenYOffset()
{
    return (int)m_screenOffset.y;
}

inline void cGraphicsMan::SetAIUpdatesPerRender(int updates) {}

inline bool cGraphicsMan::IsRenderReady()
{
    return true;
}

inline bool cGraphicsMan::IsRenderIdle()
{
    return true;
}

inline void cGraphicsMan::SetNumViews(int numViews)
{
    mNumViews = numViews;
}

inline int cGraphicsMan::GetNumViews() const
{
    return mNumViews;
}

inline void cGraphicsMan::SetViewIndex(int viewIndex)
{
    mViewIndex = viewIndex;
}

inline int cGraphicsMan::GetViewIndex() const
{
    return mViewIndex;
}

inline void cGraphicsMan::setSpecularTextureId(int value, eRenderStateQueryId id)
{
    m_SpecularTextureId[id] = value;
}

inline int cGraphicsMan::getSpecularTextureId(eRenderStateQueryId id) const
{
    return m_SpecularTextureId[id];
}

inline void cGraphicsMan::setPatchSpecularTextureId(int value, eRenderStateQueryId id)
{
    m_PatchSpecularTextureId[id] = value;
}

inline int cGraphicsMan::getPatchSpecularTextureId(eRenderStateQueryId id) const
{
    return m_PatchSpecularTextureId[id];
}

inline void cGraphicsMan::setSnowSparkleTextureId(int value, eRenderStateQueryId id)
{
    m_SnowSparkleTextureId[id] = value;
}

inline int cGraphicsMan::getSnowSparkleTextureId(eRenderStateQueryId id) const
{
    return m_SnowSparkleTextureId[id];
}

inline void cGraphicsMan::setRimTextureId(int value, eRenderStateQueryId id)
{
    m_RimTextureId[id] = value;
}

inline int cGraphicsMan::getRimTextureId(eRenderStateQueryId id) const
{
    return m_RimTextureId[id];
}

inline void cGraphicsMan::setisInNIS(int value, eRenderStateQueryId id)
{
    m_isInNIS[id] = value;
}

inline int cGraphicsMan::getisInNIS(eRenderStateQueryId id) const
{
    return m_isInNIS[id];
}

inline void cGraphicsMan::setSnowSparkleDensity(float value, eRenderStateQueryId id)
{
    m_SnowSparkleDensity[id] = value;
}

inline float cGraphicsMan::getSnowSparkleDensity(eRenderStateQueryId id) const
{
    return m_SnowSparkleDensity[id];
}

inline void cGraphicsMan::setDrawDistance(float value, eRenderStateQueryId id)
{
    m_DrawDistance[id] = value;
}

inline float cGraphicsMan::getDrawDistance(eRenderStateQueryId id) const
{
    return m_DrawDistance[id];
}

inline void cGraphicsMan::setFogDensity(float value, eRenderStateQueryId id)
{
    m_FogDensity[id] = value;
}

inline float cGraphicsMan::getFogDensity(eRenderStateQueryId id) const
{
    return m_FogDensity[id];
}

inline void cGraphicsMan::setFogColourR(float value, eRenderStateQueryId id)
{
    m_FogColourR[id] = value;
}

inline float cGraphicsMan::getFogColourR(eRenderStateQueryId id) const
{
    return m_FogColourR[id];
}

inline void cGraphicsMan::setFogColourG(float value, eRenderStateQueryId id)
{
    m_FogColourG[id] = value;
}

inline float cGraphicsMan::getFogColourG(eRenderStateQueryId id) const
{
    return m_FogColourG[id];
}

inline void cGraphicsMan::setFogColourB(float value, eRenderStateQueryId id)
{
    m_FogColourB[id] = value;
}

inline float cGraphicsMan::getFogColourB(eRenderStateQueryId id) const
{
    return m_FogColourB[id];
}

inline void cGraphicsMan::setFogNear(float value, eRenderStateQueryId id)
{
    m_FogNear[id] = value;
}

inline float cGraphicsMan::getFogNear(eRenderStateQueryId id) const
{
    return m_FogNear[id];
}

inline void cGraphicsMan::setFogFar(float value, eRenderStateQueryId id)
{
    m_FogFar[id] = value;
}

inline float cGraphicsMan::getFogFar(eRenderStateQueryId id) const
{
    return m_FogFar[id];
}

inline void cGraphicsMan::setScreenTintScaleR(float value, eRenderStateQueryId id)
{
    m_ScreenTintScaleR[id] = value;
}

inline float cGraphicsMan::getScreenTintScaleR(eRenderStateQueryId id) const
{
    return m_ScreenTintScaleR[id];
}

inline void cGraphicsMan::setScreenTintScaleG(float value, eRenderStateQueryId id)
{
    m_ScreenTintScaleG[id] = value;
}

inline float cGraphicsMan::getScreenTintScaleG(eRenderStateQueryId id) const
{
    return m_ScreenTintScaleG[id];
}

inline void cGraphicsMan::setScreenTintScaleB(float value, eRenderStateQueryId id)
{
    m_ScreenTintScaleB[id] = value;
}

inline float cGraphicsMan::getScreenTintScaleB(eRenderStateQueryId id) const
{
    return m_ScreenTintScaleB[id];
}

inline void cGraphicsMan::setScreenTintOffsetR(float value, eRenderStateQueryId id)
{
    m_ScreenTintOffsetR[id] = value;
}

inline float cGraphicsMan::getScreenTintOffsetR(eRenderStateQueryId id) const
{
    return m_ScreenTintOffsetR[id];
}

inline void cGraphicsMan::setScreenTintOffsetG(float value, eRenderStateQueryId id)
{
    m_ScreenTintOffsetG[id] = value;
}

inline float cGraphicsMan::getScreenTintOffsetG(eRenderStateQueryId id) const
{
    return m_ScreenTintOffsetG[id];
}

inline void cGraphicsMan::setScreenTintOffsetB(float value, eRenderStateQueryId id)
{
    m_ScreenTintOffsetB[id] = value;
}

inline float cGraphicsMan::getScreenTintOffsetB(eRenderStateQueryId id) const
{
    return m_ScreenTintOffsetB[id];
}

// Not implemented here: always returns opaque magenta.
inline tARGB cGraphicsMan::GetTexel(unsigned int texture, float u, float v, eGMFilterMode filter)
{
    return tARGB(1.0f, 1.0f, 0.0f, 1.0f);
}

} // namespace ssx::online::ssx3::game

#endif /* RENDER_GRAPHICSMAN_H */
