// Copied from SSX Universe's SSX 3 port (games/ssx3/port/game/graphics_man.cpp): changed only to run in SSX Online (// ONLINE:).
// cPS2GraphicsMan, natively: the game's graphics manager with its state kept as the PS2 build kept it, drawing
// through the port's GL back end (graphics_gl.cpp) instead of GS packets.
//
// Replaces render/ps2graphicsman.cpp (left out of the build: it drives the GS, VIF1/GIF DMA, VU1 microprograms and
// the EE's interrupt controller). What stays as the PS2 had it, from the decompiled source:
// - the viewport stack, the projection and screen matrices (SetViewportPerspective/Orthographic, ComputeNetMatrix,
//   GetOutCode, GetScreenCoord, ...), so every caller gets the same numbers back;
// - the display modes and their queries (512x448 frame buffer, 24-bit display, 24-bit z), the TV display format,
//   DTV, brightness, filter and RGB scale, the frame counter;
// - texture ids and records: the PS2 texture manager (cPS2TexMan, render/bxps2tex.cpp) still hands out the ids and
//   keeps each texture's data and GS format; the GL side decodes them from there (graphics_texdecode.cpp);
// - the defer manager's scissor table and view states (cPS2DeferManager::SetScissor, SelectViewState), which the
//   draw state's scissor index and the draw order refer to.
// What changes:
// - nothing writes VIF/GIF packets. Each primitive's vertices are computed the way the PS2 code computed them (the
//   GS-direct ones through the same screen matrix ScreenMatrix/6B30; the VU1 ones, menu strips and lines, through
//   the clip matrix CurrentNetMatrix and the screen scale and offset ScreenScale/58F0 the VU1 programs were given) and
//   queued with the current draw state (graphics_gl.cpp's add_draw) where AddDMAToWorld queued the packet.
// - DrawFrame draws the queue at once on the calling (game) thread and flips; there is no render thread, no
//   interrupt handler and no semaphore. IsFrameReady and IsFlipIdle are always true.
// - the defer manager's packet queue is kept full (mNumSubmitDMA = 0xA28), so a still-compiled PS2 unit that
//   queues a packet through AddDMAToWorld (render/ps2bezierman, visualfx/fog) queues nothing. Those units still
//   write their packets through the EE's uncached alias (address | 0x30000000) first, which does not exist natively:
//   they must not run until they are replaced (see the port's notes).
// 3D drawing (models, characters, particles, snow, trails, wakes, projected textures, full-screen passes) is in
// graphics_3d.cpp.
#include "port/sys_alloc.h"
#include "common.h"
#include "render/ps2graphicsman.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unordered_map>
#include <vector>
#include "bx/bxvertex.h"
#include "outside.h"
#include "eamath.h"
#include "render/bxps2tex.h"
#include "render/font.h"
#include "render/heightfog.h"
#include "render/ps2defermanager.h"
#include "shape.h"
#include "vu0micro.h"
#include "port/log.h"
#include "port/graphics_native.h"
#include "port/graphics_man_internal.h"

namespace ssx::online::ssx3::game {

using port::gfx::Vertex;

// The PS2 display modes (EnumerateDisplayModes names them at startup). Retail data from render/ps2graphicsman.
tDisplayMode gDisplayModes[8] = {
    { {0}, 0x200, 0x1C0, 0x200, 0x1C0, 1, 0, 0x31, 1, 0 },
    { {0}, 0x200, 0x1C0, 0x200, 0x1C0, 1, 1, 0x31, 1, 0 },
    { {0}, 0x200, 0x1C0, 0x200, 0x1C0, 2, 0, 0x31, 1, 0 },
    { {0}, 0x200, 0x1C0, 0x200, 0x1C0, 2, 1, 0x31, 1, 0 },
    { {0}, 0x280, 0x1C0, 0x200, 0x1C0, 1, 0, 0x31, 0, 1 },
    { {0}, 0x280, 0x1C0, 0x200, 0x1C0, 1, 1, 0x31, 0, 1 },
    { {0}, 0x280, 0x1C0, 0x200, 0x1C0, 2, 0, 0x31, 0, 1 },
    { {0}, 0x280, 0x1C0, 0x200, 0x1C0, 2, 1, 0x31, 0, 1 },
};

// Height fog settings (render/ps2graphicsman's .data; the debug menu edits them).
int cHeightFog::m_Enable = 0;
float cHeightFog::m_StartHeight = -50000.0f;
float cHeightFog::m_Thickness = 100.0f;

extern t4Vector gLightSetup[3]; // render/vifpacket

namespace {

// The light directions and ambient Init fills (render/ps2graphicsman's extern gLightDirs, gLightAmbient). Nothing
// the port compiles defines or reads them: they were VU1 data, and the 3D drawing that used them is not native yet.
t4Vector sLightDirs[4];
t4Vector sLightAmbient;

// Where GenerateBlendedMatrices writes without an output (retail: the scratchpad at 0x70000000).
t4Matrix sBlendScratch[256];

// The vertices BeginMenuVertices hands out until EndMenuVertices queues them.
port::sys_vector<tBxVertex> sMenuVertices;

bool sFlipPresents = true; // false while ApplyDisplayMode flips: there is no picture yet

inline void fill_colour(Vertex& v, float r, float g, float b, float a)
{
    v.r = r;
    v.g = g;
    v.b = b;
    v.a = a;
}

} // namespace

// ---- queueing --------------------------------------------------------------------------------------------------

// AddDMAToWorld's bookkeeping for a native draw: the current scissor's index goes into the draw state (as retail
// does to the current state), the draw is queued with the state and the scissor rectangle it names.
static void draw_scissor(cPS2GraphicsMan* gm, int& x, int& y, int& w, int& h)
{
    cPS2DeferManager* deferMan = gm->mpDeferMan;
    sDrawState* drawState = gm->m_pCurrentDrawState;
    int portIndex = deferMan->mActivePortIndex;
    drawState->Unknown8 = (drawState->Unknown8 & ~0x1F) | (portIndex & 0x1F);
    if (port::gfx::target_is_texture()) {
        x = y = 0;
        port::gfx::target_size(&w, &h);
    } else if (portIndex >= 0 && portIndex < deferMan->mNumPorts) {
        const tScissorRect& r = deferMan->mPorts[portIndex];
        x = r.X;
        y = r.Y;
        w = r.W;
        h = r.H;
    } else {
        x = gm->Scissor.X;
        y = gm->Scissor.Y;
        w = gm->Scissor.W;
        h = gm->Scissor.H;
    }
}

Vertex* port::gfx::queue_draw(cPS2GraphicsMan* gm, port::gfx::Primitive primitive, bool textured, int count)
{
    int x, y, w, h;
    draw_scissor(gm, x, y, w, h);
    return port::gfx::add_draw(*gm->m_pCurrentDrawState, gm->mpDeferMan->mCurViewState, x, y, w, h, primitive, textured, count);
}

void port::gfx::queue_skin(cPS2GraphicsMan* gm, bool textured, const SsxGfxSkin& skin)
{
    int x, y, w, h;
    draw_scissor(gm, x, y, w, h);
    port::gfx::add_skin(*gm->m_pCurrentDrawState, gm->mpDeferMan->mCurViewState, x, y, w, h, textured, skin);
}

Vertex* port::gfx::queue_strips(cPS2GraphicsMan* gm, bool textured, int count, const int* lengths, int strips)
{
    Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangleStrip, textured, count);
    if (count > 0) {
        port::gfx::split_strips(lengths, strips);
    }
    return v;
}

// A point through the clip matrix (CurrentNetMatrix, view times projection) as clip space for the current target: what
// the VU1 programs did with the screen scale and offset they were given (ScreenScale/58F0, GS pixels around 2048
// and z-buffer units), written as one linear map so that GL clips and interpolates it in perspective.
void port::gfx::clip_vertex(const cPS2GraphicsMan* gm, const t4Vector& p, Vertex& v)
{
    clip_apply(clip_map(gm), p, v);
}

namespace {

// ONLINE: the view with the eye taken out of it: a world point less eye goes through the matrix's turn, plus rest.
struct NearView {
    t4Matrix view;      // what it was made from
    float eye[3] = {};
    float rest[3] = {}; // next to nothing: what eye and the matrix are rounded by
};
double g_exactEye[3] = {};
unsigned g_exactEyes = 0; // how often there was another

const NearView& near_view(const t4Matrix& view)
{
    static NearView near;
    static unsigned made = ~0u;
    if (made == g_exactEyes && memcmp(&near.view, &view, sizeof(view)) == 0) return near;
    made = g_exactEyes;
    near = {};
    near.view = view;
    const float(*m)[4] = view.Matrix.M;
    // The eye is what goes to the origin: -T through the turn's inverse.
    double cof[3][3];
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++) {
            const int i1 = (i + 1) % 3, i2 = (i + 2) % 3, k1 = (k + 1) % 3, k2 = (k + 2) % 3;
            cof[i][k] = (double)m[i1][k1] * m[i2][k2] - (double)m[i1][k2] * m[i2][k1];
        }
    }
    const double det = m[0][0] * cof[0][0] + m[0][1] * cof[0][1] + m[0][2] * cof[0][2];
    if (fabs(det) < 1e-12) {
        for (int k = 0; k < 3; k++) near.rest[k] = m[3][k];
        return near;
    }
    double eye[3], moved[3] = {m[3][0], m[3][1], m[3][2]};
    bool exact = true;
    for (int i = 0; i < 3; i++) {
        eye[i] = -(moved[0] * cof[i][0] + moved[1] * cof[i][1] + moved[2] * cof[i][2]) / det;
        exact &= fabs(eye[i] - g_exactEye[i]) < 2.0; // cm: the same eye, but for the rounding
    }
    for (int i = 0; i < 3; i++) near.eye[i] = (float)(exact ? g_exactEye[i] : eye[i]);
    for (int k = 0; k < 3; k++) {
        double rest = exact ? 0.0 : moved[k];
        for (int i = 0; i < 3; i++) rest += (near.eye[i] - (exact ? g_exactEye[i] : 0.0)) * m[i][k];
        near.rest[k] = (float)rest;
    }
    return near;
}

} // namespace

void port::gfx::set_exact_eye(const double (&eye)[3])
{
    memcpy(g_exactEye, eye, sizeof(g_exactEye));
    g_exactEyes++;
}

port::gfx::ClipMap port::gfx::clip_map(const cPS2GraphicsMan* gm)
{
    // ONLINE: CurrentNetMatrix, the view times the projection, without the eye's place.
    const NearView& near = near_view(gm->ViewMatrix);
    t4Matrix net = gm->CurrentNetMatrix;
    const float(*proj)[4] = gm->ProjMatrix.Matrix.M;
    for (int k = 0; k < 4; k++) {
        net.Matrix.M[3][k] = near.rest[0] * proj[0][k] + near.rest[1] * proj[1][k] + near.rest[2] * proj[2][k] + proj[3][k];
    }
    ClipMap out = clip_map(gm, net);
    memcpy(out.eye, near.eye, sizeof(out.eye));
    return out;
}

port::gfx::ClipMap port::gfx::clip_map(const cPS2GraphicsMan* gm, const t4Matrix& net)
{
    // What the VU1 programs did after the matrix, as a map from c = net * p to the vertex (rows: c.x, c.y, c.z, c.w).
    // ONLINE: the depth stays the GS's, 0 far to 1 near (Vertex).
    int tw, th;
    port::gfx::target_size(&tw, &th);
    float baseX = 2048.0f - (float)(tw >> 1);
    float baseY = 2048.0f - (float)(th >> 1);
    float a[4][4] = {};
    a[0][0] = gm->ScreenScale.x * 2.0f / (float)tw;
    a[3][0] = (gm->ScreenOffset.x - baseX) * 2.0f / (float)tw - 1.0f;
    if (port::gfx::target_is_texture()) {
        a[1][1] = gm->ScreenScale.y * 2.0f / (float)th;
        a[3][1] = (gm->ScreenOffset.y - baseY) * 2.0f / (float)th - 1.0f;
    } else {
        a[1][1] = -gm->ScreenScale.y * 2.0f / (float)th;
        a[3][1] = 1.0f - (gm->ScreenOffset.y - baseY) * 2.0f / (float)th;
    }
    a[2][2] = gm->ScreenScale.z / port::gfx::kZMax;
    a[3][2] = gm->ScreenOffset.z / port::gfx::kZMax;
    a[3][3] = 1.0f;
    const float(*n)[4] = net.Matrix.M;
    ClipMap out = {};
    for (int i = 0; i < 4; i++) {
        for (int k = 0; k < 4; k++) {
            float v = 0.0f;
            for (int j = 0; j < 4; j++) v += n[i][j] * a[j][k];
            out.m[i][k] = v;
        }
    }
    return out;
}

// A point through the screen matrix (ScreenNetMatrix: GS coordinates in 1/16 pixels and z-buffer units, before the
// divide by w) as clip space for the current target. The GS got x/w, y/w and z/w; this is the same map written
// linearly, so GL clips it where retail clipped by hand and interpolates z/w across the screen as the GS did.
static void ScreenVertex(const cPS2GraphicsMan* gm, const t4Vector& p, Vertex& v)
{
    // ONLINE: in two steps, for the eye's place to be taken off first (ClipMap).
    const NearView& near = near_view(gm->ViewMatrix);
    const float(*turn)[4] = near.view.Matrix.M;
    const float x0 = p.x - near.eye[0], y0 = p.y - near.eye[1], z0 = p.z - near.eye[2];
    float seen[3];
    for (int k = 0; k < 3; k++) seen[k] = x0 * turn[0][k] + y0 * turn[1][k] + z0 * turn[2][k] + near.rest[k];
    const t4Vector eyed(seen[0], seen[1], seen[2], 1.0f);
    t4Vector c = gm->ScreenMatrix * eyed;
    // The screen matrix's w can come out negative in front of the camera (retail divided it away, the sign
    // cancelling); GL would clip such a point as behind the eye. The clip matrix's w has the right sign: when they
    // disagree, the whole vector is negated, which leaves the projected point unchanged.
    t4Vector clip = gm->ProjMatrix * eyed;
    if ((c.w < 0.0f) != (clip.w < 0.0f)) {
        c = t4Vector(-c.x, -c.y, -c.z, -c.w);
    }
    int tw, th;
    port::gfx::target_size(&tw, &th);
    float x = c.x * (1.0f / 16.0f) - c.w * (2048.0f - (float)(tw >> 1));
    float y = c.y * (1.0f / 16.0f) - c.w * (2048.0f - (float)(th >> 1));
    v.x = x * 2.0f / (float)tw - c.w;
    v.y = port::gfx::target_is_texture() ? y * 2.0f / (float)th - c.w : c.w - y * 2.0f / (float)th;
    v.z = c.z / port::gfx::kZMax;
    v.w = c.w;
}

// A GS sprite (two corners in 1/16 pixels, z of the second) as two triangles.
static void SpriteVertices(Vertex* v, float x0, float y0, float x1, float y1, float z, float s0, float t0, float s1,
                           float t1, const float rgba[4])
{
    Vertex corners[4];
    port::gfx::gs_to_clip(x0, y0, z, corners[0]);
    corners[0].s = s0;
    corners[0].t = t0;
    port::gfx::gs_to_clip(x1, y0, z, corners[1]);
    corners[1].s = s1;
    corners[1].t = t0;
    port::gfx::gs_to_clip(x0, y1, z, corners[2]);
    corners[2].s = s0;
    corners[2].t = t1;
    port::gfx::gs_to_clip(x1, y1, z, corners[3]);
    corners[3].s = s1;
    corners[3].t = t1;
    for (int i = 0; i < 4; i++) {
        fill_colour(corners[i], rgba[0], rgba[1], rgba[2], rgba[3]);
    }
    v[0] = corners[0];
    v[1] = corners[1];
    v[2] = corners[2];
    v[3] = corners[1];
    v[4] = corners[3];
    v[5] = corners[2];
}

// A GS sprite queued with the current draw state (corners in GS 1/16 pixels, z in z-buffer units, colour as raw GS
// values with 128 = 1.0): the native form of game code that wrote SPRITE packets itself (the fog sprites).
void portDrawGSSprite(cPS2GraphicsMan* gm, float x0, float y0, float x1, float y1, float z, float s0, float t0, float s1,
                      float t1, const float rgba[4])
{
    Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangles, true, 6);
    SpriteVertices(v, x0, y0, x1, y1, z, s0, t0, s1, t1, rgba);
}

// ---- construction, set-up and display modes ------------------------------------------------------------------

// The PS2 build always makes the PS2 graphics manager.
cGraphicsMan* cGraphicsMan::construct()
{
    return new (kOnlineClear) cPS2GraphicsMan;
}

// Sets the renderer up as retail Init did, minus the hardware: no VU0 programs, DMA/VIF/GS resets, packet buffers,
// render thread, semaphores or interrupt handlers. The display modes, the defer manager's tables, the texture manager,
// the default draw state, dither, clear colour, brightness, display format, viewport and light values are as retail.
void cPS2GraphicsMan::Init()
{
    mViewStackIdx = 0;
    mViewportStackIdx = 0;
    ViewportStack[0].ZBias = 0.0f;
    CurrentView = ViewStack;
    BlendedMatrixBuffer = sBlendScratch;
    CurrentDisplayMode = -1;
    NetMatrixValid = 0;
    mNumShdw = 0;

    // No packet or upload buffers: nothing natively writes GS packets.
    CurrentVifBuf = 0;
    VifPtr = 0;
    VifBuff = 0;
    VifBuffMem = 0;
    VifBuffBase = 0;
    CurrentGifBuf = 0;
    GifBuffMem = 0;
    GifBuffBase = 0;
    GifBuff = 0;
    GifPtr = 0;
    SetLensFXCallBack(0, 0);

    KickState = 0;
    VifBufState[0] = 0;
    VifBufState[1] = 0;
    ActiveVifBuf = -1;
    ReadyVifBuf = 1;
    MinFlipWait = 1;
    FlipWaitCount = 0;
    IntcHandlerId = -1;
    DmacHandlerId = -1;
    SemaId = -1;
    FrameSemaId = -1;
    ThreadId = -1;
    mSkipNextPageFlip = false;
    m_iRenderFrame = 0;

    EnumerateDisplayModes();
    // The defer manager keeps its scissor table and view states; its Init is not run (it clears the scratchpad),
    // its per-frame state is set here and in DrawFrame. The packet queue stays full so AddDMAToWorld queues nothing.
    mpDeferMan = new (kOnlineClear) cPS2DeferManager;
    mpDeferMan->mNumSubmitDMA = 0xA28;
    mpDeferMan->mCurViewState = -1;
    mpDeferMan->mActivePortIndex = -1;
    mpDeferMan->mNumViewStates = 0;
    mpDeferMan->mNumPorts = 0;
    mTexMan = new (kOnlineClear) cPS2TexMan;
    mTexMan->Init();
    MEM_fill(TextureUsed, 0, sizeof(TextureUsed));
    MEM_fill(TextureUsedSaved, 0, sizeof(TextureUsedSaved));
    SetDefaultDrawState();
    DitherEnable = 1;
    int dither[16] = {0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2};
    SetDitherMatrix(dither);
    SetScreenClearColour(tRGB(0.0f, 0.0f, 0.0f));
    FilterEnabled = 1;
    FilterBrightness = 1.0f;
    SetRGBScale(tRGB(1.0f, 1.0f, 1.0f));
    SetScreenBrightness(0.0f);
    SetTVDisplayFormat(static_cast<GMDisplayFormat>(0));
    SetDTV(false);
    SetViewportWindow(tRect(0.0f, 0.0f, static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight())),
                      true);
    IdentityView();
    mShinyBoarder = 0;

    gLightSetup[0].x = 1.73f;
    gLightSetup[0].y = 0.5f;
    gLightSetup[0].z = 6.0f;
    gLightSetup[0].w = 0.0f;
    gLightSetup[1].x = -0.948683f;
    gLightSetup[1].y = 0.316228f;
    gLightSetup[1].z = -1.73f;
    gLightSetup[1].w = 0.5f;
    gLightSetup[2].x = -6.0f;
    sLightDirs[0] = t4Vector(1.0f, 1.0f, 0.85f, 1.0f);
    sLightDirs[1] = t4Vector(0.6f, 0.6f, 0.7f, 1.0f);
    sLightDirs[2] = t4Vector(0.3f, 0.5f, 0.3f, 1.0f);
    sLightDirs[3] = t4Vector(0.15f, 0.15f, 0.15f, 128.0f);
    sLightAmbient = t4Vector(1.0f, 1.0f, 1.0f, 1.0f);

    Unknown6C50 = 0;
    for (int i = 0; i < 4; i++) {
        Unknown6C54[i] = 0;
    }
    mInPlaceTriListVifStart = 0;
    mInPlaceTriListVifSPR = 0;
    for (int i = 0; i < 2; i++) {
        RenderFullScreenEffects(i);
    }
    // Retail then called RenderFullScreenEffects(-1), which stores entry -1 (over the members before the tables)
    // and leaves the count at 0; only the count is kept.
    NumPathEventsCur0 = 0;
}

void cPS2GraphicsMan::Purge()
{
    delete mpDeferMan;
    mpDeferMan = 0;
    if (mTexMan) {
        mTexMan->Purge();
        delete mTexMan;
        mTexMan = 0;
    }
    port::gfx::reset_frame();
}

// The mode with this width, height, frame buffer depths (in bits), z depth and UnknownA0, or -1 (retail's
// matching, including the 16-bit case falling through to the 24-bit test).
int cPS2GraphicsMan::GetDisplayMode(int width, int height, int depth1, int depth2, int zDepth, int unknown6)
{
    tDisplayMode* m = DisplayModes;
    for (int i = 0; i < NumDisplayModes; i++, m++) {
        if (m->FrameWidth != width || m->FrameHeight != height || m->DTV != unknown6) {
            continue;
        }
        bool match1 = false;
        bool match2 = false;
        bool match3 = false;
        switch (static_cast<unsigned int>(depth1)) {
        case 16:
            match1 = m->DisplayPSM == 2;
            // fall through
        case 24:
            if (m->DisplayPSM == 1) {
                match1 = true;
            }
            break;
        case 32:
            match1 = m->DisplayPSM == 0;
            break;
        }
        switch (static_cast<unsigned int>(depth2)) {
        case 16:
            match2 = m->FramePSM == 2;
            break;
        case 24:
            match2 = m->FramePSM == 1;
            break;
        case 32:
            match2 = m->FramePSM == 0;
            break;
        }
        if (zDepth == 24) {
            match3 = m->ZPSM == 0x31;
        }
        if (match1 && match2 && match3) {
            return i;
        }
    }
    return -1;
}

bool cPS2GraphicsMan::SetDisplayMode(int unknown1, int unknown2, int unknown3, int unknown4, int unknown5,
                                     int unknown6)
{
    int mode = GetDisplayMode(unknown1, unknown2, unknown3, unknown4, unknown5, unknown6);
    if (mode >= 0) {
        return SetDisplayMode(mode);
    }
    return false;
}

bool cPS2GraphicsMan::SetDisplayMode(int mode)
{
    if (CurrentDisplayMode == mode) {
        return true;
    }
    if (mode < 0 || mode >= NumDisplayModes) {
        return false;
    }
    ApplyDisplayMode(DisplayModes[mode].DisplayWidth, DisplayModes[mode].DisplayHeight, DisplayModes[mode].FrameWidth,
                     DisplayModes[mode].FrameHeight, DisplayModes[mode].DisplayPSM, DisplayModes[mode].FramePSM,
                     DisplayModes[mode].ZPSM, 0, DisplayModes[mode].Interlaced ? 1 : 0,
                     DisplayModes[mode].Interlaced ? 0 : 1, DisplayModes[mode].DTV);
    CurrentDisplayMode = mode;
    return true;
}

const char* cPS2GraphicsMan::GetDisplayModeName(int mode)
{
    return DisplayModes[mode].Name;
}

// 512x448 with 24-bit colour, a 32-bit frame buffer and a 24-bit z buffer, in the given TV mode.
void cPS2GraphicsMan::SetDTV(bool dtv)
{
    SetDisplayMode(512, 448, 24, 32, 24, dtv);
}

// Names each mode "WxHxBPP (size k)" as retail.
void cPS2GraphicsMan::EnumerateDisplayModes()
{
    NumDisplayModes = 8;
    DisplayModes = gDisplayModes;
    for (int i = 0; i < NumDisplayModes; i++) {
        int bpp;
        if (gDisplayModes[i].FramePSM == 2) {
            bpp = 16;
        } else if (gDisplayModes[i].FramePSM == 1) {
            bpp = 24;
        } else {
            bpp = 32;
        }
        float size = (GetBufferBlocks(gDisplayModes[i].FrameWidth, gDisplayModes[i].FrameHeight, gDisplayModes[i].DisplayPSM,
                                      gDisplayModes[i].FramePSM, gDisplayModes[i].ZPSM)
                      << 8) /
                     1024.0f;
        sprintf(gDisplayModes[i].Name, "%dx%dx%d (%.2fk)", gDisplayModes[i].FrameWidth, gDisplayModes[i].FrameHeight, bpp,
                size);
    }
}

// The GS memory two frame buffers and a z buffer of this size take, in 256-byte blocks.
int cPS2GraphicsMan::GetBufferBlocks(int width, int height, int psm1, int psm2, int zpsm)
{
    int pagesWide = (width + 63) >> 6;
    int pages[3] = {0, 0, 0};
    int psms[3] = {psm1, psm2, zpsm};
    for (int k = 0; k < 3; k++) {
        switch (psms[k]) {
        case 0x00:
        case 0x01:
        case 0x30:
        case 0x31:
            if (k < 2 || psms[k] >= 0x30) {
                pages[k] = pagesWide * ((height + 31) >> 5);
            }
            break;
        case 0x02:
        case 0x0A:
        case 0x32:
        case 0x3A:
            if (k < 2 || psms[k] >= 0x30) {
                pages[k] = pagesWide * ((height + 63) >> 6);
            }
            break;
        }
    }
    return (pages[0] + pages[1] + pages[2]) * 32;
}

bool cPS2GraphicsMan::IsZFormatCompatible(int frameFormat, int zFormat)
{
    switch (frameFormat) {
    case 0x00:
    case 0x01:
    case 0x0A:
    case 0x30:
    case 0x31:
    case 0x3A:
        return zFormat == 0x30 || zFormat == 0x31 || zFormat == 0x3A;
    case 0x02:
    case 0x32:
        return zFormat == 0x32;
    }
    return false;
}

// Retail's display mode bookkeeping (sizes, formats, pages, the texture manager's frame blocks), without the GS
// reset. One change: the second texture memory manager (the 8-bit textures kept in the display buffer's spare
// byte, PSMT8H) gets 4 MB instead of what the display buffer leaves, so cPS2TexMan::AddTexture never pre-swizzles
// a large 8-bit texture in place (UploadMipLevels) for a GS upload that doesn't happen. GS memory is only
// bookkeeping natively; the textures look the same.
bool cPS2GraphicsMan::ApplyDisplayMode(unsigned int displayWidth, unsigned int displayHeight, unsigned int frameWidth,
                                       unsigned int frameHeight, unsigned int displayFormat, unsigned int frameFormat,
                                       unsigned int zFormat, short resetMode, short interlace, short fieldMode, bool dtv)
{
    if (!IsZFormatCompatible(frameFormat, zFormat)) {
        return false;
    }
    DisplayHeight = displayHeight;
    FrameWidth = frameWidth;
    FrameHeight = frameHeight;
    mFramePSM = frameFormat;
    mDisplayPSM = displayFormat;
    mZPSM = zFormat;
    Interlace = interlace;
    FieldMode = fieldMode;
    m_iRenderFrame = 0;
    DisplayWidth = displayWidth;
    OutputMode = 2;
    mDTV = dtv;
    DisplayMagV = 0;
    switch (displayWidth) {
    case 256:
        DisplayMagH = 9;
        break;
    case 320:
        DisplayMagH = 7;
        break;
    case 384:
        DisplayMagH = 6;
        break;
    case 512:
        DisplayMagH = 4;
        break;
    case 640:
        DisplayMagH = 3;
        break;
    }
    FrameBufferWidth = (FrameWidth + 0x3F) >> 6;
    DisplayBufferWidth = (static_cast<unsigned int>(DisplayWidth) + 0x3F) >> 6;
    bool display16 = mDisplayPSM == 0x02 || mDisplayPSM == 0x0A || mDisplayPSM == 0x32 || mDisplayPSM == 0x3A;
    DitherEnable = display16 ? 1 : 0;
    DisplayBufferPages = static_cast<unsigned int>(DisplayBufferWidth) *
                  ((static_cast<unsigned int>(DisplayHeight) + (display16 ? 0x3F : 0x1F)) >> (display16 ? 6 : 5));
    bool frame16 = mFramePSM == 0x02 || mFramePSM == 0x0A || mFramePSM == 0x32 || mFramePSM == 0x3A;
    FrameBufferPages = FrameBufferWidth * ((FrameHeight + (frame16 ? 0x3F : 0x1F)) >> (frame16 ? 6 : 5));
    bool z16 = mZPSM == 0x32 || mZPSM == 0x3A;
    ZBufferPages = FrameBufferWidth * ((FrameHeight + (z16 ? 0x3F : 0x1F)) >> (z16 ? 6 : 5));
    cPS2TexMan* texMan = mTexMan;
    texMan->FlushTextureMemory();
    FrameBufferBase = texMan->AllocFrameBlock(FrameBufferPages << 13);
    DisplayBufferBase = texMan->AllocFrameBlock(DisplayBufferPages << 13);
    ZBufferPage = texMan->AllocFrameBlock(ZBufferPages << 13);
    unsigned int base;
    if (mDisplayPSM == 1 && mFramePSM == 1) {
        base = FrameBufferBase;
    } else if (mDisplayPSM == 1) {
        base = DisplayBufferBase;
    } else {
        base = ZBufferPage;
    }
    texMan->InitTextureMemory(base << 11, 0x400000);
    port::gfx::set_frame_size(static_cast<int>(FrameWidth), static_cast<int>(FrameHeight));
    sFlipPresents = false;
    FlipDisplayBuffers(false, true);
    sFlipPresents = true;
    return true;
}

void cPS2GraphicsMan::SetDitherMatrix(const int* fields)
{
    DitherMatrix.DM00 = fields[0];
    DitherMatrix.DM01 = fields[1];
    DitherMatrix.DM02 = fields[2];
    DitherMatrix.DM03 = fields[3];
    DitherMatrix.DM10 = fields[4];
    DitherMatrix.DM11 = fields[5];
    DitherMatrix.DM12 = fields[6];
    DitherMatrix.DM13 = fields[7];
    DitherMatrix.DM20 = fields[8];
    DitherMatrix.DM21 = fields[9];
    DitherMatrix.DM22 = fields[10];
    DitherMatrix.DM23 = fields[11];
    DitherMatrix.DM30 = fields[12];
    DitherMatrix.DM31 = fields[13];
    DitherMatrix.DM32 = fields[14];
    DitherMatrix.DM33 = fields[15];
    DitherMatrix.DM00Reserved = 0;
    DitherMatrix.DM01Reserved = 0;
    DitherMatrix.DM02Reserved = 0;
    DitherMatrix.DM03Reserved = 0;
    DitherMatrix.DM10Reserved = 0;
    DitherMatrix.DM11Reserved = 0;
    DitherMatrix.DM12Reserved = 0;
    DitherMatrix.DM13Reserved = 0;
    DitherMatrix.DM20Reserved = 0;
    DitherMatrix.DM21Reserved = 0;
    DitherMatrix.DM22Reserved = 0;
    DitherMatrix.DM23Reserved = 0;
    DitherMatrix.DM30Reserved = 0;
    DitherMatrix.DM31Reserved = 0;
    DitherMatrix.DM32Reserved = 0;
    DitherMatrix.DM33Reserved = 0;
}

void cPS2GraphicsMan::SetRGBScale(const tRGB& colour)
{
    RGBScale[0] = (unsigned int)(bracket(0.0f, colour.R, 1.0f) * 128.0f);
    RGBScale[1] = (unsigned int)(bracket(0.0f, colour.G, 1.0f) * 128.0f);
    RGBScale[2] = (unsigned int)(bracket(0.0f, colour.B, 1.0f) * 128.0f);
}

tRGB cPS2GraphicsMan::GetRGBScale()
{
    return tRGB(RGBScale[0] * (1.0f / 128.0f), RGBScale[1] * (1.0f / 128.0f), RGBScale[2] * (1.0f / 128.0f));
}

void cPS2GraphicsMan::SetScreenBrightness(float brightness)
{
    float level = 0.0f;
    float full = 1.0f;
    if (brightness >= 0.0f) {
        level = EA::Math::fMin(brightness, full);
    }
    ScreenFade = static_cast<unsigned int>((full - level) * 128.0f);
}

float cPS2GraphicsMan::GetScreenBrightness()
{
    return 1.0f - static_cast<float>(ScreenFade) * (1.0f / 128.0f);
}

void cPS2GraphicsMan::SetScreenClearColour(const tRGB& colour)
{
    ScreenClearColour = (unsigned int)(colour.R * 255.0f) | (unsigned int)(colour.G * 255.0f) << 8 |
                        (unsigned int)(colour.B * 255.0f) << 16;
}

void cPS2GraphicsMan::SetTVDisplayFormat(GMDisplayFormat format)
{
    mTVDisplayFormat.mDisplayFormat = format;
    switch (format) {
    case GM_FULLSCREEN:
        mTVDisplayFormat.mfTVYOffset = 0.0f;
        mTVDisplayFormat.mfTVYScale = 1.0f;
        mTVDisplayFormat.mfXAspectAdjust = 1.0f;
        mTVDisplayFormat.mfYAspectAdjust = 1.0f;
        break;
    case GM_WIDESCREEN:
        mTVDisplayFormat.mfTVYOffset = 0.125f;
        mTVDisplayFormat.mfTVYScale = 0.75f;
        mTVDisplayFormat.mfXAspectAdjust = 0.75f;
        mTVDisplayFormat.mfYAspectAdjust = 0.75f;
        break;
    case GM_ANIMORPHIC:
        mTVDisplayFormat.mfXAspectAdjust = 0.75f;
        mTVDisplayFormat.mfTVYOffset = 0.0f;
        mTVDisplayFormat.mfTVYScale = 1.0f;
        mTVDisplayFormat.mfYAspectAdjust = 1.0f;
        break;
    }
}

void cPS2GraphicsMan::SetTVDisplayFormat(const tTVDisplayFormat& format)
{
    mTVDisplayFormat = format;
}

// No GS interrupts natively: the frame is always ready to be built and the flip is always done.
bool cPS2GraphicsMan::IsFrameReady()
{
    return true;
}

bool cPS2GraphicsMan::IsFlipIdle()
{
    return true;
}

// The next sprites fade by how much of a halo's rectangle is in view (visualfx/lensfx, sunfx); none: drawn as they are.
void portSetVisibility(const tRect* rect, float z)
{
    port::gfx::visible_next = {};
    if (rect) {
        port::gfx::visible_next = {(int)rect->X, (int)rect->Y, (int)rect->W, (int)rect->H, z};
    }
}

void cPS2GraphicsMan::SetLensFXCallBack(void (*callback)(void* data), void* data)
{
    // Kept but never called: retail called it from the render thread between the two DMA phases to read the GS z buffer
    // around the sun and the light halos (cPS2LensFxMan::sampleZBuffer). Here their sprites carry the rectangle to
    // look at (portSetVisibility) and the host reads its depth buffer as it draws them.
    m_lensFxCallback = callback;
    m_lensFxCallbackArg = data;
}

void cPS2GraphicsMan::update()
{
    cGraphicsMan::update();
}

// Retail removed its GS and DMA interrupt handlers here; there are none natively.
void cPS2GraphicsMan::loadexecpurge() {}

// ---- viewports and matrices (retail's code) -------------------------------------------------------------------

void cPS2GraphicsMan::PushViewport()
{
    sViewportStack& top = ViewportStack[mViewportStackIdx];
    top.Scissor = Scissor;
    top.ScissorIndex = mpDeferMan->mActivePortIndex;
    top.CurrentFarZ = CurrentFarZ;
    top.CurrentFOV = CurrentFOV;
    top.ScreenMatrix = ScreenMatrix;
    top.ScreenMin = ScreenMin;
    top.ScreenMax = ScreenMax;
    top.ViewMatrix = ViewMatrix;
    top.GuardBandProjMatrix = GuardBandProjMatrix;
    top.GuardBandMatrix = GuardBandMatrix;
    top.GuardBandScale = GuardBandScale;
    top.GuardBandOffset = GuardBandOffset;
    top.ProjMatrix = ProjMatrix;
    top.CurrentNetMatrix = CurrentNetMatrix;
    top.ScreenScale = ScreenScale;
    top.ScreenOffset = ScreenOffset;
    top.SortZRange = SortZRange;
    top.SortZScale = SortZScale;
    if (mViewportStackIdx >= 3) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            PORT_LOGW("renderer: viewport stack overflow (PushViewport at depth %d)", mViewportStackIdx);
        }
        return;
    }
    mViewportStackIdx++;
    ViewportStack[mViewportStackIdx] = top;
}

void cPS2GraphicsMan::PopViewport()
{
    if (mViewportStackIdx <= 0) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            PORT_LOGW("renderer: viewport stack underflow (PopViewport)");
        }
        return;
    }
    mViewportStackIdx--;
    sViewportStack& top = ViewportStack[mViewportStackIdx];
    Scissor = top.Scissor;
    if (top.ScissorIndex == -1) {
        mpDeferMan->SetScissor(Scissor);
    } else {
        mpDeferMan->mActivePortIndex = top.ScissorIndex;
    }
    CurrentFarZ = top.CurrentFarZ;
    CurrentFOV = top.CurrentFOV;
    ScreenMatrix = top.ScreenMatrix;
    ScreenMin = top.ScreenMin;
    ScreenMax = top.ScreenMax;
    ViewMatrix = top.ViewMatrix;
    GuardBandProjMatrix = top.GuardBandProjMatrix;
    GuardBandMatrix = top.GuardBandMatrix;
    GuardBandScale = top.GuardBandScale;
    GuardBandOffset = top.GuardBandOffset;
    ProjMatrix = top.ProjMatrix;
    CurrentNetMatrix = top.CurrentNetMatrix;
    ScreenScale = top.ScreenScale;
    ScreenOffset = top.ScreenOffset;
    SortZRange = top.SortZRange;
    SortZScale = top.SortZScale;
    NetMatrixValid = 0;
}

void cPS2GraphicsMan::SetScissorFromWindow(float x, float y, float w, float h)
{
    int width = GetScreenWidth();
    int height = GetScreenHeight();
    if (x < 0.0f) {
        w += x;
        x = 0.0f;
    }
    if (y < 0.0f) {
        h += y;
        y = 0.0f;
    }
    int ix = static_cast<int>(x);
    int iy = static_cast<int>(y);
    int iw = static_cast<int>(w);
    Scissor.X = ix < width - 1 ? ix : width - 1;
    Scissor.Y = iy < height - 1 ? iy : height - 1;
    int maxW = width - Scissor.X;
    Scissor.W = iw >= 0 ? (maxW < iw ? maxW : iw) : 0;
    int maxH = height - Scissor.Y;
    int ih = static_cast<int>(h);
    Scissor.H = ih >= 0 ? (maxH < ih ? maxH : ih) : 0;
}

void cPS2GraphicsMan::SetViewportWindow(float x, float y, float w, float h, bool flag)
{
    int height = GetScreenHeight();
    switch (mTVDisplayFormat.mDisplayFormat) {
    case GM_FULLSCREEN:
    case GM_WIDESCREEN:
    case GM_ANIMORPHIC: {
        float screenHeight = height;
        float top = mTVDisplayFormat.mfTVYOffset * screenHeight;
        if (y < top) {
            y = top;
        }
        float bottom = mTVDisplayFormat.mfTVYScale * screenHeight;
        if (bottom < h) {
            h = bottom;
        }
    }
    }
    ViewportStack[mViewportStackIdx].Window.X = x;
    ViewportStack[mViewportStackIdx].Window.Y = y;
    ViewportStack[mViewportStackIdx].Window.W = w;
    ViewportStack[mViewportStackIdx].Window.H = h;
    SetScissorFromWindow(x, y, w, h);
    mpDeferMan->SetScissor(Scissor);
}

tRect cPS2GraphicsMan::GetViewportWindow()
{
    tRect& window = ViewportStack[mViewportStackIdx].Window;
    return tRect((int)window.X, (int)window.Y, (int)window.W, (int)window.H);
}

float cPS2GraphicsMan::GetViewportFOV()
{
    return ViewportStack[mViewportStackIdx].FOV;
}

void cPS2GraphicsMan::GetViewportPerspective(float& fov, float& nearZ, float& farZ)
{
    sViewportStack* viewport = &ViewportStack[mViewportStackIdx];
    fov = viewport->FOV;
    nearZ = viewport->NearZ;
    farZ = viewport->FarZ;
}

// Retail's projections (render/ps2graphicsman, ported from DevvyDont's matching body): ScreenMatrix to GS
// coordinates, the window's corners in ScreenMin/6B80, ProjMatrix to clip space, GuardBandProjMatrix to the guard band.
void cPS2GraphicsMan::SetViewportPerspective(float fov, float nearZ, float farZ)
{
    sViewportStack* viewport = &ViewportStack[mViewportStackIdx];
    viewport->Orthographic = 0;
    viewport->NearZ = nearZ;
    viewport->FarZ = farZ;
    viewport->FOV = fov;
    float x = viewport->Window.X;
    float y = viewport->Window.Y;
    float w = viewport->Window.W;
    float h = viewport->Window.H;
    float zScale;
    float zCentre;
    float zMax;
    if (mZPSM == 0x31) {
        zMax = 16777215.0f;
        zScale = -8388467.5f;
        zCentre = 8388467.5f;
    } else {
        zMax = 65535.0f;
        zScale = -32767.5f;
        zCentre = 32767.5f;
    }
    CurrentFarZ = farZ;
    CurrentFOV = fov;
    unsigned int screenHeight = GetScreenHeight();
    unsigned int screenWidth = GetScreenWidth();
    float aspect = (float)screenHeight * 1.3333334f / (float)screenWidth;
    float s;
    float c;
    EA::Math::fSinCos(fov, s, c);
    float sx = w * 0.5f / (s / c);
    float sy = sx * aspect;
    int format = mTVDisplayFormat.mDisplayFormat;
    if (format < 3 && format >= 0) {
        sx *= mTVDisplayFormat.mfXAspectAdjust;
        sy *= mTVDisplayFormat.mfYAspectAdjust;
    }
    float offX = 32768.0f - (float)(GetScreenWidth() * 8);
    float offY = 32768.0f - (float)(GetScreenHeight() * 8);
    float zz = -zMax * nearZ / (farZ - nearZ);
    ScreenMatrix.Matrix.M[0][0] = sx * 16.0f;
    ScreenMatrix.Matrix.M[1][0] = 0.0f;
    ScreenMatrix.Matrix.M[2][0] = (w * 0.5f + x) * 16.0f + offX;
    ScreenMatrix.Matrix.M[3][0] = 0.0f;
    ScreenMatrix.Matrix.M[0][1] = 0.0f;
    ScreenMatrix.Matrix.M[1][1] = -sy * 16.0f;
    ScreenMatrix.Matrix.M[2][1] = (h * 0.5f + y) * 16.0f + offY;
    ScreenMatrix.Matrix.M[3][1] = 0.0f;
    ScreenMatrix.Matrix.M[0][2] = 0.0f;
    ScreenMatrix.Matrix.M[1][2] = 0.0f;
    ScreenMatrix.Matrix.M[2][2] = zz;
    float zOffset = -farZ * zz + viewport->ZBias;
    ScreenMatrix.Matrix.M[3][2] = zOffset;
    ScreenMatrix.Matrix.M[0][3] = 0.0f;
    ScreenMatrix.Matrix.M[1][3] = 0.0f;
    ScreenMatrix.Matrix.M[2][3] = 1.0f;
    ScreenMatrix.Matrix.M[3][3] = 0.0f;
    ScreenMin.x = x * 16.0f + offX;
    ScreenMin.y = y * 16.0f + offY;
    ScreenMin.z = zz * nearZ + zOffset;
    ScreenMax.x = (x + w) * 16.0f + offX;
    ScreenMax.y = (y + h) * 16.0f + offY;
    ScreenMax.z = zz * farZ + zOffset;
    ScreenMin.w = 1.0f / nearZ;
    ScreenMax.w = 1.0f / farZ;
    NetMatrixValid = 0;
    float aspect2 = aspect * (w / h);
    float px = 1.0f / tanf(fov);
    float py = 1.0f / tanf(fov) * aspect2;
    format = mTVDisplayFormat.mDisplayFormat;
    if (format < 3 && format >= 0) {
        px *= mTVDisplayFormat.mfXAspectAdjust;
        py *= mTVDisplayFormat.mfYAspectAdjust;
    }
    float width = (float)GetScreenWidth();
    float cx = (w * 0.5f - width * 0.5f) + x;
    float height = (float)GetScreenHeight();
    float cy = (h * 0.5f - height * 0.5f) + y;
    float zA = (farZ + nearZ) / (farZ - nearZ);
    float zB = -(2.0f * farZ * nearZ) / (farZ - nearZ);
    ProjMatrix = t4Matrix::Identity;
    ProjMatrix.Matrix.M[0][0] = px;
    ProjMatrix.Matrix.M[1][1] = py;
    ProjMatrix.Matrix.M[2][2] = zA;
    ProjMatrix.Matrix.M[2][3] = 1.0f;
    ProjMatrix.Matrix.M[3][2] = zB;
    ProjMatrix.Matrix.M[3][3] = 0.0f;
    ScreenScale.x = w * 0.5f;
    ScreenScale.y = -(h * 0.5f);
    ScreenScale.z = zScale;
    ScreenScale.w = 0.0f;
    // A view across the whole screen is widened over the host frame where that is wider (graphics_native.h: the
    // display's shape): the clip matrix takes in margin more pixels each side at the same scale (Hor+), so the
    // game's culling, which uses it, keeps what is now in view; ScreenScale maps its x back to the same pixels.
    // ScreenMatrix and the guard band are in pixels already, and stay.
    // Split screen's halves take what is on their own side, and their centres move with it.
    int rect[4] = {(int)x, (int)y, (int)w, (int)h};
    float left = (float)port::gfx::view_margin(rect, false), right = (float)port::gfx::view_margin(rect, true);
    if (left > 0.0f || right > 0.0f) {
        float widen = w / (w + left + right);
        ProjMatrix.Matrix.M[0][0] *= widen;
        ScreenScale.x /= widen;
        ScreenMin.x -= left * 16.0f;
        ScreenMax.x += right * 16.0f;
        ScreenMatrix.Matrix.M[2][0] += (right - left) * 8.0f;
        cx += (right - left) * 0.5f;
    }
    // Mirror mode: the view's x the other way round, so that everything placed in the world lands mirrored and what is
    // drawn on the screen (the HUD, menus) doesn't. No winding depends on it: nothing is culled by its facing.
    if (port_mirror_mode()) {
        px = -px;
        ScreenMatrix.Matrix.M[0][0] = -ScreenMatrix.Matrix.M[0][0];
        ProjMatrix.Matrix.M[0][0] = -ProjMatrix.Matrix.M[0][0];
    }
    ScreenOffset.x = cx + 2047.5f;
    ScreenOffset.y = cy + 2047.5f;
    ScreenOffset.z = zCentre + viewport->ZBias;
    ScreenOffset.w = 0.0f;
    float gw = 2048.0f - 2.0f * EA::Math::fAbs(cx);
    float gh = 2048.0f - 2.0f * EA::Math::fAbs(cy);
    GuardBandProjMatrix = t4Matrix::Identity;
    GuardBandProjMatrix.Matrix.M[0][0] = w / gw * px;
    GuardBandProjMatrix.Matrix.M[1][1] = h / gh * py;
    GuardBandProjMatrix.Matrix.M[2][2] = zA;
    GuardBandProjMatrix.Matrix.M[2][3] = 1.0f;
    GuardBandProjMatrix.Matrix.M[3][2] = zB;
    GuardBandProjMatrix.Matrix.M[3][3] = 0.0f;
    GuardBandScale.x = gw * 0.5f;
    GuardBandScale.y = -(gh * 0.5f);
    GuardBandScale.z = zScale;
    GuardBandScale.w = 0.0f;
    GuardBandOffset.x = cx + 2047.5f;
    GuardBandOffset.y = cy + 2047.5f;
    GuardBandOffset.z = zCentre + viewport->ZBias;
    GuardBandOffset.w = 0.0f;
    SetScissorFromWindow(x, y, w, h);
    SortZRange = 40000.0f;
    SortZScale.x = 1023.0f;
    SortZScale.y = 0.0f;
    SortZScale.z = 0.0f;
    SortZScale.w = 1023.0f / 40000.0f;
}

void cPS2GraphicsMan::SetViewportZBias(float bias, const t4Vector& pos)
{
    sViewportStack* viewport = &ViewportStack[mViewportStackIdx];
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    float zBias = 0.0f;
    if (bias != 0.0f) {
        t4Vector axis(CurrentView->Matrix.M[0][2], CurrentView->Matrix.M[1][2], CurrentView->Matrix.M[2][2], 0.0f);
        t4Vector nearPos = CurrentNetMatrix * pos;
        t4Vector farPos = CurrentNetMatrix * (pos + axis * bias);
        float nearZ = nearPos.z / nearPos.w;
        float farZ = farPos.z / farPos.w;
        if (nearZ >= -1.0f && nearZ <= 1.0f && farZ >= -1.0f && farZ <= 1.0f) {
            zBias = ScreenScale.z * (farZ - nearZ);
        }
    }
    if (zBias != viewport->ZBias) {
        viewport->ZBias = zBias;
        float zCentre = 32767.5f;
        if (mZPSM == 0x31) {
            zCentre = 8388467.5f;
        }
        ScreenOffset.z = zCentre + zBias;
        GuardBandOffset.z = zCentre + viewport->ZBias;
        NetMatrixValid = 0;
    }
}

void cPS2GraphicsMan::SetViewportOrthographic(float left, float top, float right, float bottom, float nearZ, float farZ,
                                              bool unknown1, bool unknown2)
{
    sViewportStack* viewport = &ViewportStack[mViewportStackIdx];
    viewport->Orthographic = 1;
    viewport->NearZ = nearZ;
    viewport->FarZ = farZ;
    float x = viewport->Window.X;
    float y = viewport->Window.Y;
    float w = viewport->Window.W;
    float h = viewport->Window.H;
    float zMax = mZPSM == 0x31 ? 16777215.0f : 65535.0f;
    float offX = 32768.0f - (float)(GetScreenWidth() * 8);
    float offY = 32768.0f - (float)(GetScreenHeight() * 8);
    float sx = w / right * 16.0f;
    float sy = h / bottom * 16.0f;
    float zz = -zMax / (farZ - nearZ);
    float zOffset = -farZ * zz;
    ScreenMatrix = t4Matrix::Identity;
    ScreenMatrix.Matrix.M[0][0] = sx;
    ScreenMatrix.Matrix.M[3][0] = x * 16.0f - sx * left + offX;
    ScreenMatrix.Matrix.M[1][1] = sy;
    ScreenMatrix.Matrix.M[3][1] = y * 16.0f - sy * top + offY;
    ScreenMatrix.Matrix.M[2][2] = zz;
    ScreenMatrix.Matrix.M[3][2] = zOffset;
    ScreenMatrix.Matrix.M[3][3] = 1.0f;
    ScreenMin.x = x * 16.0f + offX;
    ScreenMin.y = y * 16.0f + offY;
    ScreenMin.z = zz * nearZ + zOffset;
    ScreenMin.w = 1.0f;
    ScreenMax.x = (x + w) * 16.0f + offX;
    ScreenMax.y = (y + h) * 16.0f + offY;
    ScreenMax.z = zz * farZ + zOffset;
    ScreenMax.w = 1.0f;
    NetMatrixValid = 0;
    float zScale;
    float zCentre;
    if (mZPSM == 0x31) {
        zScale = -8388467.5f;
        zCentre = 8388467.5f;
    } else {
        zScale = -32767.5f;
        zCentre = 32767.5f;
    }
    float px = 2.0f / right;
    float py = 2.0f / bottom;
    float width = (float)GetScreenWidth();
    float cx = (w * 0.5f - width * 0.5f) + x;
    float height = (float)GetScreenHeight();
    float cy = (h * 0.5f - height * 0.5f) + y;
    float zA = 2.0f / (farZ - nearZ);
    float zB = -(farZ + nearZ) / (farZ - nearZ);
    ProjMatrix = t4Matrix::Identity;
    ProjMatrix.Matrix.M[0][0] = px;
    ProjMatrix.Matrix.M[1][1] = py;
    ProjMatrix.Matrix.M[2][2] = zA;
    ProjMatrix.Matrix.M[3][0] = -1.0f;
    ProjMatrix.Matrix.M[3][1] = -1.0f;
    ProjMatrix.Matrix.M[3][2] = zB;
    ProjMatrix.Matrix.M[3][3] = 1.0f;
    ScreenScale.x = w * 0.5f;
    ScreenScale.y = h * 0.5f;
    ScreenScale.z = zScale;
    ScreenScale.w = 0.0f;
    float tx = (cx + 2047.5f) - left * w / right;
    float ty = (cy + 2047.5f) - top * h / bottom;
    ScreenOffset.x = tx;
    ScreenOffset.y = ty;
    ScreenOffset.z = zCentre;
    ScreenOffset.w = 0.0f;
    float gw = 2048.0f - 2.0f * EA::Math::fAbs(cx);
    float gh = 2048.0f - 2.0f * EA::Math::fAbs(cy);
    float gx = w / gw;
    float gy = h / gh;
    GuardBandProjMatrix = t4Matrix::Identity;
    GuardBandProjMatrix.Matrix.M[0][0] = gx * px;
    GuardBandProjMatrix.Matrix.M[1][1] = gy * py;
    GuardBandProjMatrix.Matrix.M[2][2] = zA;
    GuardBandProjMatrix.Matrix.M[3][0] = -gx;
    GuardBandProjMatrix.Matrix.M[3][1] = -gy;
    GuardBandProjMatrix.Matrix.M[3][2] = zB;
    GuardBandProjMatrix.Matrix.M[3][3] = 1.0f;
    GuardBandScale.x = gw * 0.5f;
    GuardBandScale.y = gh * 0.5f;
    GuardBandScale.z = zScale;
    GuardBandScale.w = 0.0f;
    GuardBandOffset.x = tx;
    GuardBandOffset.y = ty;
    GuardBandOffset.z = zCentre;
    GuardBandOffset.w = 0.0f;
    SetScissorFromWindow(x, y, w, h);
    SortZRange = 40000.0f;
    SortZScale.x = 1023.0f;
    SortZScale.y = 0.0f;
    SortZScale.z = 0.0f;
    SortZScale.w = 1023.0f / 40000.0f;
}

// The screen transform (the view times ScreenMatrix) and the view products, then the defer manager's view state.
void cPS2GraphicsMan::ComputeNetMatrix()
{
    NetMatrixValid = 1;
    ScreenNetMatrix = *CurrentView * ScreenMatrix;
    ViewMatrix = *CurrentView;
    GuardBandMatrix = ViewMatrix * GuardBandProjMatrix;
    CurrentNetMatrix = ViewMatrix * ProjMatrix;
    mpDeferMan->SelectViewState(&ViewMatrix);
}

int cPS2GraphicsMan::GetOutCode(const t4Vector& pos)
{
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    t4Vector p = ScreenNetMatrix * pos;
    int code = 0;
    p.w = 1.0f / p.w;
    p.x *= p.w;
    p.y *= p.w;
    if (p.x < ScreenMin.x) {
        code |= 2;
    }
    if (ScreenMax.x < p.x) {
        code |= 1;
    }
    if (p.y < ScreenMin.y) {
        code |= 8;
    }
    if (ScreenMax.y < p.y) {
        code |= 4;
    }
    if (p.w < 0.0f) {
        code ^= 0x2F;
    } else {
        if (ScreenMin.z < p.z) {
            code |= 0x20;
        }
        if (p.z < ScreenMax.z) {
            code |= 0x10;
        }
    }
    return code;
}

// pos in whole screen pixels from the frame buffer's top left, with the depth clamped to 24 bits.
t4Vector cPS2GraphicsMan::GetScreenCoord(const t4Vector& pos)
{
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    t4Vector p = ProjectToScreen(pos);
    p.x = (float)(int)(p.x - (2048.0f - (float)(FrameWidth >> 1)));
    p.y = (float)(int)(p.y - (2048.0f - (float)(FrameHeight >> 1)));
    int depth = (int)p.z;
    p.z = (float)(depth < 0 ? 0 : depth > 0xFFFFFF ? 0xFFFFFF : depth);
    return p;
}

// 1 when the box is outside transform's view, 2 when it crosses its edge, 0 inside (VU0 micro subroutine 0x570).
int cPS2GraphicsMan::ClipBoundBox(const t4Vector& min, const t4Vector& max, const t4Matrix& transform)
{
    int vi1;
    int vi2;
    vu0Micro570(min, max, transform, vi1, vi2);
    if (vi2 == 0) {
        return vi1 != 0 ? 2 : 0;
    }
    return 1;
}

// v through CurrentNetMatrix, divided by w, then scaled by ScreenScale and moved by ScreenOffset (retail's VU0 code).
t4Vector cPS2GraphicsMan::ProjectToScreen(const t4Vector& v)
{
    t4Vector c = CurrentNetMatrix * v;
    float q = 1.0f / c.w;
    return t4Vector(c.x * q * ScreenScale.x + ScreenOffset.x, c.y * q * ScreenScale.y + ScreenOffset.y,
                    c.z * q * ScreenScale.z + ScreenOffset.z, c.w * q * ScreenScale.w + ScreenOffset.w);
}

t4Vector cPS2GraphicsMan::ProjectToClip(const t4Vector& v)
{
    return CurrentNetMatrix * v;
}

// ---- 2D drawing ------------------------------------------------------------------------------------------------

// A screen-facing sprite of size around position (retail: a GS SPRITE, skipped when both corners are outside the
// same side of the clip bounds).
void cPS2GraphicsMan::DrawSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0,
                                 const t2Vector& uv1, const tARGB& colour)
{
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    t4Vector centre = ScreenNetMatrix * position;
    float invw = 1.0f / centre.w;
    float halfX = ScreenMatrix.Matrix.M[0][0] * size.x;
    float halfY = ScreenMatrix.Matrix.M[1][1] * size.y;
    centre.x *= invw;
    centre.y *= invw;
    centre.w = invw;
    t4Vector half(halfX * invw, halfY * invw, 0.0f, 0.0f);
    t4Vector lo = centre - half;
    t4Vector hi = centre + half;
    int codeLo = 0;
    int codeHi = 0;
    {
        const t4Vector* v[2] = {&lo, &hi};
        int* codes[2] = {&codeLo, &codeHi};
        for (int i = 0; i < 2; i++) {
            int code = 0;
            if (v[i]->x < ScreenMin.x) code |= 2;
            if (ScreenMax.x < v[i]->x) code |= 1;
            if (v[i]->y < ScreenMin.y) code |= 8;
            if (ScreenMax.y < v[i]->y) code |= 4;
            if (v[i]->w < 0.0f) {
                code ^= 0x2F;
            } else {
                if (v[i]->z > ScreenMin.z) code |= 0x20;
                if (v[i]->z < ScreenMax.z) code |= 0x10;
            }
            *codes[i] = code;
        }
    }
    if (codeLo & codeHi) {
        return;
    }
    float rgba[4] = {(float)(int)(colour.R * 128.0f), (float)(int)(colour.G * 128.0f), (float)(int)(colour.B * 128.0f),
                     (float)(int)(colour.A * 128.0f)};
    Vertex* v = port::gfx::queue_draw(this, port::gfx::kTriangles, true, 6);
    SpriteVertices(v, (float)(int)lo.x, (float)(int)lo.y, (float)(int)hi.x, (float)(int)hi.y,
                   (float)(int)(hi.z * hi.w), uv0.x, uv0.y, uv1.x, uv1.y, rgba);
}

// A textured quad of size around position, turned by rotation in the view plane, drawn count times.
void cPS2GraphicsMan::DrawRotatedSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0,
                                        const t2Vector& uv1, const tARGB& colour, float rotation, int count)
{
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    float q = 1.0f;
    t4Vector centre = GetScreenCoord(position);
    float sine;
    float cosine;
    EA::Math::fSinCos(rotation, sine, cosine);
    const t4Matrix& m = *CurrentView;
    // The rotated axes: x and y through the first two columns of the view (retail's DrawRotatedSprite_rotate).
    t4Vector axisV(cosine, sine, 0.0f, 0.0f);
    t4Vector axisU(axisV.x * m.Matrix.M[0][0] + axisV.y * m.Matrix.M[0][1],
                   axisV.x * m.Matrix.M[1][0] + axisV.y * m.Matrix.M[1][1],
                   axisV.x * m.Matrix.M[2][0] + axisV.y * m.Matrix.M[2][1],
                   axisV.x * m.Matrix.M[3][0] + axisV.y * m.Matrix.M[3][1]);
    t4Vector perp(-axisV.y, axisV.x, axisV.z, axisV.w);
    axisV = t4Vector(perp.x * m.Matrix.M[0][0] + perp.y * m.Matrix.M[0][1],
                     perp.x * m.Matrix.M[1][0] + perp.y * m.Matrix.M[1][1],
                     perp.x * m.Matrix.M[2][0] + perp.y * m.Matrix.M[2][1],
                     perp.x * m.Matrix.M[3][0] + perp.y * m.Matrix.M[3][1]);
    t4Vector edgeU = position + axisU * size.x;
    t4Vector edgeV = position + axisV * size.y;
    edgeU.w = q;
    edgeV.w = q;
    t4Vector halfU = GetScreenCoord(edgeU) - centre;
    t4Vector halfV = GetScreenCoord(edgeV) - centre;
    t4Vector corners[4] = {centre - halfU - halfV, centre + halfU - halfV, centre - halfU + halfV,
                           centre + halfU + halfV};
    float offsetX = (float)((0x800 - (int)(FrameWidth >> 1)) << 4);
    float offsetY = (float)((0x800 - (int)(FrameHeight >> 1)) << 4);
    float z = (float)(int)centre.z;
    float st[4][2] = {{uv0.x, uv0.y}, {uv1.x, uv0.y}, {uv0.x, uv1.y}, {uv1.x, uv1.y}};
    for (int n = 0; n < count; n++) {
        Vertex* v = port::gfx::queue_draw(this, port::gfx::kTriangleStrip, true, 4);
        for (int i = 0; i < 4; i++) {
            port::gfx::gs_to_clip(offsetX + (float)(int)(corners[i].x * 16.0f), offsetY + (float)(int)(corners[i].y * 16.0f),
                                  z, v[i]);
            v[i].s = st[i][0];
            v[i].t = st[i][1];
            fill_colour(v[i], (float)(int)(colour.R * 128.0f), (float)(int)(colour.G * 128.0f),
                        (float)(int)(colour.B * 128.0f), (float)(int)(colour.A * 128.0f));
        }
    }
}

// Draws text at (x, y) on the plane at depth z as one GS sprite per glyph (retail's DrawString3D): an orthographic
// view maps the corners through the screen matrix directly; a perspective one projects each glyph's centre and
// sizes it by 1/w. The colour's RGB is scaled by 204 (brighter than 1.0), its alpha by 128.
template <class Char>
static void DrawString3DCommon(cPS2GraphicsMan* gm, cFont& font, float x, float y, const Char* text, float scaleX,
                               float scaleY, float scaleU, float scaleV, const tARGB& colour, float z)
{
    if (gm->NetMatrixValid == 0) {
        gm->ComputeNetMatrix();
    }
    int count = 0;
    for (const Char* p = text; *p; p++) {
        if (font.findChar(static_cast<int>(*p))) {
            count++;
        }
    }
    if (count == 0) {
        return;
    }
    float rgba[4] = {(float)(int)(colour.R * 204.0f), (float)(int)(colour.G * 204.0f), (float)(int)(colour.B * 204.0f),
                     (float)(int)(colour.A * 128.0f)};
    Vertex* out = port::gfx::queue_draw(gm, port::gfx::kTriangles, true, count * 6);
    const t4Matrix& screen = gm->ScreenMatrix;
    bool ortho = gm->ViewportStack[gm->mViewportStackIdx].Orthographic != 0;
    float depth = screen.Matrix.M[2][2] * z + screen.Matrix.M[3][2];
    for (; *text; text++) {
        const tGlyph* glyph = font.findChar(static_cast<int>(*text));
        if (!glyph) {
            continue;
        }
        float u0 = glyph->u * scaleU;
        float v0 = glyph->v * scaleV;
        float u1 = (glyph->u + glyph->width) * scaleU;
        float v1 = (glyph->v + glyph->height) * scaleV;
        float x0, y0, x1, y1, gz;
        if (ortho) {
            x0 = (x + glyph->xoffset * scaleX) * screen.Matrix.M[0][0] + screen.Matrix.M[3][0];
            y0 = (y + glyph->yoffset * scaleY) * screen.Matrix.M[1][1] + screen.Matrix.M[3][1];
            x1 = x0 + glyph->width * scaleX * screen.Matrix.M[0][0];
            y1 = y0 + glyph->height * scaleY * screen.Matrix.M[1][1];
            gz = (float)(int)depth;
        } else {
            float halfX = glyph->width * scaleX * 0.5f;
            float halfY = glyph->height * scaleY * 0.5f;
            t4Vector centre(x + glyph->xoffset * scaleX + halfX, y + glyph->yoffset * scaleY + halfY, z, 1.0f);
            t4Vector projected = gm->ScreenNetMatrix * centre;
            float inverseW = 1.0f / projected.w;
            projected.x *= inverseW;
            projected.y *= inverseW;
            float dx = screen.Matrix.M[0][0] * halfX * inverseW;
            float dy = screen.Matrix.M[1][1] * halfY * inverseW;
            x0 = projected.x - dx;
            y0 = projected.y - dy;
            x1 = projected.x + dx;
            y1 = projected.y + dy;
            gz = (float)(int)(projected.z * inverseW);
        }
        SpriteVertices(out, (float)(int)x0, (float)(int)y0, (float)(int)x1, (float)(int)y1, gz, u0, v0, u1, v1, rgba);
        out += 6;
        x += glyph->advance * scaleX;
    }
}

void cPS2GraphicsMan::DrawString3D(cFont& font, float x, float y, const char* str, float scaleX, float scaleY,
                                   float scaleU, float scaleV, const tARGB& colour, float z)
{
    // Retail reads the bytes unsigned.
    DrawString3DCommon(this, font, x, y, reinterpret_cast<const unsigned char*>(str), scaleX, scaleY, scaleU, scaleV,
                       colour, z);
}

void cPS2GraphicsMan::DrawString3D(cFont& font, float x, float y, const unsigned short* str, float scaleX, float scaleY,
                                   float scaleU, float scaleV, const tARGB& colour, float z)
{
    DrawString3DCommon(this, font, x, y, str, scaleX, scaleY, scaleU, scaleV, colour, z);
}

// Menu vertices (tBxVertex: uv, raw GS colour words, position) as a triangle strip through the menu VU1 program:
// the positions through the clip matrix, textured when the draw state has a texture.
static void QueueMenuStrip(cPS2GraphicsMan* gm, int numVertices, const tBxVertex* vertices)
{
    bool textured = gm->m_pCurrentDrawState->m_textureState.m_texid[0] >= 0;
    Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangleStrip, textured, numVertices);
    for (int i = 0; i < numVertices; i++) {
        port::gfx::clip_vertex(gm, vertices[i].p, v[i]);
        v[i].s = vertices[i].u;
        v[i].t = vertices[i].v;
        fill_colour(v[i], (float)vertices[i].r, (float)vertices[i].g, (float)vertices[i].b, (float)vertices[i].a);
    }
}

// Retail drew the strip in packets of at most 0x48 vertices overlapping by two (the same triangles).
void cPS2GraphicsMan::DrawMenuStrip(int numVertices, const tBxVertex* vertices, int unknown)
{
    m_pCurrentDrawState->Unknown0[0] = (m_pCurrentDrawState->Unknown0[0] & ~0x3C0) | 0xC0;
    m_pCurrentDrawState->UnknownC &= 0xC0000000;
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    if (numVertices >= 3) {
        QueueMenuStrip(this, numVertices, vertices);
    }
    m_pCurrentDrawState->Unknown0[0] &= ~0x3C0;
    m_pCurrentDrawState->UnknownC &= 0xC0000000;
}

// Starts a menu strip of numVertices vertices and returns where the caller writes them; EndMenuVertices queues it.
tBxVertex* cPS2GraphicsMan::BeginMenuVertices(int numVertices)
{
    m_pCurrentDrawState->Unknown0[0] = (m_pCurrentDrawState->Unknown0[0] & ~0x3C0) | 0xC0;
    m_pCurrentDrawState->UnknownC &= 0xC0000000;
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    if (numVertices < 0) {
        numVertices = 0;
    }
    sMenuVertices.assign(numVertices + 1, tBxVertex());
    // Non-zero while a strip is open, as retail's packet pointers were.
    mInPlaceTriListVifStart = reinterpret_cast<uint64_t*>(sMenuVertices.data());
    mInPlaceTriListVifSPR = reinterpret_cast<char*>(sMenuVertices.data() + numVertices);
    return sMenuVertices.data();
}

void cPS2GraphicsMan::EndMenuVertices()
{
    if (mInPlaceTriListVifStart) {
        int numVertices = (int)(reinterpret_cast<tBxVertex*>(mInPlaceTriListVifSPR) - reinterpret_cast<tBxVertex*>(mInPlaceTriListVifStart));
        if (numVertices >= 3) {
            QueueMenuStrip(this, numVertices, reinterpret_cast<tBxVertex*>(mInPlaceTriListVifStart));
        }
    }
    m_pCurrentDrawState->Unknown0[0] &= ~0x3C0;
    m_pCurrentDrawState->UnknownC &= 0xC0000000;
    mInPlaceTriListVifStart = 0;
    mInPlaceTriListVifSPR = 0;
}

// An indexed triangle list (cUIVector::render2D), the vertices moved by offset through the screen matrix (retail's
// GS triangles): textured (a texture is set) with their uvs and half their colour; untextured with the colour and
// half the alpha. Retail's textured loop wrote only numTriangles vertices of the 3 * numTriangles its GS tag
// declared (the untextured one writes them all); here both draw every triangle.
void cPS2GraphicsMan::RenderIndexedTriList(int numTriangles, int numVertices, const unsigned char* triangles,
                                           const t3Vector* positions, const t2Vector* uvs, const tARGB* colours,
                                           const t3Vector& offset)
{
    CurrentDrawState()->Unknown0[0] = (CurrentDrawState()->Unknown0[0] & ~0x3C0) | 0xC0;
    CurrentDrawState()->clearUnknownC();
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    if (numTriangles <= 0) {
        return;
    }
    bool textured = CurrentDrawState()->m_textureState.m_texid[0] >= 0;
    Vertex* v = port::gfx::queue_draw(this, port::gfx::kTriangles, textured, numTriangles * 3);
    for (int i = 0; i < numTriangles * 3; i++) {
        int index = triangles[i];
        t4Vector p(positions[index].x + offset.x, positions[index].y + offset.y, positions[index].z + offset.z, 1.0f);
        ScreenVertex(this, p, v[i]);
        const tARGB& c = colours[index];
        if (textured) {
            v[i].s = uvs ? uvs[index].x : 0.0f;
            v[i].t = uvs ? uvs[index].y : 0.0f;
            fill_colour(v[i], (float)(int)(c.R * 0.5f), (float)(int)(c.G * 0.5f), (float)(int)(c.B * 0.5f),
                        (float)(int)(c.A * 0.5f));
        } else {
            v[i].s = v[i].t = 0.0f;
            fill_colour(v[i], (float)(int)c.R, (float)(int)c.G, (float)(int)c.B, (float)(int)(c.A * 0.5f));
        }
    }
}

// The point between in and out (beyond the camera) where w is cut.
static Vertex LineCut(const Vertex& in, const Vertex& out, float cut)
{
    const float t = (in.w - cut) / (in.w - out.w);
    Vertex v = in;
    v.x += (out.x - in.x) * t;
    v.y += (out.y - in.y) * t;
    v.z += (out.z - in.z) * t;
    v.w = cut;
    v.s += (out.s - in.s) * t;
    v.t += (out.t - in.t) * t;
    v.r += (out.r - in.r) * t;
    v.g += (out.g - in.g) * t;
    v.b += (out.b - in.b) * t;
    v.a += (out.a - in.a) * t;
    return v;
}

// A line strip through the vertices' positions and the screen matrix (untextured, gouraud: retail's cLineBuilder
// primitive). A GS line is one pixel of the PS2's frame thick: as tall as a row where it runs mostly sideways, as
// wide as a column where it runs mostly up. The host's lines would be one pixel of a much larger picture, so each
// segment is two triangles of that thickness. Retail clipped the segments to the clip bounds itself; here only what
// is behind the camera has to go first, the rest is the GPU's work.
void cPS2GraphicsMan::RenderLineStrip(int numVertices, const tBxVertex* vertex, int unknown)
{
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    if (numVertices < 2) {
        return;
    }
    constexpr float kMinW = 1.0e-3f;
    const float columns = (float)FrameWidth, rows = (float)FrameHeight;
    Vertex* v = port::gfx::queue_draw(this, port::gfx::kTriangles, false, (numVertices - 1) * 6);
    Vertex last;
    for (int i = 0; i < numVertices; i++) {
        Vertex here;
        ScreenVertex(this, vertex[i].p, here);
        here.s = vertex[i].u;
        here.t = vertex[i].v;
        fill_colour(here, (float)vertex[i].r, (float)vertex[i].g, (float)vertex[i].b, (float)vertex[i].a);
        if (i > 0) {
            Vertex a = last, b = here;
            const bool hidden = a.w < kMinW && b.w < kMinW;
            if (hidden) {
                b = a; // a segment of no size
            } else if (a.w < kMinW) {
                a = LineCut(b, a, kMinW);
            } else if (b.w < kMinW) {
                b = LineCut(a, b, kMinW);
            }
            float offsetX = 0.0f, offsetY = 0.0f; // half a PS2 pixel in clip space (which is 2 wide), for w 1
            if (!hidden) {
                const float across = fabsf(b.x / b.w - a.x / a.w) * columns;
                const float down = fabsf(b.y / b.w - a.y / a.w) * rows;
                if (across >= down) {
                    offsetY = 1.0f / rows;
                } else {
                    offsetX = 1.0f / columns;
                }
            }
            Vertex corners[4] = {a, a, b, b};
            for (int k = 0; k < 4; k++) {
                const float side = k & 1 ? 1.0f : -1.0f;
                corners[k].x += offsetX * side * corners[k].w;
                corners[k].y += offsetY * side * corners[k].w;
            }
            static const int kOrder[6] = {0, 1, 2, 1, 2, 3};
            for (int k = 0; k < 6; k++) {
                *v++ = corners[kOrder[k]];
            }
        }
        last = here;
    }
}

// Retail ran a VU1 program that drew the cubic as a strip of count points; the base class draws the same curve as
// a line strip on the CPU.
void cPS2GraphicsMan::RenderSpline(const t4Matrix& matrix, const tARGB& colour, int count)
{
    cGraphicsMan::RenderSpline(matrix, colour, count);
}

// A debug sphere as a circle facing the camera (retail's code).
void cPS2GraphicsMan::DrawSphere(const t4Vector& center, float radius, const tARGB& colour, int detail)
{
    t4Matrix view = GetView();
    t4Vector viewCentre = view * center;
    if (3000.0f < viewCentre.z) {
        return;
    }
    int step;
    if (detail > 0) {
        step = detail;
    } else if (2000.0f < viewCentre.z) {
        step = 4;
    } else if (750.0f < viewCentre.z) {
        step = 2;
    } else {
        step = 1;
    }
    static const float circle[16][2] = {
        {0.0f, 1.0f},    {0.38f, 0.92f},   {0.71f, 0.71f},   {0.92f, 0.38f},   {1.0f, 0.0f},    {0.92f, -0.38f},
        {0.71f, -0.71f}, {0.38f, -0.92f},  {0.0f, -1.0f},    {-0.38f, -0.92f}, {-0.71f, -0.71f}, {-0.92f, -0.38f},
        {-1.0f, 0.0f},   {-0.92f, 0.38f},  {-0.71f, 0.71f},  {-0.38f, 0.92f},
    };
    m_pCurrentDrawState->m_textureState.m_texid[0] = -1;
    m_pCurrentDrawState->blendMode(1);
    PushView();
    IdentityView();
    tBxVertex vertices[17];
    int i = 0;
    // Every step-th point round the circle, then the first again to close it.
    for (int k = 0; k <= 16; k += step) {
        int c = k < 16 ? k : 0;
        vertices[i].r = (int)(colour.R * 128.0f);
        vertices[i].g = (int)(colour.G * 128.0f);
        vertices[i].b = (int)(colour.B * 128.0f);
        vertices[i].a = (int)(colour.A * 128.0f);
        vertices[i].u = vertices[i].v = 0.0f;
        vertices[i].p = viewCentre + t4Vector(circle[c][0], circle[c][1], 0.0f, 0.0f) * radius;
        i++;
        if (k < 16 && k + step > 16) {
            k = 16 - step; // the closing point next
        }
    }
    RenderLineStrip(i, vertices, 0);
    m_pCurrentDrawState->blendMode(1);
    PopView();
}

// ---- the frame ------------------------------------------------------------------------------------------------

void port_queue_fullscreen_passes(cPS2GraphicsMan* gm); // graphics_3d.cpp

// Ends the frame: draws what was queued (in the defer manager's order) into the frame buffer and flips, then
// resets the draw state and the defer manager's per-frame tables for the next frame. Retail handed the DMA chain
// to the render thread here and flipped when the GS had drawn it.
void cPS2GraphicsMan::DrawFrame()
{
    static_cast<cGraphicsMan*>(this)->SetViewportWindow(tRect(0.0f, 0.0f, GetScreenWidth(), GetScreenHeight()), true);
    RestoreFrameLock();
    port_queue_fullscreen_passes(this);
    port::gfx::execute_frame(mTexMan);
    FlipDisplayBuffers(true, false);
    SetDefaultDrawState();
    // cPS2DeferManager::Clear's per-frame part (the scratchpad and hash tables don't exist natively).
    cPS2DeferManager* deferMan = mpDeferMan;
    deferMan->mNumSubmitDMA = 0xA28;
    deferMan->mCurViewState = -1;
    deferMan->mActivePortIndex = -1;
    deferMan->mNumViewStates = 0;
    deferMan->mNumPorts = 0;
    mTexMan->func_003673D0();
    static_cast<cGraphicsMan*>(this)->SetViewportWindow(tRect(0.0f, 0.0f, GetScreenWidth(), GetScreenHeight()), true);
}

// Flips the display and frame buffers (retail's buffer bookkeeping, then the port's flip): with the filter on (the
// default) the frame is copied to the displayed picture through the RGB scale times the filter brightness; with it
// off the buffers swap, unless the flip is skipped. Then the frame buffer is cleared to the clear colour.
void cPS2GraphicsMan::FlipDisplayBuffers(bool enable1, bool waitVsync)
{
    int count = ++m_iRenderFrame;
    bool skip = mSkipNextPageFlip;
    if (mSkipNextPageFlip) {
        mSkipNextPageFlip = false;
    } else if (FilterEnabled == 0 && (count & 1) == 0) {
        FrameBufferPage = DisplayBufferBase;
        DisplayBufferAddress = FrameBufferBase;
    } else {
        FrameBufferPage = FrameBufferBase;
        DisplayBufferAddress = DisplayBufferBase;
    }
    if (!sFlipPresents) {
        return;
    }
    float scale[3];
    for (int i = 0; i < 3; i++) {
        int c = bracket(0, static_cast<int>(static_cast<float>(RGBScale[i]) * FilterBrightness), 0xFF);
        scale[i] = c / 128.0f;
    }
    port::gfx::flip(scale, FilterEnabled != 0, skip, ScreenClearColour);
}

// ---- textures --------------------------------------------------------------------------------------------------

void cPS2GraphicsMan::InitTextures(int memType)
{
    MEM_fill(TextureUsedSaved, 0, sizeof(TextureUsedSaved));
    mTexMan->SetTextureMemType(memType);
}

void cPS2GraphicsMan::PlatformUploadTextures()
{
    MEM_copy(TextureUsed, TextureUsedSaved, sizeof(TextureUsed));
}

void cPS2GraphicsMan::PlatformPurgeTextures()
{
    for (int i = 0; i < 2000; i++) {
        if (TextureUsed[i]) {
            RemoveTexture(i);
        }
    }
}

void cPS2GraphicsMan::SetTextureMemType(int memType)
{
    mTexMan->SetTextureMemType(memType);
}

// The texel and palette formats of a shape (retail's AddTexture/SetNewTextureData switch): 4- and 8-bit shapes
// take their palette from the palette shape after them; bit 0x2000 marks pixels already swizzled for the GS.
static void ShapeFormats(const SHAPE* shape, int& texelFormat, int& clutFormat, const char*& clut)
{
    texelFormat = 0;
    clutFormat = 0;
    clut = 0;
    switch (static_cast<unsigned int>(*reinterpret_cast<const unsigned char*>(shape))) {
    case 1:
    case 2: {
        bool four = *reinterpret_cast<const unsigned char*>(shape) == 1;
        int next = shape->Unknown00 >> 8;
        const SHAPE* palette = next ? reinterpret_cast<const SHAPE*>(reinterpret_cast<const char*>(shape) + next) : 0;
        if (four) {
            texelFormat = (shape->Unknown0C & 0x2000) ? 0xC : 0xB;
        } else {
            texelFormat = (shape->Unknown0C & 0x2000) ? 0xA : 0x9;
        }
        clutFormat = 1;
        if (!palette) {
            PORT_LOGW("renderer: a %d-bit shape has no palette", four ? 4 : 8);
            break;
        }
        if (palette->Unknown0C & 0x1000) {
            clut = reinterpret_cast<const char*>(palette) + *reinterpret_cast<const int*>(palette + 1);
        } else {
            clut = reinterpret_cast<const char*>(palette + 1);
        }
        break;
    }
    case 3:
        texelFormat = 2;
        break;
    case 5:
        texelFormat = 0;
        break;
    }
}

// Makes a texture from a shape. A shape with mipmaps and a mip distance gets its LOD K from that distance.
int cPS2GraphicsMan::AddTexture(const SHAPE* shape, const char* name, eGMTexLockType lockType, bool flag, int index)
{
    int texelFormat;
    int clutFormat;
    const char* clut;
    ShapeFormats(shape, texelFormat, clutFormat, clut);
    int id = AddTexture(static_cast<const char*>(INLINESHAPE_data(shape)), name, shape->width, shape->height,
                        shape->Unknown0C >> 28, texelFormat, clutFormat, clut, lockType, flag, index);
    if (id >= 0 && (shape->Unknown0C & 0xF0000000) && *reinterpret_cast<const short*>(shape->Unknown08) != 0) {
        float distance = *reinterpret_cast<const short*>(shape->Unknown08) * (1.0f / 16384.0f);
        int k = static_cast<int>(-(::log(240.0f / distance) * 1.4426950408889634) * 16.0);
        k = bracket(-0x7FF, k, -0x87);
        SetTextureFilter(id, 5, 1, 0, k);
    }
    return id;
}

int cPS2GraphicsMan::AddTexture(const char* data, const char* name, unsigned int width, unsigned int height,
                                unsigned int unknown, int texelFormat, int clutFormat, const char* clut,
                                eGMTexLockType lockType, bool flag, int index)
{
    int id = mTexMan->AddTexture(data, name, width, height, unknown, static_cast<eGMTexelFormat>(texelFormat),
                                  static_cast<eGMClutFormat>(clutFormat), clut, lockType, flag, index);
    if (id >= 0 && id < 16000) {
        TextureUsedSaved[id] = 1;
        port::gfx::texture_added(id, static_cast<int>(width), static_cast<int>(height));
    }
    return id;
}

void cPS2GraphicsMan::RemoveTexture(int textureId)
{
    if (textureId < 0 || textureId >= 16000 || !mTexMan->m_pTexInfo[textureId].pTexInfo) {
        return;
    }
    mTexMan->RemoveTexture(textureId);
    TextureUsed[textureId] = 0;
    port::gfx::texture_removed(textureId);
    port::gfx::remove_shadow_square(textureId);
}

bool cPS2GraphicsMan::IsValidTexture(int textureId)
{
    return mTexMan->IsValidTexture(textureId);
}

void cPS2GraphicsMan::SetTextureFunction(int textureId, int value)
{
    mTexMan->SetTextureFunction(textureId, value);
}

void cPS2GraphicsMan::SetTextureFilter(int textureId, int mmin, int mmag, int l, int k)
{
    if (textureId < 0) {
        return;
    }
    mTexMan->SetTextureFilter(textureId, mmin, mmag, l, k);
}

// Replaces a texture's pixels with a shape's; a refpacked shape is unpacked into a temporary copy first.
void cPS2GraphicsMan::SetNewTextureData(int textureId, const SHAPE* shape, bool copy)
{
    int texelFormat;
    int clutFormat;
    const char* clut;
    ShapeFormats(shape, texelFormat, clutFormat, clut);
    bool unpacked = false;
    SHAPE* buffer = 0;
    const unsigned char* packed = reinterpret_cast<const unsigned char*>(shape + 1);
    const char* data;
    if (packed[0] == 0x10 && packed[1] == 0xFB) {
        int size = (packed[2] << 16) | (packed[3] << 8) | packed[4];
        unpacked = true;
        buffer = reinterpret_cast<SHAPE*>(new (kOnlineClear) char[size + 0x10]);
        memmove(buffer, shape, 0x10);
        onlineUnpack(packed, 0x7FFFFFFF, buffer + 1, size); // ONLINE: TODO(verifier): the shape's own size
        *reinterpret_cast<unsigned char*>(buffer) &= 0x7F;
        if (buffer->Unknown0C & 0x1000) {
            data = reinterpret_cast<const char*>(buffer) + *reinterpret_cast<const int*>(buffer + 1);
        } else {
            data = reinterpret_cast<const char*>(buffer + 1);
        }
    } else {
        data = static_cast<const char*>(INLINESHAPE_data(shape));
    }
    // PORT: an unpacked shape is always copied in. Its buffer is freed below, and natively the texture is decoded
    // from its data at the next frame (retail uploaded it at the next frame too, so a caller passing copy = false
    // with packed data read freed memory there as well).
    SetNewTextureData(textureId, data, shape->width, shape->height, shape->Unknown0C >> 28, texelFormat, clutFormat,
                      clut, copy || unpacked);
    if (unpacked) {
        MEM_free(buffer);
    }
}

// The texture manager copies the pixels in when asked to (otherwise the texture keeps reading the data it was made
// from); either way the texture is redrawn from its data at the next frame.
void cPS2GraphicsMan::SetNewTextureData(int textureId, const char* data, unsigned int width, unsigned int height,
                                        unsigned int depth, int texelFormat, int clutFormat, const char* clut,
                                        bool copy)
{
    if (textureId < 0 || textureId >= 16000 || !mTexMan->m_pTexInfo[textureId].pTexInfo) {
        return;
    }
    mTexMan->SetNewTextureData(textureId, data, width, height, depth, static_cast<eGMTexelFormat>(texelFormat),
                                static_cast<eGMClutFormat>(clutFormat), clut, copy);
    port::gfx::texture_changed(textureId);
}

unsigned int cPS2GraphicsMan::GetTextureWidth(int textureId)
{
    tPS2TexInfo* info = textureId >= 0 && textureId < 16000 ? mTexMan->m_pTexInfo[textureId].pTexInfo : 0;
    return info ? 1u << info->mTex0.TW : 0;
}

unsigned int cPS2GraphicsMan::GetTextureHeight(int textureId)
{
    tPS2TexInfo* info = textureId >= 0 && textureId < 16000 ? mTexMan->m_pTexInfo[textureId].pTexInfo : 0;
    return info ? 1u << info->mTex0.TH : 0;
}

// A texture that is drawn into (screen grabs, shadows): it has no pixels of its own.
int cPS2GraphicsMan::AddLockedFrameTexture(int width, int height, int texelFormat)
{
    int id = mTexMan->AddLockedFrameTexture(width, height, static_cast<eGMTexelFormat>(texelFormat));
    if (id >= 0 && id < 16000) {
        port::gfx::texture_added(id, width, height);
    }
    return id;
}

void cPS2GraphicsMan::CreateScreenGrabTexture(tScreenGrabHandle& handle, unsigned int width, unsigned int height)
{
    handle.mTextureId = AddLockedFrameTexture(width, height, 0);
}

void cPS2GraphicsMan::RemoveScreenGrabTexture(tScreenGrabHandle& handle)
{
    if (handle.mTextureId != -1) {
        mTexMan->UnlockTexture(handle.mTextureId);
        RemoveTexture(handle.mTextureId);
        handle.mTextureId = -1;
    }
}

// Copies the displayed picture (the last frame shown) into the screen grab texture, scaled to its size, then skips
// the next page flip (as retail; with the filter on, the default, a skipped flip still shows the new frame).
void cPS2GraphicsMan::TakeScreenGrab(const tScreenGrabHandle& handle)
{
    if (handle.mTextureId < 0) {
        return;
    }
    port::gfx::add_screen_grab(handle.mTextureId);
    SkipNextPageFlip();
}

// Later drawing goes into the texture until RestoreFrameLock. flag is unused on the PS2.
bool cPS2GraphicsMan::LockFrameToTexture(int textureId, bool flag)
{
    tPS2TexInfo* info = textureId >= 0 && textureId < 16000 ? mTexMan->m_pTexInfo[textureId].pTexInfo : 0;
    if (!info) {
        return true;
    }
    port::gfx::set_target(textureId, 1 << info->mTex0.TW, 1 << info->mTex0.TH);
    return true;
}

bool cPS2GraphicsMan::RestoreFrameLock()
{
    port::gfx::finish_shadow(this);
    port::gfx::set_target(-1, 0, 0);
    return false;
}

// Fills a locked texture with a colour, leaving a one-pixel border (retail's clear sprite and scissor).
void cPS2GraphicsMan::ShadowClearLockTexture(int textureId, const tARGB& colour)
{
    float rgba[4] = {(float)(int)(colour.R * 128.0f), (float)(int)(colour.G * 128.0f), (float)(int)(colour.B * 128.0f),
                     (float)(int)(colour.A * 128.0f)};
    port::gfx::add_clear(textureId, rgba);
    port::gfx::remove_shadow_square(textureId);
}

// A texel of a texture read on the CPU (retail's code): 32-bit textures and the swizzled 8- and 4-bit ones, blended
// bilinearly; filter is ignored, other formats read as 0x7FFFFFFF. A missing texture gives opaque yellow.
tARGB cPS2GraphicsMan::GetTexel(unsigned int texture, float u, float v, eGMFilterMode filter)
{
    tPS2TexInfo* info = texture < 16000 ? mTexMan->m_pTexInfo[texture].pTexInfo : 0;
    if (info == 0 || info->mData == 0) {
        return tARGB(1.0f, 1.0f, 0.0f, 1.0f);
    }
    u -= static_cast<int>(u);
    v -= static_cast<int>(v);
    int tw = 1 << info->mTex0.TW;
    int th = 1 << info->mTex0.TH;
    u *= tw;
    v *= th;
    void* data = info->mData;
    float u0 = bracket(0.0f, u - 0.5f, (float)tw);
    float u1 = bracket(0.0f, u + 0.5f, (float)tw);
    float v0 = bracket(0.0f, v - 0.5f, (float)th);
    float v1 = bracket(0.0f, v + 0.5f, (float)th);
    int coords[4];
    coords[0] = bracket(0, static_cast<int>(u0), tw);
    coords[1] = bracket(0, static_cast<int>(u1), tw);
    coords[2] = bracket(0, static_cast<int>(v0), th);
    coords[3] = bracket(0, static_cast<int>(v1), th);
    int colour = 0x7FFFFFFF;
    t4Vector samples[4];
    for (int i = 0; i < 4; i++) {
        int x = coords[i >> 1];
        int y = coords[(i & 1) + 2];
        if (info->Unknown0C == 0) {
            int at = y * tw + x;
            if (at * 4 < info->mDataSize) {
                colour = static_cast<int*>(data)[at];
            }
        } else if (info->Unknown0C == 10 && info->mClut) {
            int y2 = y & 2;
            int y4 = y & 4;
            int yy = ((y >> 6) << 5) + (((y & 0x3C) >> 1) + (y & 1));
            int x8 = x & 8;
            int xx = ((x >> 7) << 6) + (((x & 0x70) >> 1) + (((x & 7) ^ (y2 << 1)) ^ y4));
            int bit = (((yy * tw) / 2 + xx) << 5) + ((x8 << 1) + (y2 << 2));
            if ((bit >> 3) < info->mDataSize) {
                unsigned int index = static_cast<unsigned char*>(data)[bit >> 3];
                index = (index & 7) | ((index & 8) << 1) | ((index & 0x10) >> 1) | (index & 0xE0);
                colour = static_cast<int*>(info->mClut)[index];
            }
        } else if (info->Unknown0C == 12 && info->mClut) {
            int y2 = y & 2;
            int y4 = y & 4;
            int y70 = y & 0x70;
            int yy = ((y >> 7) << 5) + ((((x & 0x60) >> 2) + ((y & 0xC) >> 1)) + (y & 1));
            int x18 = x & 0x18;
            int xx = ((x >> 7) << 6) + ((y70 >> 1) + (((x & 7) ^ (y2 << 1)) ^ y4));
            int bit = (((yy * tw) / 2 + xx) << 5) + (x18 + (y2 << 1));
            if ((bit >> 3) < info->mDataSize) {
                unsigned int index = static_cast<unsigned char*>(data)[bit >> 3];
                index = (bit & 4) ? index >> 4 : index & 0xF;
                colour = static_cast<int*>(info->mClut)[index];
            }
        }
        samples[i].w = static_cast<int>(static_cast<unsigned int>(colour) >> 24);
        samples[i].x = (colour >> 16) & 0xFF;
        samples[i].y = (colour >> 8) & 0xFF;
        samples[i].z = colour & 0xFF;
    }
    float fracU = u0 - static_cast<int>(u0);
    float fracV = v0 - static_cast<int>(v0);
    samples[0] = samples[0] * ((1.0f - fracU) * (1.0f - fracV)) + samples[1] * ((1.0f - fracU) * fracV) +
                 samples[2] * (fracU * (1.0f - fracV)) + samples[3] * (fracU * fracV);
    return tARGB(samples[0].w * (1.0f / 255.0f), samples[0].z * (1.0f / 255.0f), samples[0].y * (1.0f / 255.0f),
                 samples[0].x * (1.0f / 255.0f));
}

void port::gfx::irradiance_at(const float (*r)[4], const t4Vector& normal, float out[4])
{
    _mm_storeu_ps(out, port::gfx::irradiance_lanes(r, _mm_setr_ps(normal.x, normal.y, normal.z, 0.0f)));
}

float port::gfx::irradiance_colour(float value)
{
    float v = value * 256.0f;
    return v < 0.0f ? 0.0f : v > 255.0f ? 255.0f : v;
}

namespace {
std::unordered_map<int, port::gfx::ShadowSquare> g_shadowSquares;
}

void port::gfx::set_shadow_square(int textureId, const ShadowSquare& square)
{
    g_shadowSquares[textureId] = square;
}

void port::gfx::remove_shadow_square(int textureId)
{
    g_shadowSquares.erase(textureId);
}

bool port::gfx::get_shadow_square(int textureId, ShadowSquare& square)
{
    auto it = g_shadowSquares.find(textureId);
    if (it == g_shadowSquares.end()) return false;
    square = it->second;
    return true;
}

} // namespace ssx::online::ssx3::game
