// cPS2GraphicsMan, natively: the decomp's render/ps2graphicsman.cpp (left out of the build) with what drove the
// hardware taken out, as SSX 3's port does (games/ssx3/port/game/graphics_man.cpp). What stays as the decomp has it:
// the viewports, views, projection and clip matrices, the display modes and their bookkeeping, the draw state stack,
// the texture, draw state and patch managers, the node lists. What changes (each marked PORT):
// - Init doesn't reset DMA, the VIFs or the GS, and starts no render thread or interrupt handlers;
// - ApplyDisplayMode doesn't reset the GS; FlipDisplayBuffers, UploadImage, WaitVSync and the like touch nothing;
// - DrawFrame hands the host the frame itself. The draws still write their PS2 packets (into memory nothing reads);
//   turning them into host commands is the next part of step 2 (docs/plans/tricky-port.md).
#include "graphics_native.h"
#include "common.h"
#include "gamevecdelete.h"
#include "bx/appman.h"
#include "util/menu.h"
#include "render/ps2graphicsman.h"
#include "ai/aimanager.h"
#include "main/game.h"
#include "ai/boardermodel.h"
#include "eeasm.h"
#include "render/graphicsman.h"
#include "render/bxps2tex.h"
#include "render/ps2drawstateman.h"
#include "eekernel.h"
#include "realmem.h"
#include "refpack.h"
#include "render/ps2intc.h"
#include "render/font.h"
#include "math/eamath.h"
#include "math/vu0micro.h"
#include "render/dmautil.h"
#include "render/ps2bezierman.h"
#include "render/charmodel.h"
#include "object/counternode.h"
#include "math.h"
#include "string.h"
#include "memmove.h"
#include "eedmac.h"
#include "libgraph.h"
#include "libdev.h"
#include "libdma.h"
#include <stdio.h>

// The VU1 programs' entry points (micro memory addresses; the MSCAL immediate is the address / 8).
extern char D_0[];   // the particles
extern char D_70[];  // the matrix upload
extern char D_130[]; // a grid mesh's first chunk
extern char D_1E0[]; // a grid mesh's other chunks
extern char D_4B0[]; // a rider's mesh with morph targets
extern char D_5E0[]; // the menu strip

// The bit pattern of a float (SSX 3's name and body, from fog.cpp).
static inline int floatBits(float value)
{
    union {
        float Float;
        int Int;
    } bits;
    bits.Float = value;
    return bits.Int;
}

// Descriptive name: what SetVu1Program does, inlined. Sets the command (and its packet) the draw state manager runs
// next.
static inline void setCommand(tDrawState* state, bool& dirty, int command, unsigned long long* packet)
{
    if (state->Unknown10 != command || state->Unknown00 != packet) {
        dirty = true;
        state->Unknown10 = command;
        state->Unknown00 = packet;
    }
}

// Descriptive name: copies count quadwords into the packet.
static inline void copyQuadwords(unsigned long long*& packet, const unsigned long long* source, int count)
{
    while (count--) {
        *packet++ = *source++;
        *packet++ = *source++;
    }
}

void fSinCos(float angle, float* sine, float* cosine); // the sine and cosine of an angle

// Descriptive name: turns matrix by angle about axis (what SSX 3's t4Matrix::rotate does).
static inline void rotateMatrix(t4Matrix& matrix, const t4Vector& axis, float angle)
{
    t4Matrix rotation;
    float s;
    float c;
    fSinCos(angle, &s, &c);
    float t = 1.0f - c;
    float tx = t * axis.Vector.X;
    float ty = t * axis.Vector.Y;
    float tz = t * axis.Vector.Z;
    float sx = s * axis.Vector.X;
    float sy = s * axis.Vector.Y;
    float sz = s * axis.Vector.Z;
    rotation.Rows[0].Vector.X = tx * axis.Vector.X + c;
    rotation.Rows[1].Vector.X = tx * axis.Vector.Y + sz;
    rotation.Rows[2].Vector.X = tx * axis.Vector.Z - sy;
    rotation.Rows[3].Vector.X = 0.0f;
    rotation.Rows[0].Vector.Y = ty * axis.Vector.X - sz;
    rotation.Rows[1].Vector.Y = ty * axis.Vector.Y + c;
    rotation.Rows[2].Vector.Y = ty * axis.Vector.Z + sx;
    rotation.Rows[3].Vector.Y = 0.0f;
    rotation.Rows[0].Vector.Z = tz * axis.Vector.X + sy;
    rotation.Rows[1].Vector.Z = tz * axis.Vector.Y - sx;
    rotation.Rows[2].Vector.Z = tz * axis.Vector.Z + c;
    rotation.Rows[3].Vector.Z = 0.0f;
    rotation.Rows[0].Vector.W = 0.0f;
    rotation.Rows[1].Vector.W = 0.0f;
    rotation.Rows[2].Vector.W = 0.0f;
    rotation.Rows[3].Vector.W = 1.0f;
    matrix *= rotation;
}

// The PS2 build always makes the PS2 light manager.
cLightMan* cLightMan::construct()
{
    return new ("PS2LightMan", 0) cPS2LightMan;
}

// The PS2 build always makes the PS2 graphics manager.
cPS2GraphicsMan* cGraphicsMan::construct()
{
    return new ("PS2GraphicsMan", 0) cPS2GraphicsMan;
}

cGraphicsMan::~cGraphicsMan()
{
}

// Sets the renderer up: the DMA/VIF/VU/GS reset, the packet buffers, the render thread with its semaphores and the GS
// and DMA channel 1 interrupt handlers, the display modes, the texture, draw state and patch managers, then the default
// dither, clear colour, brightness, display format and mode.
void cPS2GraphicsMan::Init()
{
    char* mats = new ("blendedmats", 0) char[0x4010];
    BlendedMats = ps2_ptr_cast<t4Matrix*>((ps2_ptr_cast<int>(mats) + 0xF) & ~0xF);
    CurrentView = ViewStack;
    mViewStackIdx = 0;
    mViewportStackIdx = 0;
    ViewportStack[0].ZBias = 0.0f;
    mCurrentDrawState = DrawStateStack;
    mCurrentDrawState->setDefaults();
    mDrawStateDirty = true;
    mDrawStateDirty2 = 1;
    mDrawStateDepth = 0;
    CurrentDisplayMode = -1;
    NetMatrixValid = 0;

    char* vif = new ("VifBuff", 0) char[0x198F80 * 2 + 0x40];
    VifBuffMem = vif;
    CurrentVifBuf = 0;
    VifBuffBase = (ps2_ptr_cast<unsigned int>(vif) + 0x7F) & ~0x7F;
    VifBuff = ps2_ptr_cast<unsigned long long*>(VifBuffBase);
    VifPtr = ps2_ptr_cast<unsigned long long*>(VifBuffBase);
    ActiveVifHead = ps2_ptr_cast<unsigned long long*>(new ("Lens VifBuff", 0) char[0x8000]);
    SetLensFXCallBack(0, 0);

    KickState = 0;
    VifBufState[0] = VIFBUF_FREE;
    VifBufState[1] = VIFBUF_FREE;
    ActiveVifBuf = -1;
    ReadyVifBuf = 1;
    MinFlipWait = 1;
    FlipWaitCount = 0;
    // PORT: no render thread or interrupt handlers: DrawFrame hands the frame on itself.
    EnumerateDisplayModes();
    mTexMan = new ("TEX MAN", 0) cPS2TexMan;
    mTexMan->Init();
    mDrawStateMan = new ("REND MAN", 0) cPS2DrawStateMan;
    mDrawStateMan->Init();
    mBezierMan = new ("BEZ MAN", 0) cPS2BezierMan;
    mBezierMan->Init();
    SetDefaultDrawState();
    DitherEnable = 1;
    long long dither[16] = {0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2};
    SetDitherMatrix(dither);
    SetScreenClearColour(tRGB(0.0f, 0.0f, 0.0f));
    FilterEnabled = true;
    FilterBrightness = 1.0f;
    SetRGBScale(tRGB(1.0f, 1.0f, 1.0f));
    SetScreenBrightness(0.0f);
    SetTVDisplayFormat(GM_FULLSCREEN);
    Unknown640 = kUnknown640_1;
    SetDisplayMode(512, 448, 24, 24);
    mShinyBoarder = 0;
    InitNodeLists();
}

void cPS2GraphicsMan::Purge()
{
    delete[] BlendedMats;
    mTexMan->Purge();
    delete mTexMan;
    mDrawStateMan->Purge();
    delete mDrawStateMan;
}

int cPS2GraphicsMan::GetDisplayMode(int width, int height, int colourBits, int zBits)
{
    tDisplayMode* displayModes = DisplayModes;
    for (int i = 0; i < NumDisplayModes; i++) {
        if (displayModes[i].FrameWidth != width || displayModes[i].FrameHeight != height) {
            continue;
        }
        int colourMatches = 0;
        int zMatches = 0;
        switch (colourBits) {
        case 24:
            if (displayModes[i].FramePSM == 1) {
                colourMatches = 1;
            }
            break;
        case 32:
            if (displayModes[i].FramePSM == 0) {
                colourMatches = 1;
            }
            break;
        }
        if (zBits == 24 && displayModes[i].ZPSM == 0x31) {
            zMatches = 1;
        }
        if (colourMatches == 0 || zMatches == 0) {
            continue;
        }
        return i;
    }
    return -1;
}

int cPS2GraphicsMan::SetDisplayMode(int width, int height, int colourBits, int zBits)
{
    int mode = GetDisplayMode(width, height, colourBits, zBits);
    if (mode >= 0) {
        return SetDisplayMode(mode);
    }
    return 0;
}

bool cPS2GraphicsMan::SetDisplayMode(int mode)
{
    if (CurrentDisplayMode == mode) {
        return true;
    }
    ApplyDisplayMode(DisplayModes[mode].FrameWidth, DisplayModes[mode].FrameHeight, DisplayModes[mode].FramePSM,
                     DisplayModes[mode].ZPSM, 0, DisplayModes[mode].Unknown90 != 0, 0);
    CurrentDisplayMode = mode;
    UploadTextures();
    return true;
}

void cPS2GraphicsMan::GetViewportPerspective(float& fov, float& nearZ, float& farZ)
{
    tViewportEntry* viewport = &ViewportStack[mViewportStackIdx];
    fov = viewport->FOV;
    nearZ = viewport->NearZ;
    farZ = viewport->FarZ;
}

// Descriptive name: the depth range of a z buffer format (0x31 is 24 bit, the others 16) and the scale and offset that
// put clip space's z on it. SetViewportOrthographic asks twice, for the range and then for the other two.
static inline void ZBufferRange(int format, float& range, float& scale, float& centre)
{
    if (format == 0x31) {
        range = 16777215.0f;
        scale = -8388486.0f;
        centre = 8388486.0f;
    } else {
        range = 65535.0f;
        scale = -32767.5f;
        centre = 32767.5f;
    }
}

// Sets a perspective projection for the top viewport: the matrices to clip space, guard band and GS coordinates, the
// scissor and the sort key's range. The near plane is kept away from the camera, further while the race is set up.
void cPS2GraphicsMan::SetViewportPerspective(float fov, float nearZ, float farZ)
{
    tViewportEntry* viewport = &ViewportStack[mViewportStackIdx];
    viewport->Projection = PROJECTION_PERSPECTIVE;
    cGame* game = cAppMan::TheAppMan->Game;
    if (game && game->AI->CurrentAIState == AIS_PreRace) {
        nearZ = nearZ < 100.0f ? 100.0f : nearZ;
    } else if (cAppMan::TheAppMan->FE3D) {
        nearZ = 10.0f;
    } else {
        nearZ = nearZ < 10.0f ? 10.0f : nearZ;
    }
    viewport->NearZ = nearZ;
    viewport->FarZ = farZ;
    viewport->FOV = fov;
    float x = ViewportStack[mViewportStackIdx].WindowX;
    float y = ViewportStack[mViewportStackIdx].WindowY;
    float w = ViewportStack[mViewportStackIdx].WindowW;
    float h = ViewportStack[mViewportStackIdx].WindowH;
    float aspect;
    float zScale;
    float zCentre;
    float zMax;
    ZBufferRange(mZPSM, zMax, zScale, zCentre);
    CurrentFarZ = farZ;
    CurrentFOV = fov;
    unsigned int screenHeight = GetScreenHeight();
    unsigned int screenWidth = GetScreenWidth();
    aspect = static_cast<float>(screenHeight) * 1.3333334f / static_cast<float>(screenWidth);
    float s;
    float c;
    fSinCos(fov, &s, &c);
    float sx = w * 0.5f / (s / c);
    float sy = sx * aspect;
    int format = mTVDisplayFormat.mDisplayFormat;
    if (format < 3) {
        if (format >= 0) {
            sx *= mTVDisplayFormat.mfXAspectAdjust;
            sy *= mTVDisplayFormat.mfYAspectAdjust;
        }
    }
    float offX = 32768.0f - static_cast<float>(GetScreenWidth() * 8);
    float offY = 32768.0f - static_cast<float>(GetScreenHeight() * 8);
    float zz = -zMax * nearZ / (farZ - nearZ);
    ScreenMatrix.Rows[0].x() = sx * 16.0f;
    ScreenMatrix.Rows[1].x() = 0.0f;
    ScreenMatrix.Rows[2].x() = (w * 0.5f + x) * 16.0f + offX;
    ScreenMatrix.Rows[3].x() = 0.0f;
    ScreenMatrix.Rows[0].y() = 0.0f;
    ScreenMatrix.Rows[1].y() = -sy * 16.0f;
    ScreenMatrix.Rows[2].y() = (h * 0.5f + y) * 16.0f + offY;
    ScreenMatrix.Rows[3].y() = 0.0f;
    ScreenMatrix.Rows[0].z() = 0.0f;
    ScreenMatrix.Rows[1].z() = 0.0f;
    ScreenMatrix.Rows[2].z() = zz;
    float zOffset = -farZ * zz + viewport->ZBias;
    ScreenMatrix.Rows[3].z() = zOffset;
    ScreenMatrix.Rows[0].w() = 0.0f;
    ScreenMatrix.Rows[1].w() = 0.0f;
    ScreenMatrix.Rows[2].w() = 1.0f;
    ScreenMatrix.Rows[3].w() = 0.0f;
    ScreenMin.x() = x * 16.0f + offX;
    ScreenMin.y() = y * 16.0f + offY;
    ScreenMin.z() = zz * nearZ + zOffset;
    ScreenMax.x() = (x + w) * 16.0f + offX;
    ScreenMax.y() = (y + h) * 16.0f + offY;
    ScreenMax.z() = zz * farZ + zOffset;
    ScreenMin.w() = 1.0f / nearZ;
    ScreenMax.w() = 1.0f / farZ;
    NetMatrixValid = 0;
    float aspect2 = aspect * (w / h);
    float px = 1.0f / tanf(fov);
    float py = 1.0f / tanf(fov) * aspect2;
    format = mTVDisplayFormat.mDisplayFormat;
    if (format < 3) {
        if (format >= 0) {
            px *= mTVDisplayFormat.mfXAspectAdjust;
            py *= mTVDisplayFormat.mfYAspectAdjust;
        }
    }
    float width = static_cast<float>(GetScreenWidth());
    float cx = -(width * 0.5f) + w * 0.5f + x;
    float height = static_cast<float>(GetScreenHeight());
    float cy = -(height * 0.5f) + h * 0.5f + y;
    float zA = (farZ + nearZ) / (farZ - nearZ);
    float zB = -(2.0f * farZ * nearZ) / (farZ - nearZ);
    ProjMatrix.Rows[0].x() = px;
    ProjMatrix.Rows[0].y() = 0.0f;
    ProjMatrix.Rows[0].z() = 0.0f;
    ProjMatrix.Rows[0].w() = 0.0f;
    ProjMatrix.Rows[1].x() = 0.0f;
    ProjMatrix.Rows[1].y() = py;
    ProjMatrix.Rows[1].z() = 0.0f;
    ProjMatrix.Rows[1].w() = 0.0f;
    ProjMatrix.Rows[2].x() = 0.0f;
    ProjMatrix.Rows[2].y() = 0.0f;
    ProjMatrix.Rows[2].z() = zA;
    ProjMatrix.Rows[2].w() = 1.0f;
    ProjMatrix.Rows[3].x() = 0.0f;
    ProjMatrix.Rows[3].y() = 0.0f;
    ProjMatrix.Rows[3].z() = zB;
    ProjMatrix.Rows[3].w() = 0.0f;
    ScreenScale.x() = w * 0.5f;
    ScreenScale.y() = -(h * 0.5f);
    ScreenScale.z() = zScale;
    ScreenScale.w() = 0.0f;
    ScreenOffset.x() = cx + 2047.5f;
    ScreenOffset.y() = cy + 2047.5f;
    ScreenOffset.z() = zCentre + viewport->ZBias;
    ScreenOffset.w() = 0.0f;
    float gw = 896.0356f - 2.0f * EA::Math::fAbs(cx);
    float gh = 1024.0325f - 2.0f * EA::Math::fAbs(cy);
    GuardBandProjMatrix.Rows[0].x() = w / gw * px;
    GuardBandProjMatrix.Rows[0].y() = 0.0f;
    GuardBandProjMatrix.Rows[0].z() = 0.0f;
    GuardBandProjMatrix.Rows[0].w() = 0.0f;
    GuardBandProjMatrix.Rows[1].x() = 0.0f;
    GuardBandProjMatrix.Rows[1].y() = h / gh * py;
    GuardBandProjMatrix.Rows[1].z() = 0.0f;
    GuardBandProjMatrix.Rows[1].w() = 0.0f;
    GuardBandProjMatrix.Rows[2].x() = 0.0f;
    GuardBandProjMatrix.Rows[2].y() = 0.0f;
    GuardBandProjMatrix.Rows[2].z() = zA;
    GuardBandProjMatrix.Rows[2].w() = 1.0f;
    GuardBandProjMatrix.Rows[3].x() = 0.0f;
    GuardBandProjMatrix.Rows[3].y() = 0.0f;
    GuardBandProjMatrix.Rows[3].z() = zB;
    GuardBandProjMatrix.Rows[3].w() = 0.0f;
    GuardBandScale.x() = gw * 0.5f;
    GuardBandScale.y() = -(gh * 0.5f);
    GuardBandScale.z() = zScale;
    GuardBandScale.w() = 0.0f;
    GuardBandOffset.x() = cx + 2047.5f;
    GuardBandOffset.y() = cy + 2047.5f;
    GuardBandOffset.z() = zCentre + viewport->ZBias;
    GuardBandOffset.w() = 0.0f;
    Scissor.X = bracket(0, EA::Math::floatToInt(x), GetScreenWidth() - 1);
    Scissor.Y = bracket(0, EA::Math::floatToInt(y), GetScreenHeight() - 1);
    Scissor.W = bracket(0, EA::Math::floatToInt(w), GetScreenWidth() - Scissor.X);
    Scissor.H = bracket(0, EA::Math::floatToInt(h), GetScreenHeight() - Scissor.Y);
    SortZRange = 40000.0f;
    SortZScale.x() = 1023.0f;
    SortZScale.y() = 0.0f;
    SortZScale.z() = 0.0f;
    SortZScale.w() = 1023.0f / 40000.0f;
}

// Moves the depth range so that what is drawn at pos comes out bias nearer or further along the view's z axis.
void cPS2GraphicsMan::SetViewportZBias(float bias, const t4Vector& pos)
{
    tViewportEntry* viewport = &ViewportStack[mViewportStackIdx];
    ComputeNetMatrix();
    float zBias;
    if (bias != 0.0f) {
        t4Vector axis(CurrentView->Rows[0].Vector.Z, CurrentView->Rows[1].Vector.Z, CurrentView->Rows[2].Vector.Z, 0.0f);
        t4Vector nearPos = CurrentNetMatrix * pos;
        t4Vector farPos = CurrentNetMatrix * (pos + axis * bias);
        float nearZ = nearPos.Vector.Z / nearPos.Vector.W;
        float farZ = farPos.Vector.Z / farPos.Vector.W;
        if (nearZ >= -1.0f && nearZ <= 1.0f && farZ >= -1.0f && farZ <= 1.0f) {
            zBias = ScreenScale.Vector.Z * (farZ - nearZ);
        } else {
            zBias = 0.0f;
        }
    } else {
        zBias = 0.0f;
    }
    if (zBias != viewport->ZBias) {
        viewport->ZBias = zBias;
        float zCentre = 32767.5f;
        if (mZPSM == 0x31) {
            zCentre = 8388486.0f;
        }
        ScreenOffset.Vector.Z = zCentre + zBias;
        GuardBandOffset.Vector.Z = zCentre + viewport->ZBias;
        NetMatrixValid = 0;
    }
}

// The same for an orthographic projection of the box at (left, top), right wide and bottom high.
void cPS2GraphicsMan::SetViewportOrthographic(float left, float top, float right, float bottom, float nearZ, float farZ)
{
    tViewportEntry* viewport = &ViewportStack[mViewportStackIdx];
    viewport->Projection = PROJECTION_ORTHOGRAPHIC;
    viewport->Left = left;
    viewport->Top = top;
    viewport->Right = right;
    viewport->Bottom = bottom;
    viewport->NearZ = nearZ;
    viewport->FarZ = farZ;
    float x = ViewportStack[mViewportStackIdx].WindowX;
    float y = ViewportStack[mViewportStackIdx].WindowY;
    float w = ViewportStack[mViewportStackIdx].WindowW;
    float h = ViewportStack[mViewportStackIdx].WindowH;
    float zMax;
    float zScale;
    float zCentre;
    ZBufferRange(mZPSM, zMax, zScale, zCentre);
    float offX = 32768.0f - static_cast<float>(GetScreenWidth() * 8);
    float offY = 32768.0f - static_cast<float>(GetScreenHeight() * 8);
    float sx = w / right * 16.0f;
    float sy = h / bottom * 16.0f;
    float zz = -zMax / (farZ - nearZ);
    float zOffset = -farZ * zz;
    ScreenMatrix.Rows[0].x() = sx;
    ScreenMatrix.Rows[1].x() = 0.0f;
    ScreenMatrix.Rows[2].x() = 0.0f;
    ScreenMatrix.Rows[3].x() = x * 16.0f - sx * left + offX;
    ScreenMatrix.Rows[0].y() = 0.0f;
    ScreenMatrix.Rows[1].y() = sy;
    ScreenMatrix.Rows[2].y() = 0.0f;
    ScreenMatrix.Rows[3].y() = y * 16.0f - sy * top + offY;
    ScreenMatrix.Rows[0].z() = 0.0f;
    ScreenMatrix.Rows[1].z() = 0.0f;
    ScreenMatrix.Rows[2].z() = zz;
    ScreenMatrix.Rows[3].z() = zOffset;
    ScreenMatrix.Rows[0].w() = 0.0f;
    ScreenMatrix.Rows[1].w() = 0.0f;
    ScreenMatrix.Rows[2].w() = 0.0f;
    ScreenMatrix.Rows[3].w() = 1.0f;
    ScreenMin.x() = x * 16.0f + offX;
    ScreenMin.y() = y * 16.0f + offY;
    ScreenMin.z() = zz * nearZ + zOffset;
    ScreenMin.w() = 1.0f;
    ScreenMax.x() = (x + w) * 16.0f + offX;
    ScreenMax.y() = (y + h) * 16.0f + offY;
    ScreenMax.z() = zz * farZ + zOffset;
    ScreenMax.w() = 1.0f;
    NetMatrixValid = 0;
    ZBufferRange(mZPSM, zMax, zScale, zCentre);
    float px = 2.0f / right;
    float py = 2.0f / bottom;
    float width = static_cast<float>(GetScreenWidth());
    float cx = -(width * 0.5f) + w * 0.5f + x;
    float height = static_cast<float>(GetScreenHeight());
    float cy = -(height * 0.5f) + h * 0.5f + y;
    float zA = 2.0f / (farZ - nearZ);
    float zB = -(farZ + nearZ) / (farZ - nearZ);
    ProjMatrix.Rows[0].x() = px;
    ProjMatrix.Rows[0].y() = 0.0f;
    ProjMatrix.Rows[0].z() = 0.0f;
    ProjMatrix.Rows[0].w() = 0.0f;
    ProjMatrix.Rows[1].x() = 0.0f;
    ProjMatrix.Rows[1].y() = py;
    ProjMatrix.Rows[1].z() = 0.0f;
    ProjMatrix.Rows[1].w() = 0.0f;
    ProjMatrix.Rows[2].x() = 0.0f;
    ProjMatrix.Rows[2].y() = 0.0f;
    ProjMatrix.Rows[2].z() = zA;
    ProjMatrix.Rows[2].w() = 0.0f;
    ProjMatrix.Rows[3].x() = -1.0f;
    ProjMatrix.Rows[3].y() = -1.0f;
    ProjMatrix.Rows[3].z() = zB;
    ProjMatrix.Rows[3].w() = 1.0f;
    ScreenScale.x() = w * 0.5f;
    ScreenScale.y() = h * 0.5f;
    ScreenScale.z() = zScale;
    ScreenScale.w() = 0.0f;
    ScreenOffset.x() = cx + 2047.5f;
    ScreenOffset.y() = cy + 2047.5f;
    ScreenOffset.z() = zCentre;
    ScreenOffset.w() = 0.0f;
    float gw = 896.0356f - 2.0f * EA::Math::fAbs(cx);
    float gh = 1024.0325f - 2.0f * EA::Math::fAbs(cy);
    float gx = w / gw;
    float gy = h / gh;
    GuardBandProjMatrix.Rows[0].x() = gx * px;
    GuardBandProjMatrix.Rows[0].y() = 0.0f;
    GuardBandProjMatrix.Rows[0].z() = 0.0f;
    GuardBandProjMatrix.Rows[0].w() = 0.0f;
    GuardBandProjMatrix.Rows[1].x() = 0.0f;
    GuardBandProjMatrix.Rows[1].y() = gy * py;
    GuardBandProjMatrix.Rows[1].z() = 0.0f;
    GuardBandProjMatrix.Rows[1].w() = 0.0f;
    GuardBandProjMatrix.Rows[2].x() = 0.0f;
    GuardBandProjMatrix.Rows[2].y() = 0.0f;
    GuardBandProjMatrix.Rows[2].z() = zA;
    GuardBandProjMatrix.Rows[2].w() = 0.0f;
    GuardBandProjMatrix.Rows[3].x() = -gx;
    GuardBandProjMatrix.Rows[3].y() = -gy;
    GuardBandProjMatrix.Rows[3].z() = zB;
    GuardBandProjMatrix.Rows[3].w() = 1.0f;
    GuardBandScale.x() = gw * 0.5f;
    GuardBandScale.y() = gh * 0.5f;
    GuardBandScale.z() = zScale;
    GuardBandScale.w() = 0.0f;
    GuardBandOffset.x() = cx + 2047.5f;
    GuardBandOffset.y() = cy + 2047.5f;
    GuardBandOffset.z() = zCentre;
    GuardBandOffset.w() = 0.0f;
    Scissor.X = bracket(0, EA::Math::floatToInt(x), GetScreenWidth() - 1);
    Scissor.Y = bracket(0, EA::Math::floatToInt(y), GetScreenHeight() - 1);
    Scissor.W = bracket(0, EA::Math::floatToInt(w), GetScreenWidth() - Scissor.X);
    Scissor.H = bracket(0, EA::Math::floatToInt(h), GetScreenHeight() - Scissor.Y);
    SortZRange = 40000.0f;
    SortZScale.x() = 1023.0f;
    SortZScale.y() = 0.0f;
    SortZScale.z() = 0.0f;
    SortZScale.w() = 1023.0f / 40000.0f;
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

void cPS2GraphicsMan::DrawFrame()
{
    // PORT: the packets the frame's draws wrote are not sent anywhere yet: the host gets the frame, cleared
    // (port::present_cleared_frame). TODO(step 2): draws as host commands, as SSX 3's port.
    mDrawStateMan->BuildChain(VifPtr);
    port::present_cleared_frame(ScreenClearColour, FrameWidth, FrameHeight);
    CurrentVifBuf = !CurrentVifBuf;
    VifPtr = VifBuff = ps2_ptr_cast<unsigned long long*>(VifBuffBase + CurrentVifBuf * 0x198F80);
    SetDefaultDrawState();
    mDrawStateMan->Clear();
    mTexMan->UpdateTextures();
    DeleteQueuedObjects(0);
}

// The clip outcode of a point already in clip space, an inline.
inline int cPS2GraphicsMan::projOutCode(const t4Vector& point)
{
    int code = 0;
    if (point.x() < ScreenMin.x()) {
        code = 2;
    }
    if (ScreenMax.x() < point.x()) {
        code |= 1;
    }
    if (point.y() < ScreenMin.y()) {
        code |= 8;
    }
    if (ScreenMax.y() < point.y()) {
        code |= 4;
    }
    if (point.w() < 0.0f) {
        code ^= 0x2F;
    } else {
        if (point.z() > ScreenMin.z()) {
            code |= 0x20;
        }
        if (point.z() < ScreenMax.z()) {
            code |= 0x10;
        }
    }
    return code;
}

// A screen-facing sprite of size around position: skipped when both corners are outside the same side of the clip
// bounds, otherwise a GS sprite (ST, RGBAQ and XYZ2, then ST and XYZ2) queued with the draw state.
void cPS2GraphicsMan::DrawSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0, const t2Vector& uv1,
                                 const tARGB& colour)
{
    ComputeNetMatrix();
    t4Vector centre = ScreenNetMatrix * position;
    float width = size.Vector.X;
    float height = size.Vector.Y;
    float inverseW = 1.0f / centre.w();
    centre.x() *= inverseW;
    centre.y() *= inverseW;
    centre.w() = inverseW;
    t4Vector half(ScreenMatrix.Rows[0].x() * width * inverseW, ScreenMatrix.Rows[1].y() * height * inverseW, 0.0f,
                  0.0f);
    t4Vector low = centre - half;
    t4Vector high = centre + half;
    if (projOutCode(low) & projOutCode(high)) {
        return;
    }
    unsigned long long* start = VifPtr;
    *VifPtr++ = 0x10000005;
    *VifPtr++ = 0;
    *VifPtr++ = 0;
    *VifPtr++ = 0x5000000400000000;
    *VifPtr++ = 0x6400000000008001;
    *VifPtr++ = 0x525120;
    *VifPtr++ = 0x56;
    *VifPtr++ = floatBits(uv0.Vector.X) | static_cast<long long>(floatBits(uv0.Vector.Y)) << 32;
    *VifPtr++ = static_cast<long long>(static_cast<int>(colour.R * 128.0f)) |
                static_cast<long long>(static_cast<int>(colour.G * 128.0f)) << 8 |
                static_cast<long long>(static_cast<int>(colour.B * 128.0f)) << 16 |
                static_cast<long long>(static_cast<int>(colour.A * 128.0f)) << 24 | static_cast<long long>(floatBits(1.0f)) << 32;
    *VifPtr++ = static_cast<int>(low.x()) | static_cast<long long>(static_cast<int>(low.y())) << 16 |
                static_cast<long long>(static_cast<int>(low.z() * low.w())) << 32;
    *VifPtr++ = floatBits(uv1.Vector.X) | static_cast<long long>(floatBits(uv1.Vector.Y)) << 32;
    *VifPtr++ = static_cast<int>(high.x()) | static_cast<long long>(static_cast<int>(high.y())) << 16 |
                static_cast<long long>(static_cast<int>(high.z() * high.w())) << 32;
    unsigned long long* end = VifPtr;
    VifPtr += 2;
    AddDMAToWorld(start, end, false);
}

// Draws text at (x, y) on the plane at depth z as one GS sprite per glyph, scaled by (scaleX, scaleY), with texture
// coordinates scaled by (scaleU, scaleV). An orthographic view maps the corners through the screen matrix; a perspective
// one projects each glyph's centre and sizes it by 1 / w.
void cPS2GraphicsMan::DrawString3D(cFont& font, float x, float y, const char* text, float scaleX, float scaleY,
                                   float scaleU, float scaleV, const tARGB& colour, float z)
{
    ComputeNetMatrix();
    unsigned long long* out = VifPtr;
    unsigned long long* start = out;
    out += 10;
    int count = 0;
    if (ViewportStack[mViewportStackIdx].Projection != PROJECTION_PERSPECTIVE) {
        float depth = ScreenMatrix.Rows[2].z() * z + ScreenMatrix.Rows[3].z();
        t4Vector topLeft;
        t4Vector bottomRight;
        topLeft.z() = depth;
        topLeft.w() = 1.0f;
        bottomRight.z() = depth;
        bottomRight.w() = 1.0f;
        for (; *text; text++) {
            const tGlyph* glyph = font.findChar(static_cast<unsigned char>(*text));
            if (glyph) {
                count++;
                t2Vector uv0(glyph->u * scaleU, glyph->v * scaleV);
                t2Vector uv1((glyph->u + glyph->width) * scaleU, (glyph->v + glyph->height) * scaleV);
                topLeft.x() =
                    (x + glyph->xoffset * scaleX) * ScreenMatrix.Rows[0].x() + ScreenMatrix.Rows[3].x();
                topLeft.y() =
                    (y + glyph->yoffset * scaleY) * ScreenMatrix.Rows[1].y() + ScreenMatrix.Rows[3].y();
                bottomRight.x() = topLeft.x() + glyph->width * scaleX * ScreenMatrix.Rows[0].x();
                bottomRight.y() = topLeft.y() + glyph->height * scaleY * ScreenMatrix.Rows[1].y();
                out[0] = floatBits(uv0.Vector.X) | static_cast<long long>(floatBits(uv0.Vector.Y)) << 32;
                out[1] = static_cast<int>(topLeft.x()) | static_cast<long long>(static_cast<int>(topLeft.y())) << 16 |
                         static_cast<long long>(static_cast<int>(topLeft.z())) << 32;
                out[2] = floatBits(uv1.Vector.X) | static_cast<long long>(floatBits(uv1.Vector.Y)) << 32;
                out[3] = static_cast<int>(bottomRight.x()) |
                         static_cast<long long>(static_cast<int>(bottomRight.y())) << 16 |
                         static_cast<long long>(static_cast<int>(bottomRight.z())) << 32;
                out += 4;
                x += glyph->advance * scaleX;
            }
        }
    } else {
        for (; *text; text++) {
            const tGlyph* glyph = font.findChar(static_cast<unsigned char>(*text));
            if (glyph) {
                count++;
                t2Vector uv0(glyph->u * scaleU, glyph->v * scaleV);
                t2Vector uv1((glyph->u + glyph->width) * scaleU, (glyph->v + glyph->height) * scaleV);
                t2Vector half(glyph->width * scaleX * 0.5f, glyph->height * scaleY * 0.5f);
                t4Vector centre(x + glyph->xoffset * scaleX + half.Vector.X, y + glyph->yoffset * scaleY + half.Vector.Y, z, 1.0f);
                t4Vector projected = ScreenNetMatrix * centre;
                float inverseW = 1.0f / projected.w();
                projected.x() *= inverseW;
                projected.y() *= inverseW;
                projected.w() = inverseW;
                t4Vector extent(ScreenMatrix.Rows[0].x() * half.Vector.X * inverseW,
                                ScreenMatrix.Rows[1].y() * half.Vector.Y * inverseW, 0.0f, 0.0f);
                t4Vector topLeft = projected - extent;
                t4Vector bottomRight = projected + extent;
                out[0] = floatBits(uv0.Vector.X) | static_cast<long long>(floatBits(uv0.Vector.Y)) << 32;
                out[1] = static_cast<int>(topLeft.x()) | static_cast<long long>(static_cast<int>(topLeft.y())) << 16 |
                         static_cast<long long>(static_cast<int>(topLeft.z() * topLeft.w())) << 32;
                out[2] = floatBits(uv1.Vector.X) | static_cast<long long>(floatBits(uv1.Vector.Y)) << 32;
                out[3] = static_cast<int>(bottomRight.x()) |
                         static_cast<long long>(static_cast<int>(bottomRight.y())) << 16 |
                         static_cast<long long>(static_cast<int>(bottomRight.z() * bottomRight.w())) << 32;
                out += 4;
                x += glyph->advance * scaleX;
            }
        }
    }
    start[0] = (count * 2 + 4) | 0x10000000;
    start[1] = 0;
    start[2] = 0;
    start[3] = static_cast<unsigned long long>(static_cast<unsigned int>(count * 2 + 3) | 0x50000000) << 32;
    start[4] = 0x2400000000000001;
    start[5] = 0x10;
    start[6] = 0x56;
    start[7] = static_cast<long long>(static_cast<int>(colour.R * 242.25f)) |
               static_cast<long long>(static_cast<int>(colour.G * 242.25f)) << 8 |
               static_cast<long long>(static_cast<int>(colour.B * 242.25f)) << 16 |
               static_cast<long long>(static_cast<int>(colour.A * 128.0f)) << 24 | static_cast<long long>(floatBits(1.0f)) << 32;
    start[8] = static_cast<unsigned long long>(count) | (1UL << 15) | (1UL << 58) | (4UL << 60);
    start[9] = 0x5252;
    VifPtr = out + 2;
    AddDMAToWorld(start, out, false);
}

// Draws text at (x, y) on the plane at depth z as one GS sprite per glyph, scaled by (scaleX, scaleY), with texture
// coordinates scaled by (scaleU, scaleV). An orthographic view maps the corners through the screen matrix; a perspective
// one projects each glyph's centre and sizes it by 1 / w.
void cPS2GraphicsMan::DrawString3D(cFont& font, float x, float y, const unsigned short* text, float scaleX, float scaleY,
                                   float scaleU, float scaleV, const tARGB& colour, float z)
{
    ComputeNetMatrix();
    unsigned long long* out = VifPtr;
    unsigned long long* start = out;
    out += 10;
    int count = 0;
    if (ViewportStack[mViewportStackIdx].Projection != PROJECTION_PERSPECTIVE) {
        float depth = ScreenMatrix.Rows[2].z() * z + ScreenMatrix.Rows[3].z();
        t4Vector topLeft;
        t4Vector bottomRight;
        topLeft.z() = depth;
        topLeft.w() = 1.0f;
        bottomRight.z() = depth;
        bottomRight.w() = 1.0f;
        for (; *text; text++) {
            const tGlyph* glyph = font.findChar(*text);
            if (glyph) {
                count++;
                t2Vector uv0(glyph->u * scaleU, glyph->v * scaleV);
                t2Vector uv1((glyph->u + glyph->width) * scaleU, (glyph->v + glyph->height) * scaleV);
                topLeft.x() =
                    (x + glyph->xoffset * scaleX) * ScreenMatrix.Rows[0].x() + ScreenMatrix.Rows[3].x();
                topLeft.y() =
                    (y + glyph->yoffset * scaleY) * ScreenMatrix.Rows[1].y() + ScreenMatrix.Rows[3].y();
                bottomRight.x() = topLeft.x() + glyph->width * scaleX * ScreenMatrix.Rows[0].x();
                bottomRight.y() = topLeft.y() + glyph->height * scaleY * ScreenMatrix.Rows[1].y();
                out[0] = floatBits(uv0.Vector.X) | static_cast<long long>(floatBits(uv0.Vector.Y)) << 32;
                out[1] = static_cast<int>(topLeft.x()) | static_cast<long long>(static_cast<int>(topLeft.y())) << 16 |
                         static_cast<long long>(static_cast<int>(topLeft.z())) << 32;
                out[2] = floatBits(uv1.Vector.X) | static_cast<long long>(floatBits(uv1.Vector.Y)) << 32;
                out[3] = static_cast<int>(bottomRight.x()) |
                         static_cast<long long>(static_cast<int>(bottomRight.y())) << 16 |
                         static_cast<long long>(static_cast<int>(bottomRight.z())) << 32;
                out += 4;
                x += glyph->advance * scaleX;
            }
        }
    } else {
        for (; *text; text++) {
            const tGlyph* glyph = font.findChar(*text);
            if (glyph) {
                count++;
                t2Vector uv0(glyph->u * scaleU, glyph->v * scaleV);
                t2Vector uv1((glyph->u + glyph->width) * scaleU, (glyph->v + glyph->height) * scaleV);
                t2Vector half(glyph->width * scaleX * 0.5f, glyph->height * scaleY * 0.5f);
                t4Vector centre(x + glyph->xoffset * scaleX + half.Vector.X, y + glyph->yoffset * scaleY + half.Vector.Y, z, 1.0f);
                t4Vector projected = ScreenNetMatrix * centre;
                float inverseW = 1.0f / projected.w();
                projected.x() *= inverseW;
                projected.y() *= inverseW;
                projected.w() = inverseW;
                t4Vector extent(ScreenMatrix.Rows[0].x() * half.Vector.X * inverseW,
                                ScreenMatrix.Rows[1].y() * half.Vector.Y * inverseW, 0.0f, 0.0f);
                t4Vector topLeft = projected - extent;
                t4Vector bottomRight = projected + extent;
                out[0] = floatBits(uv0.Vector.X) | static_cast<long long>(floatBits(uv0.Vector.Y)) << 32;
                out[1] = static_cast<int>(topLeft.x()) | static_cast<long long>(static_cast<int>(topLeft.y())) << 16 |
                         static_cast<long long>(static_cast<int>(topLeft.z() * topLeft.w())) << 32;
                out[2] = floatBits(uv1.Vector.X) | static_cast<long long>(floatBits(uv1.Vector.Y)) << 32;
                out[3] = static_cast<int>(bottomRight.x()) |
                         static_cast<long long>(static_cast<int>(bottomRight.y())) << 16 |
                         static_cast<long long>(static_cast<int>(bottomRight.z() * bottomRight.w())) << 32;
                out += 4;
                x += glyph->advance * scaleX;
            }
        }
    }
    start[0] = (count * 2 + 4) | 0x10000000;
    start[1] = 0;
    start[2] = 0;
    start[3] = static_cast<unsigned long long>(static_cast<unsigned int>(count * 2 + 3) | 0x50000000) << 32;
    start[4] = 0x2400000000000001;
    start[5] = 0x10;
    start[6] = 0x56;
    start[7] = static_cast<long long>(static_cast<int>(colour.R * 242.25f)) |
               static_cast<long long>(static_cast<int>(colour.G * 242.25f)) << 8 |
               static_cast<long long>(static_cast<int>(colour.B * 242.25f)) << 16 |
               static_cast<long long>(static_cast<int>(colour.A * 128.0f)) << 24 | static_cast<long long>(floatBits(1.0f)) << 32;
    start[8] = static_cast<unsigned long long>(count) | (1UL << 15) | (1UL << 58) | (4UL << 60);
    start[9] = 0x5252;
    VifPtr = out + 2;
    AddDMAToWorld(start, out, false);
}

// Draws a strip of menu vertices in packets of at most 0x49, each overlapping the last by two.
void cPS2GraphicsMan::DrawMenuStrip(int numVertices, const tBxVertex* vertices, int unknown)
{
    unsigned int program = ps2_ptr_cast<unsigned int>(D_5E0) >> 3;
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown10 != 5 || state->Unknown00 != 0) {
        state->Unknown10 = 5;
        state->Unknown00 = 0;
        mDrawStateDirty = true;
    }
    ComputeNetMatrix();
    unsigned long long prim;
    unsigned long long regs;
    if (mCurrentDrawState->Unknown08 >= 0) {
        prim = 0x5C;
        regs = 0x412;
    } else {
        prim = 0x4C;
        regs = 0x41F;
    }
    unsigned long long* start = VifPtr;
    int vertex = 0;
    bool overlap = false;
    while (numVertices != 0) {
        int n;
        if (overlap) {
            n = numVertices < 0x48 ? numVertices : 0x47;
            vertex -= 2;
            numVertices -= n;
            n += 2;
        } else {
            n = numVertices < 0x4A ? numVertices : 0x49;
            numVertices -= n;
        }
        *VifPtr++ = (n * 3 + 4) | 0x10000000;
        *VifPtr++ = 0;
        *VifPtr++ = 0;
        *VifPtr++ = static_cast<unsigned long long>(static_cast<unsigned int>((n * 3 + 2) << 16) | 0x6C008000) << 32;
        *VifPtr++ = static_cast<unsigned long long>(n) | (1UL << 15) | (1UL << 46) | (prim << 47) | (3UL << 60);
        *VifPtr++ = regs;
        *VifPtr++ = static_cast<long long>(n) * 3;
        *VifPtr++ = 0;
        tBxVertex* dest = ps2_ptr_cast<tBxVertex*>(VifPtr);
        int count = n;
        while (count--) {
            *dest++ = vertices[vertex];
            vertex++;
        }
        VifPtr = ps2_ptr_cast<unsigned long long*>(ps2_ptr_cast<tBxVertex*>(VifPtr) + n);
        *VifPtr++ = 0;
        *VifPtr++ = static_cast<unsigned long long>(program | 0x14000000) << 32;
        overlap = true;
    }
    unsigned long long* end = VifPtr;
    VifPtr += 2;
    AddDMAToWorld(start, end, false);
    setCommand(mCurrentDrawState, mDrawStateDirty, 0, 0);
}

void cPS2GraphicsMan::InitNodeLists()
{
    ListHeads[0] = 0;
    ListHeads[1] = 0;
    ListHeads[2] = 0;
    ListCounts[0] = 0;
    ListCounts[1] = 0;
    ListCounts[2] = 0;
    int i = 0;
    do {
        Nodes[i].ListIndex = GRAPHICSLIST_NONE;
        Nodes[i].Object = 0;
        Nodes[i].Unknown10 = 0;
        AddNode(&Nodes[i], GRAPHICSLIST_FREE);
        i++;
    } while (i < 64);
}

void cPS2GraphicsMan::AddNode(tGraphicsNode* node, int list)
{
    if (node->ListIndex != GRAPHICSLIST_NONE) {
        RemoveNode(node);
    }
    node->Prev = 0;
    node->ListIndex = static_cast<eGraphicsList>(list);
    node->Next = ListHeads[list];
    if (ListHeads[list] != 0) {
        ListHeads[list]->Prev = node;
    }
    ListHeads[list] = node;
    ListCounts[list]++;
}

void cPS2GraphicsMan::RemoveNode(tGraphicsNode* node)
{
    if (node->Prev == 0) {
        ListHeads[node->ListIndex] = node->Next;
    } else {
        node->Prev->Next = node->Next;
    }
    if (node->Next != 0) {
        node->Next->Prev = node->Prev;
    }
    ListCounts[node->ListIndex]--;
    node->ListIndex = GRAPHICSLIST_NONE;
}

void cPS2GraphicsMan::DeleteQueuedObjects(int force)
{
    if (ListCounts[2] == 0) {
        return;
    }
    tGraphicsNode* iter = ListHeads[2];
    if (iter == 0) {
        return;
    }
    do {
        tGraphicsNode* node = iter;
        iter = iter->Next;
        if (force || node->Unknown10 + 2 <= static_cast<unsigned int>(Unknown6C4)) {
            delete node->Object;
            node->Object = 0;
            node->Unknown10 = 0;
            AddNode(node, GRAPHICSLIST_FREE);
        }
    } while (iter != 0);
}


// With flag 0x20000000 a mesh that didn't set itself up is deleted and none is returned.
cGridMesh* cPS2GraphicsMan::CreateGridMesh(int width, int height, int flags)
{
    if (ListCounts[0] == 0) {
        return 0;
    }
    cPS2GridMesh* mesh = new ("cPS2GridMesh", flags) cPS2GridMesh(width, height, this, flags);
    if (flags & 0x20000000) {
        if (!mesh) {
            return 0;
        }
        if (!mesh->IsOk()) {
            delete mesh;
            return 0;
        }
    }
    tGraphicsNode* node = ListHeads[0];
    node->Object = mesh;
    mesh->Unknown54 = node;
    node->Unknown10 = 0;
    AddNode(node, GRAPHICSLIST_USED);
    return mesh;
}

int cPS2GraphicsMan::DeleteGridMesh(cGridMesh* mesh)
{
    AddNode(static_cast<cPS2GridMesh*>(mesh)->Unknown54, GRAPHICSLIST_DELETED);
    return 1;
}

void cPS2GraphicsMan::sendLightsAndMatrices(int numMatrices, const unsigned long long* const* matrices)
{
    unsigned long long* start = VifPtr;
    *VifPtr++ = (numMatrices * 4 + 9) | 0x60000000;
    *VifPtr++ = 0;
    *VifPtr++ = 0x1100000000000000;
    *VifPtr++ = static_cast<unsigned long long>(static_cast<unsigned int>((numMatrices * 4 + 7) << 16) | 0x6C000007) << 32;
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[0];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[1];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[2];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[3];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[4];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[5];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[0];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[1];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[2];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[3];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[4];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[5];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[6];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[7];
    for (int i = 0; i < numMatrices; i++) {
        const unsigned long long* matrix = matrices[i];
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
    }
    *VifPtr++ = 0;
    *VifPtr++ = static_cast<unsigned long long>((ps2_ptr_cast<unsigned int>(D_70) >> 3) | 0x14000000) << 32;
    setCommand(mCurrentDrawState, mDrawStateDirty, 8, start);
}

void cPS2GraphicsMan::InitCharMatrices(float scale)
{
    unsigned long long* start = VifPtr;
    *VifPtr++ = 0x60000008;
    *VifPtr++ = 0;
    *VifPtr++ = 0x1100000000000000;
    *VifPtr++ = 0x6C07000700000000;
    LightMatrix0 *= 1.0f / scale;
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[0];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[1];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[2];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[3];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[4];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix0)[5];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[0];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[1];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[2];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[3];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[4];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[5];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[6];
    *VifPtr++ = ps2_ptr_cast<const unsigned long long*>(&LightMatrix1)[7];
    setCommand(mCurrentDrawState, mDrawStateDirty, 8, start);
}

void cPS2GraphicsMan::sendMatrices(int numMatrices, const unsigned long long* const* matrices)
{
    *VifPtr++ = (numMatrices * 4 + 2) | 0x10000000;
    *VifPtr++ = 0;
    *VifPtr++ = 0x1100000000000000;
    *VifPtr++ = static_cast<unsigned long long>(static_cast<unsigned int>((numMatrices * 4) << 16) | 0x6C00000E) << 32;
    for (int i = 0; i < numMatrices; i++) {
        const unsigned long long* matrix = matrices[i];
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
        *VifPtr++ = *matrix++;
    }
    unsigned int program = ps2_ptr_cast<unsigned int>(D_70) >> 3;
    *VifPtr++ = static_cast<unsigned long long>(numMatrices) << 32 | 0x600103FF;
    *VifPtr++ = static_cast<unsigned long long>(program | 0x14000000) << 32 | 0x11000000;
}

void cPS2GraphicsMan::DrawCharModel(const tCharModel* model, const t4Matrix* matrices)
{
    const unsigned long long* blendMatrices[28];
    unsigned long long* start;
    unsigned long long* end;
    tMpfMatrixBlock block;
    tMpfMatrixBlock morphBlock;
    unsigned int program = ps2_ptr_cast<unsigned int>(D_4B0) >> 3;
    int i;
    int m;
    const tMdfMaterial* material;
    int numParts = model->NumParts;
    InitCharMatrices(model->Parts->Scale);
    ComputeNetMatrix();
    for (i = 0; i < numParts; i++) {
        const cBoarderModelPart* part = &model->Parts[i];
        int firstBlock = 0;
        material = part->Materials;
        float scale = part->Scale * 2560.0f;
        for (m = 0; m < part->Header->mNumMaterialGroups; m++) {
            SetTexture(material->TextureId, 0);
            int texture;
            if (!mShinyBoarder) {
                unsigned char envMap = material->EnvMap < 0 ? -material->EnvMap : material->EnvMap;
                tDrawState* state = mCurrentDrawState;
                if (state->Unknown0D != envMap) {
                    state->Unknown0D = envMap;
                    mDrawStateDirty = true;
                }
                if (material->EnvMap >= 0) {
                    texture = Unknown644;
                    func_001E91E8(5, 1);
                    SetTextureClamp(1, 1);
                } else {
                    texture = Unknown648;
                    func_001E91E8(5, 1);
                    SetTextureClamp(1, 1);
                }
            } else {
                texture = cAppMan::TheAppMan->EffectsLoader->Textures[36];
                SetTextureClamp(0, 1);
                func_001E91E8(4, 1);
                tDrawState* state = mCurrentDrawState;
                if (state->Unknown0D != 0x21) {
                    state->Unknown0D = 0x21;
                    mDrawStateDirty = true;
                }
            }
            SetTexture(texture, 1);
            SetPixelTest(1, 2, 0.08f);
            if (material->Flags & 0x8000) {
                SetAlphaSort(1, 0);
            } else {
                SetAlphaSort(0, 0);
            }
            if (material->Flags & 1) {
                start = VifPtr;
                for (int j = 0; j < material->NumTracks; j++) {
                    block = part->MatrixBlocks[firstBlock + j];
                    for (int k = 0; k < block.Count; k++) {
                        int id = part->BlendedMatrices[block.Ids[k]].m_iMatrixId;
                        blendMatrices[k] = ps2_ptr_cast<const unsigned long long*>(&BlendedMats[id]);
                    }
                    sendMatrices(block.Count, blendMatrices);
                    *VifPtr++ = 0x50000000 | static_cast<unsigned long long>(material->Tracks[j].Keys[0].Packet) << 32;
                    *VifPtr++ = 0;
                }
                end = VifPtr;
                VifPtr += 2;
                AddDMAToWorld(start, end, false);
            }
            if (material->Flags & 0x100) {
                const float* weights = part->Skeleton->MorphWeights;
                start = VifPtr;
                for (int j = 0; j < material->NumTracks; j++) {
                    morphBlock = part->MatrixBlocks[firstBlock + j];
                    for (int k = 0; k < morphBlock.Count; k++) {
                        int id = part->BlendedMatrices[morphBlock.Ids[k]].m_iMatrixId;
                        blendMatrices[k] = ps2_ptr_cast<const unsigned long long*>(&BlendedMats[id]);
                    }
                    sendMatrices(morphBlock.Count, blendMatrices);
                    if (part->Skeleton->Unknown288) {
                        int numKeys = material->Tracks[j].NumKeys;
                        bool even = !(numKeys & 1);
                        if (!even) {
                            numKeys++;
                        }
                        for (int k = 0; k < numKeys; k += 2) {
                            unsigned int morph = material->Tracks[j].Keys[k].MorphPacket;
                            int size = material->Tracks[j].Keys[k].MorphSize;
                            *VifPtr++ = 0x50000000 | static_cast<unsigned long long>(material->Tracks[j].Keys[k].Packet) << 32;
                            *VifPtr++ = 0;
                            *VifPtr++ = 0x50000001 | static_cast<unsigned long long>(morph) << 32;
                            *VifPtr++ = 0;
                            *VifPtr++ = 0x640103FF00000000;
                            float* values = ps2_ptr_cast<float*>(VifPtr++);
                            values[0] = weights[0];
                            values[1] = scale;
                            int next = k;
                            if (even || k != numKeys - 2) {
                                next = k + 1;
                            }
                            unsigned int morph2 = material->Tracks[j].Keys[next].MorphPacket;
                            int size2 = material->Tracks[j].Keys[next].MorphSize;
                            *VifPtr++ = 0x50000000 | static_cast<unsigned long long>(material->Tracks[j].Keys[next].Packet) << 32;
                            *VifPtr++ = 0;
                            *VifPtr++ = 0x50000000 | static_cast<unsigned long long>(morph2) << 32;
                            *VifPtr++ = 0;
                            *VifPtr++ = 0x10000001;
                            *VifPtr++ = 0;
                            *VifPtr++ = 0;
                            *VifPtr++ = 0;
                            for (int w = 1; w < part->Header->mNumMorphTargs; w++) {
                                if (weights[w] > 0.01f) {
                                    *VifPtr++ = 0x50000001 |
                                                static_cast<unsigned long long>(morph + w * size) << 32;
                                    *VifPtr++ = 0;
                                    *VifPtr++ = 0x640103FF00000000;
                                    float* values = ps2_ptr_cast<float*>(VifPtr++);
                                    values[0] = weights[w];
                                    values[1] = scale;
                                    *VifPtr++ = 0x50000000 |
                                                static_cast<unsigned long long>(morph2 + w * size2)
                                                    << 32;
                                    *VifPtr++ = 0;
                                    *VifPtr++ = 0x10000001;
                                    *VifPtr++ = 0;
                                    *VifPtr++ = 0;
                                    *VifPtr++ = 0;
                                }
                            }
                            *VifPtr++ = 0x10000001;
                            *VifPtr++ = 0;
                            *VifPtr++ = program | 0x14000000;
                            *VifPtr++ = program | 0x14000000 | 0x1100000000000000;
                        }
                    } else {
                        *VifPtr++ = 0x50000000 | static_cast<unsigned long long>(material->Tracks[j].Keys[0].Packet) << 32;
                        *VifPtr++ = 0;
                        for (int k = 1; k < material->Tracks[j].NumKeys; k++) {
                            *VifPtr++ = 0x50000001 | static_cast<unsigned long long>(material->Tracks[j].Keys[k].Packet) << 32;
                            *VifPtr++ = 0;
                            *VifPtr++ = 0;
                            *VifPtr++ = static_cast<unsigned long long>(program | 0x14000000) << 32;
                        }
                        *VifPtr++ = 0x10000001;
                        *VifPtr++ = 0;
                        *VifPtr++ = 0;
                        *VifPtr++ = static_cast<unsigned long long>(program | 0x14000000) << 32;
                    }
                }
                end = VifPtr;
                VifPtr += 2;
                AddDMAToWorld(start, end, false);
            }
            firstBlock += material->NumTracks;
            material++;
        }
    }
}

void cPS2GraphicsMan::SetShadowCharMatrices(int unknown, int unknown2, const unsigned long long* matrix,
    const unsigned long long* vector,
                                    const unsigned long long* vector2)
{
    unsigned long long* start = VifPtr;
    *VifPtr++ = 0x60000007;
    *VifPtr++ = 0;
    *VifPtr++ = 0x1000000000000000;
    *VifPtr++ = 0x6C06000000000000;
    *VifPtr++ = matrix[0];
    *VifPtr++ = matrix[1];
    *VifPtr++ = matrix[2];
    *VifPtr++ = matrix[3];
    *VifPtr++ = matrix[4];
    *VifPtr++ = matrix[5];
    *VifPtr++ = matrix[6];
    *VifPtr++ = matrix[7];
    *VifPtr++ = vector[0];
    *VifPtr++ = vector[1];
    *VifPtr++ = vector2[0];
    *VifPtr++ = vector2[1];
    setCommand(mCurrentDrawState, mDrawStateDirty, 9, start);
}

// 96.9%, see doc/problematic_functions.md
// Draws the rider's shadow model with its bones, in one colour.
void cPS2GraphicsMan::DrawCharShadowModel(int flag, int unknown, const cBoarderModel* model, const tARGB& colour)
{
    int numBones = 0;
    int partOffsets[32];
    memset(partOffsets, 0, sizeof(partOffsets));
    const tCharModel* charModel = model->Models;
    const t4Matrix* bones = model->BoneMatrices;
    for (int i = 0; i < charModel->NumParts; i++) {
        const cBoarderModelPart* part = &charModel->Parts[i];
        partOffsets[part->Header->mPartId] = numBones;
        for (int j = 0; j < part->Header->mNumBones; j++) {
            gBoneMatrices[numBones + j] = part->Unknown08[j] * bones[numBones + j];
        }
        numBones += part->Header->mNumBones;
    }
    const tCharModel* shadow = model->ShadowModel;
    GenerateBlendedMatrices(gBoneMatrices, partOffsets, shadow->BlendedMatrices, shadow->NumBlendedMatrices, 0);
    int numParts = shadow->NumParts;
    for (int i = 0; i < numParts; i++) {
        const cBoarderModelPart* part = &shadow->Parts[i];
        if (part->Header->mPartId == 1 && !flag) {
            continue;
        }
        const tMdfMaterial* material = part->Materials;
        int firstBlock = 0;
        for (int m = 0; m < part->Header->mNumMaterialGroups; m++) {
            SetTexture(-1, 0);
            SetTexture(-1, 1);
            if (material->Flags & 1) {
                for (int j = 0; j < material->NumTracks; j++) {
                    const unsigned long long* matrices[28];
                    tMpfMatrixBlock block = part->MatrixBlocks[firstBlock + j];
                    for (int k = 0; k < block.Count; k++) {
                        int id = part->BlendedMatrices[block.Ids[k]].m_iMatrixId;
                        matrices[k] = ps2_ptr_cast<const unsigned long long*>(&BlendedMats[id]);
                    }
                    unsigned long long* start = VifPtr;
                    sendMatrices(block.Count, matrices);
                    *VifPtr++ = 0x10000003;
                    *VifPtr++ = 0;
                    *VifPtr++ = 0;
                    *VifPtr++ = 0x5000000200000000;
                    *VifPtr++ = 0x1000000000008001;
                    *VifPtr++ = 0xE;
                    *VifPtr++ = static_cast<long long>(static_cast<int>(colour.R * 128.0f)) |
                                static_cast<long long>(static_cast<int>(colour.G * 128.0f)) << 8 |
                                static_cast<long long>(static_cast<int>(colour.B * 128.0f)) << 16 |
                                static_cast<long long>(static_cast<int>(colour.A * 128.0f)) << 24 |
                                static_cast<long long>(floatBits(1.0f)) << 32;
                    *VifPtr++ = 1;
                    *VifPtr++ = 0x50000000 | static_cast<unsigned long long>(material->Tracks[j].Keys[0].Packet) << 32;
                    *VifPtr++ = 0;
                    unsigned long long* end = VifPtr;
                    VifPtr += 2;
                    AddDMAToWorld(start, end, true);
                }
            }
            firstBlock += material->NumTracks;
            material++;
        }
    }
}

// The display mode table (Tricky has one mode; SSX 3's has eight).
extern tDisplayMode modes[];

// Names each mode "WxHxBPP (size k)".
void cPS2GraphicsMan::EnumerateDisplayModes()
{
    NumDisplayModes = 1;
    DisplayModes = modes;
    for (int i = 0; i < NumDisplayModes; i++) {
        sprintf(modes[i].Name, "%dx%dx%d (%.2fk)", modes[i].FrameWidth, modes[i].FrameHeight,
                modes[i].FramePSM == 2 ? 16 : (modes[i].FramePSM == 1 ? 24 : 32),
                (GetBufferBlocks(modes[i].FrameWidth, modes[i].FrameHeight, modes[i].FramePSM, modes[i].ZPSM) << 8) /
                    1024.0f);
    }
}

int cPS2GraphicsMan::GetBufferBlocks(int width, int height, int psm, int zpsm)
{
    int pagesWide = (width + 63) >> 6;
    int pages;
    switch (psm) {
    case 0x00:
    case 0x01:
    case 0x30:
    case 0x31:
        pages = pagesWide * ((height + 31) >> 5);
        break;
    case 0x02:
    case 0x0A:
    case 0x32:
    case 0x3A:
        pages = pagesWide * ((height + 63) >> 6);
        break;
    default:
        pages = 0;
        break;
    }
    int pagesZ;
    switch (zpsm) {
    case 0x30:
    case 0x31:
        pagesZ = pagesWide * ((height + 31) >> 5);
        break;
    case 0x32:
    case 0x3A:
        pagesZ = pagesWide * ((height + 63) >> 6);
        break;
    default:
        pagesZ = 0;
        break;
    }
    return (pages * 2 + pagesZ) << 5;
}

// GS formats: 32-, 24- and 16S-bit colour go with a 32-, 24- or 16S-bit z buffer, 16-bit colour with a 16-bit one.
bool cPS2GraphicsMan::IsZFormatCompatible(int frameFormat, int zFormat)
{
    switch (frameFormat) {
    case 0x00:
    case 0x01:
    case 0x0A:
    case 0x30:
    case 0x31:
    case 0x3A:
        if (zFormat == 0x30 || zFormat == 0x31 || zFormat == 0x3A) {
            return true;
        }
        break;
    case 0x02:
    case 0x32:
        if (zFormat == 0x32) {
            return true;
        }
        break;
    }
    return false;
}

extern unsigned int gFrameWidth; // the display's width and height
extern unsigned int gFrameHeight;

bool cPS2GraphicsMan::ApplyDisplayMode(unsigned int frameWidth, unsigned int frameHeight, unsigned int frameFormat,
                                       unsigned int zFormat, short resetMode, short interlace, short fieldMode)
{
    if (!IsZFormatCompatible(frameFormat, zFormat)) {
        return false;
    }
    mFramePSM = frameFormat;
    mZPSM = zFormat;
    Unknown6C4 = 0;
    FrameWidth = frameWidth;
    FrameHeight = frameHeight;
    gFrameWidth = frameWidth;
    gFrameHeight = frameHeight;
    Interlace = interlace;
    FieldMode = fieldMode;
    OutputMode = 2;
    DisplayMagV = 0;
    switch (frameWidth) {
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
    switch (mFramePSM) {
    case 0x00: // PSMCT32
    case 0x01: // PSMCT24
    case 0x30: // PSMZ32
    case 0x31: // PSMZ24
        DitherEnable = 0;
        FrameBufferPages = FrameBufferWidth * ((FrameHeight + 0x1F) >> 5);
        break;
    case 0x02: // PSMCT16
    case 0x0A: // PSMCT16S
    case 0x32: // PSMZ16
    case 0x3A: // PSMZ16S
        DitherEnable = 1;
        FrameBufferPages = FrameBufferWidth * ((FrameHeight + 0x3F) >> 6);
        break;
    }
    switch (static_cast<unsigned int>(mZPSM)) {
    case 0x30:
    case 0x31:
        ZBufferPages = FrameBufferWidth * ((FrameHeight + 0x1F) >> 5);
        break;
    case 0x32:
    case 0x3A:
        ZBufferPages = FrameBufferWidth * ((FrameHeight + 0x3F) >> 6);
        break;
    }
    FrameBufferBase = 0;
    DisplayBufferBase = FrameBufferPages;
    ZBufferPage = FrameBufferPages * 2;
    // What is left of the GS memory goes to the textures
    Unknown1714 = (FrameBufferPages * 2 + ZBufferPages) << 5;
    // PORT: 64 MB of texture memory instead of what is left of the GS's 4 MB (0x4000 blocks of 256 bytes), as SSX 3's
    // port gives its texture manager: everything a screen uses stays resident instead of streaming through the slots.
    Unknown1718 = 0x40000 - Unknown1714;
    Unknown171C = 0;
    if (mFramePSM == 1) {
        if (mZPSM == 0x31) {
            Unknown1720 = FrameBufferPages * 0x60;
        } else {
            Unknown1720 = FrameBufferPages * 0x40;
        }
    } else {
        Unknown1720 = 0;
    }
    mDrawStateMan->SetZBuffer(mZPSM, ZBufferPage);
    return true;
}

// Sets each dither matrix entry from fields, then clears each entry's reserved bit.
void cPS2GraphicsMan::SetDitherMatrix(const long long* fields)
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
    RGBScale[0] = static_cast<unsigned int>(bracket(0.0f, colour.R, 1.0f) * 128.0f);
    RGBScale[1] = static_cast<unsigned int>(bracket(0.0f, colour.G, 1.0f) * 128.0f);
    RGBScale[2] = static_cast<unsigned int>(bracket(0.0f, colour.B, 1.0f) * 128.0f);
}

tRGB cPS2GraphicsMan::GetRGBScale()
{
    float colour[3];
    colour[0] = RGBScale[0] * (1.0f / 128.0f);
    colour[1] = RGBScale[1] * (1.0f / 128.0f);
    colour[2] = RGBScale[2] * (1.0f / 128.0f);
    return tRGB(colour[0], colour[1], colour[2]);
}

void cPS2GraphicsMan::SetScreenBrightness(float brightness)
{
    float low = 0.0f;
    float high = 1.0f;
    float level;
    if (brightness < low) {
        level = low;
    } else if (high < brightness) {
        level = high;
    } else {
        level = brightness;
    }
    ScreenFade = static_cast<unsigned int>((1.0f - level) * 128.0f);
}

float cPS2GraphicsMan::GetScreenBrightness()
{
    return 1.0f - static_cast<float>(ScreenFade) * (1.0f / 128.0f);
}

void cPS2GraphicsMan::InitTextures(int value)
{
    mTexMan->beginLoad(value);
}

void cPS2GraphicsMan::UploadTextures()
{
    mTexMan->layOutMemory(Unknown1714, Unknown1718, Unknown171C, Unknown1720);
}

void cPS2GraphicsMan::PurgeTextures()
{
    mTexMan->freeTextures();
}

// Makes a texture from a shape: 4 bit shapes take their palette from the image that follows them.
int cPS2GraphicsMan::AddTexture(const SHAPE* shape, const char* name, eGMTexLockType lockType)
{
    int texelFormat = 0;
    int clutFormat = 0;
    const char* clut = 0;
    switch (shape->type) {
    case 2: {
        texelFormat = 4;
        clut = ps2_ptr_cast<const char*>(nextShape(shape) + 1);
        clutFormat = 1;
        break;
    }
    case 3:
        texelFormat = 2;
        break;
    case 5:
        texelFormat = 0;
        break;
    }
    return AddTexture(ps2_ptr_cast<const char*>(shape) + 0x10, name, shape->width, shape->height,
                      shape->mipmaps, texelFormat, clutFormat, clut, lockType);
}

int cPS2GraphicsMan::AddTexture(const char* data, const char* name, unsigned int width, unsigned int height,
                                unsigned int mipLevels, int texelFormat, int clutFormat, const char* clut,
                                eGMTexLockType lockType)
{
    return mTexMan->AddTexture(data, width, height, mipLevels, texelFormat, name, clut, clutFormat, lockType);
}

// The size a refpacked block unpacks to (three bytes, high byte first).
static inline int unpackedSize(const unsigned char* packed)
{
    int size = 0;
    int n = 3;
    packed += 2;
    while (n--) {
        size = (size << 8) + *packed++;
    }
    return size;
}

// Replaces a texture's pixels with a shape's. A refpacked shape is unpacked into a temporary copy first.
void cPS2GraphicsMan::SetNewTextureData(int textureId, const SHAPE* shape)
{
    const char* clut = (*ps2_ptr_cast<const int*>(shape) & 0xFFFFFF00) && nextShape(shape)
                           ? ps2_ptr_cast<const char*>(nextShape(shape) + 1)
                           : 0;
    if (ps2_ptr_cast<const unsigned char*>(shape + 1)[0] == 0x10 &&
        ps2_ptr_cast<const unsigned char*>(shape + 1)[1] == 0xFB) {
        // The size the block unpacks to: three bytes, high byte first.
        const unsigned char* sizeBytes = ps2_ptr_cast<const unsigned char*>(shape + 1) + 2;
        int unpackedSize = 0;
        int n = 3;
        while (n--) {
            unpackedSize = (unpackedSize << 8) + *sizeBytes++;
        }
        int size = unpackedSize + 0x10;
        SHAPE* buffer = static_cast<SHAPE*>(REAL__MEM_alloc("unpack", size, 0x10));
        if (buffer) {
            MEM_fill(buffer, 0, size);
        }
        MEM_move(buffer, shape, 0x10);
        REF_decode(shape + 1, buffer + 1, 1);
        buffer->type &= 0x7F;
        mTexMan->SetNewTextureData(ps2_ptr_cast<const char*>(buffer + 1), clut, textureId);
        REAL__MEM_free(buffer);
    } else {
        mTexMan->SetNewTextureData(ps2_ptr_cast<const char*>(shape + 1), clut, textureId);
    }
}

// Replaces a texture's pixels with those of an image in memory (its header, then the pixels), with a separate palette.
void cPS2GraphicsMan::SetNewTextureData(int textureId, const char* data, const char* clut)
{
    const SHAPE* shape = ps2_ptr_cast<const SHAPE*>(data);
    if (ps2_ptr_cast<const unsigned char*>(shape + 1)[0] == 0x10 &&
        ps2_ptr_cast<const unsigned char*>(shape + 1)[1] == 0xFB) {
        // The size the block unpacks to: three bytes, high byte first.
        const unsigned char* sizeBytes = ps2_ptr_cast<const unsigned char*>(shape + 1) + 2;
        int unpackedSize = 0;
        int n = 3;
        while (n--) {
            unpackedSize = (unpackedSize << 8) + *sizeBytes++;
        }
        int size = unpackedSize + 0x10;
        SHAPE* buffer = static_cast<SHAPE*>(REAL__MEM_alloc("unpack", size, 0x10));
        if (buffer) {
            MEM_fill(buffer, 0, size);
        }
        MEM_move(buffer, shape, 0x10);
        REF_decode(shape + 1, buffer + 1, 1);
        buffer->type &= 0x7F;
        mTexMan->SetNewTextureData(ps2_ptr_cast<const char*>(buffer + 1), clut, textureId);
        REAL__MEM_free(buffer);
    } else {
        mTexMan->SetNewTextureData(ps2_ptr_cast<const char*>(shape + 1), clut, textureId);
    }
}

// Points the GS at a texture so later drawing goes into it.
bool cPS2GraphicsMan::LockFrameToTexture(int textureId)
{
    unsigned long long* start = VifPtr;
    mTexMan->AddFrameTargetPacket(textureId, VifPtr);
    unsigned long long* end = VifPtr;
    VifPtr += 2;
    AddDMAToWorld(start, end, false);
    return true;
}

// Points the GS back at the frame buffer.
bool cPS2GraphicsMan::RestoreFrameLock()
{
    unsigned long long* start = VifPtr;
    start[0] = 0x10000005;
    start[1] = 0;
    start[2] = 0x1300000000000000;
    start[3] = 0x5000000400000000;
    start[4] = 0x1000000000008003;
    start[5] = 0xE;
    // FRAME_1: FBP, FBW, PSM
    start[6] = static_cast<unsigned long long>(FrameBufferPage) | (static_cast<unsigned long long>(FrameBufferWidth) << 16) |
               (static_cast<unsigned long long>(mFramePSM) << 24);
    start[7] = 0x4C;
    // SCISSOR_1: the scissor
    start[8] = static_cast<unsigned long long>(Scissor.X) | (static_cast<unsigned long long>(Scissor.X + (Scissor.W - 1)) << 16) |
               (static_cast<unsigned long long>(Scissor.Y) << 32) | (static_cast<unsigned long long>(Scissor.Y + (Scissor.H - 1)) << 48);
    start[9] = 0x40;
    // XYOFFSET_1: the frame centred on the GS's 2048 origin
    start[10] = static_cast<unsigned long long>((0x800 - (FrameWidth >> 1)) << 4) |
                (static_cast<unsigned long long>((0x800 - (FrameHeight >> 1)) << 4) << 32);
    start[11] = 0x18;
    unsigned long long* end = start + 12;
    VifPtr = end + 2;
    AddDMAToWorld(start, end, true);
    return false;
}

int cPS2GraphicsMan::AddLockedFrameTexture(int width, int height, int texelFormat)
{
    return mTexMan->AddLockedFrameTexture(width, height, texelFormat);
}

// Fills a locked texture with a colour.
void cPS2GraphicsMan::ShadowClearLockTexture(int textureId, const tARGB& colour)
{
    unsigned long long* start = VifPtr;
    SetTexture(textureId, 0);
    mTexMan->AddClearPacket(textureId, colour, VifPtr);
    unsigned long long* end = VifPtr;
    VifPtr += 2;
    AddDMAToWorld(start, end, true);
}

unsigned int cPS2GraphicsMan::GetTextureWidth(int textureId)
{
    return mTexMan->Textures[textureId].Width;
}

unsigned int cPS2GraphicsMan::GetTextureHeight(int textureId)
{
    return mTexMan->Textures[textureId].Height;
}

// Before ComputeNetMatrix, which retail calls here rather than inlining it. An inline too: RenderModel has it in line.
inline int cPS2GraphicsMan::CalcSortZ(const t4Vector& point)
{
    ComputeNetMatrix();
    return vu0CalcSortZ(point, CurrentNetMatrix, SortZScale);
}

// Rebuilds the matrices that depend on the view when it has changed. An inline: the functions below have it in line, the
// ones above and the members retail emits at the end of the file call the copy there.
inline void cPS2GraphicsMan::ComputeNetMatrix()
{
    if (!NetMatrixValid) {
        NetMatrixValid = 1;
        ScreenNetMatrix = *CurrentView * ScreenMatrix;
        ViewMatrix = *CurrentView;
        GuardBandMatrix = ViewMatrix * GuardBandProjMatrix;
        CurrentNetMatrix = ViewMatrix * ProjMatrix;
        mDrawStateMan->SelectViewState(&ViewMatrix);
        mDrawStateMan->SetScissor(&Scissor);
    }
}

// pos in whole screen pixels from the frame buffer's top left (the GS window is centred on 2048, 2048), with the
// depth clamped to 24 bits.
t4Vector cPS2GraphicsMan::GetScreenCoord(const t4Vector& pos)
{
    ComputeNetMatrix();
    t4Vector point = ProjectToScreen(pos);
    point.x() = EA::Math::floatToInt(point.x() - (2048.0f - (FrameWidth >> 1)));
    point.y() = EA::Math::floatToInt(point.y() - (2048.0f - (FrameHeight >> 1)));
    point.z() = bracket(0, EA::Math::floatToInt(point.z()), 0xFFFFFF);
    return point;
}

// Descriptive name: clips the box through the matrix on VU0: 1 when it is outside, else 2 or 0 by the micro code's other result.
static inline int clipBox(const t4Vector& min, const t4Vector& max, const t4Matrix& matrix)
{
    int vi1;
    int vi2;
    vu0Micro320(min, max, matrix, vi1, vi2);
    int result = 1;
    if (vi2 == 0) {
        result = vi1 != 0 ? 2 : 0;
    }
    return result;
}

int cPS2GraphicsMan::ClipBoxToView(const t4Vector& min, const t4Vector& max)
{
    ComputeNetMatrix();
    return clipBox(min, max, CurrentNetMatrix);
}

int cPS2GraphicsMan::ClipBoundBox(const t4Vector& min, const t4Vector& max, const t4Matrix& transform)
{
    return clipBox(min, max, transform);
}

int cPS2GraphicsMan::ClipBoxToGuardBand(const t4Vector& min, const t4Vector& max)
{
    return clipBox(min, max, GuardBandMatrix);
}

t4Vector cPS2GraphicsMan::ProjectToScreen(const t4Vector& v)
{
    return vu0ProjectToScreen(v, CurrentNetMatrix, ScreenScale, ScreenOffset);
}

t4Vector cPS2GraphicsMan::ProjectToClip(const t4Vector& v)
{
    return vu0ProjectToClip(v, CurrentNetMatrix);
}

// A model that isn't animated gets its meshes' matrices from their parents', unless it's a single mesh with the identity matrix.
// The packet per context: the mesh matrix and the texture matrices for VU1, then a call to the context's own packet.
void cPS2GraphicsMan::RenderModel(const tModelRecord* model, const tMaterialBlockRecord* materials,
                                  const t4Matrix& transform, const t4Matrix* texMats, const t4Matrix* animMats,
                                  const t2Vector* uvOffset)
{
    int i;
    t4Matrix matrix;
    t4Vector scale;
    ComputeNetMatrix();
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown10 != 5 || state->Unknown00 != 0) {
        state->Unknown10 = 5;
        state->Unknown00 = 0;
        mDrawStateDirty = true;
    }
    const tMaterialID* materialList = materials->Materials;
    const t4Matrix* meshMats = animMats;
    SetBlendMode(3);
    scale = t4Vector(model->Unknown18.Vector.X, model->Unknown18.Vector.Y, model->Unknown18.Vector.Z, 1.0f);
    t4Matrix bones[24];
    if (!animMats) {
        const tModelMesh* mesh = model->m_Meshes;
        matrix = transform.scale(scale);
        if (model->m_iNumMeshes >= 2 || mesh->Unknown14 != &t4Matrix::Identity) {
            meshMats = bones;
            for (i = 0; i < model->m_iNumMeshes; i++, mesh++) {
                if (mesh->Unknown00 != -1) {
                    bones[i] = *mesh->Unknown14 * meshMats[mesh->Unknown00];
                } else {
                    bones[i] = *mesh->Unknown14;
                }
            }
        }
    }
    const tModelMesh* mesh = model->m_Meshes;
    for (i = 0; i < model->m_iNumMeshes; i++, mesh++) {
        const tMeshQuadRecord* data = mesh->Data;
        if (!data || !data->Unknown20) {
            continue;
        }
        if (meshMats) {
            matrix = meshMats[i].scale(scale) * transform;
        }
        for (int j = 0; j < data->Unknown20; j++) {
            const tMeshQuadContext* context = data->Contexts[j];
            const tMaterialRecord* material = materialList[context->Material].m_pMaterial;
            SetTexture(material->Textures[0], 0);
            if (material->Unknown40 & 0x40000) {
                if (Unknown640) {
                    SetAlphaSort(2, CalcSortZ(transform.getOffset()));
                } else {
                    SetAlphaSort(2, 1);
                }
            } else if (material->Unknown40 & 0x20000) {
                SetAlphaSort(1, 0);
            } else {
                SetAlphaSort(0, 0);
            }
            if (uvOffset) {
                unsigned long long* uvPacket = context->UVOffsetPacket;
                uvPacket[0] = 0x3000000005000001;
                uvPacket[1] = static_cast<long long>(static_cast<int>(uvOffset->Vector.X * 4096.0f)) |
                              static_cast<long long>(static_cast<int>(uvOffset->Vector.Y * 4096.0f)) << 32;
            }
            unsigned long long* start = VifPtr;
            const unsigned long long* longs = ps2_ptr_cast<const unsigned long long*>(&matrix);
            const unsigned long long* texLongs = ps2_ptr_cast<const unsigned long long*>(&texMats[0]);
            const unsigned long long* texLongs2 = ps2_ptr_cast<const unsigned long long*>(&texMats[1]);
            start[0] = 0x1000000C;
            start[1] = 0;
            start[2] = 0;
            start[3] = 0x6C0B800000000000;
            start[4] = longs[0];
            start[5] = longs[1];
            start[6] = longs[2];
            start[7] = longs[3];
            start[8] = longs[4];
            start[9] = longs[5];
            start[10] = longs[6];
            start[11] = longs[7];
            start[12] = texLongs[0];
            start[13] = texLongs[1];
            start[14] = texLongs[2];
            start[15] = texLongs[3];
            start[16] = texLongs[4];
            start[17] = texLongs[5];
            start[18] = texLongs2[0];
            start[19] = texLongs2[1];
            start[20] = texLongs2[2];
            start[21] = texLongs2[3];
            start[22] = texLongs2[4];
            start[23] = texLongs2[5];
            start[24] = texLongs2[6];
            start[25] = texLongs2[7];
            start[26] = 0x50000000 | static_cast<unsigned long long>(ps2_ptr_cast<unsigned int>(context->Data)) << 32;
            start[27] = 0;
            AddDMAToWorld(start, start + 28, false);
            VifPtr += 30;
        }
    }
}

// Unpacks the four corners of a mesh's first context: vertices, normals and UVs (4.12 fixed point).
void cPS2GraphicsMan::GetMeshQuad(const tMeshQuadRecord* mesh, t3Vector* verts, t3Vector* normals, t2Vector* uvs)
{
    const char* data = mesh->Contexts[0]->Data;
    const short* packedUvs = ps2_ptr_cast<const short*>(data + 0x90);
    const short* packedNormals = ps2_ptr_cast<const short*>(data + 0xD0);
    const short* packedVerts = ps2_ptr_cast<const short*>(data + 0x100);
    for (int i = 0; i < 4; i++) {
        verts->Vector.X = packedVerts[0] * (1.0f / 32767.0f);
        verts->Vector.Y = packedVerts[1] * (1.0f / 32767.0f);
        verts->Vector.Z = packedVerts[2] * (1.0f / 32767.0f);
        packedVerts += 3;
        verts++;
        normals->Vector.X = packedNormals[0] * (1.0f / 32767.0f);
        normals->Vector.Y = packedNormals[1] * (1.0f / 32767.0f);
        normals->Vector.Z = packedNormals[2] * (1.0f / 32767.0f);
        packedNormals += 3;
        normals++;
        uvs->Vector.X = packedUvs[0] * (1.0f / 4096.0f);
        uvs->Vector.Y = packedUvs[1] * (1.0f / 4096.0f);
        packedUvs += 2;
        uvs++;
    }
}

// Sends the emitter to VU1 and runs the particle program on it.
void cPS2GraphicsMan::RenderParticleEmitter(const tParticleEmitter& emitter)
{
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown10 != 6 || state->Unknown00 != 0) {
        state->Unknown10 = 6;
        state->Unknown00 = 0;
        mDrawStateDirty = true;
    }
    SetAlphaSort(2, 0);
    unsigned long long* start = VifPtr;
    *VifPtr++ = 0x10000017;
    *VifPtr++ = 0;
    *VifPtr++ = 0;
    *VifPtr++ = 0x6C14800000000000;
    copyQuadwords(VifPtr, ps2_ptr_cast<const unsigned long long*>(&emitter), 20);
    *VifPtr++ = 0;
    *VifPtr++ = static_cast<unsigned long long>((ps2_ptr_cast<unsigned int>(D_0) >> 3) | 0x14000000) << 32;
    *VifPtr++ = 0x1300000000000000;
    *VifPtr++ = 0;
    unsigned long long* end = VifPtr;
    VifPtr += 2;
    ComputeNetMatrix();
    AddDMAToWorld(start, end, false);
    SetAlphaSort(0, 0);
    setCommand(mCurrentDrawState, mDrawStateDirty, 0, 0);
}

// Sends the snow box to VU1 and runs the flake program on it.
void cPS2GraphicsMan::RenderSnowBoxFlakes(const tSnowBoxData& data)
{
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown10 != 7 || state->Unknown00 != 0) {
        state->Unknown10 = 7;
        state->Unknown00 = 0;
        mDrawStateDirty = true;
    }
    SetAlphaSort(2, 0);
    unsigned long long* start = VifPtr;
    *VifPtr++ = 0x1000000C;
    *VifPtr++ = 0;
    *VifPtr++ = 0;
    *VifPtr++ = 0x6C09800000000000;
    copyQuadwords(VifPtr, ps2_ptr_cast<const unsigned long long*>(&data), 9);
    *VifPtr++ = 0;
    *VifPtr++ = static_cast<unsigned long long>((ps2_ptr_cast<unsigned int>(D_0) >> 3) | 0x14000000) << 32;
    *VifPtr++ = 0x1300000000000000;
    *VifPtr++ = 0;
    unsigned long long* end = VifPtr;
    VifPtr += 2;
    ComputeNetMatrix();
    AddDMAToWorld(start, end, false);
    SetAlphaSort(0, 0);
    setCommand(mCurrentDrawState, mDrawStateDirty, 0, 0);
}

// Draws a line strip through the vertices' positions, clipped to the bounds ScreenMin to ScreenMax: a segment inside
// continues the open strip, one entering or leaving is clipped, and one crossing the bounds with both ends outside is
// drawn as a strip of its own. The last argument is unused.
void cPS2GraphicsMan::RenderLineStrip(int numVertices, const tBxVertex* vertices, int unknown)
{
    ComputeNetMatrix();
    t4Vector previous;
    int previousCode = -1;
    cLineBuilder builder(VifPtr);
    for (int i = 0; i < numVertices; i++, vertices++) {
        t4Vector point = ScreenNetMatrix * vertices->Position;
        point.w() = 1.0f / point.w();
        point.x() *= point.w();
        point.y() *= point.w();
        int code = projOutCode(point);
        if (code == 0) {
            if (previousCode == 0) {
                builder.AddVertex(*vertices, point);
            } else if (i != 0) {
                tBxVertex ends[2];
                t4Vector points[2];
                int codes[2];
                points[0] = previous;
                ends[0] = vertices[-1];
                codes[0] = previousCode;
                points[1] = point;
                ends[1] = *vertices;
                codes[1] = code;
                ClipLineSegment(ends, points, codes);
                builder.BeginStrip(ends[0], points[0]);
                builder.AddVertex(*vertices, point);
            } else {
                builder.BeginStrip(*vertices, point);
            }
        } else if (previousCode == 0) {
            tBxVertex ends[2];
            t4Vector points[2];
            int codes[2];
            points[0] = previous;
            ends[0] = vertices[-1];
            codes[0] = previousCode;
            points[1] = point;
            ends[1] = *vertices;
            codes[1] = code;
            ClipLineSegment(ends, points, codes);
            builder.AddVertex(ends[1], points[1]);
        } else if ((previousCode & code) == 0) {
            tBxVertex ends[2];
            t4Vector points[2];
            int codes[2];
            points[0] = previous;
            ends[0] = vertices[-1];
            codes[0] = previousCode;
            points[1] = point;
            ends[1] = *vertices;
            codes[1] = code;
            if (ClipLineSegment(ends, points, codes)) {
                builder.BeginStrip(ends[0], points[0]);
                builder.AddVertex(ends[1], points[1]);
            }
        }
        previous = point;
        previousCode = code;
    }
}

// SSX 3 closes a strip in a member of its own, CloseStrip. Retail emits all of this class's members and has no
// CloseStrip among them, so the code is written out twice here.
inline cLineBuilder::cLineBuilder(unsigned long long*& packet)
{
    mppPacket = &packet;
    DMATag = 0;
    CurrentPrim = 0;
}

// Closes the packet and queues it with the current draw state.
inline cLineBuilder::~cLineBuilder()
{
    if (DMATag != 0) {
        if (CurrentPrim != 0) {
            // Pad the packet to a quadword and write the open strip's tags (its vertex count in the GIF tag).
            if (StripLen & 1) {
                *(*mppPacket)++ = 0;
            }
            *CurrentPrim++ = 0x1400000000000001;
            *CurrentPrim++ = 0;
            *CurrentPrim++ = 0x4A;
            *CurrentPrim++ = 0;
            *CurrentPrim++ = static_cast<unsigned long long>(StripLen | 0x8000) | 0x3400000000000000;
            *CurrentPrim++ = 0x521;
        }
        unsigned long long* header = DMATag;
        unsigned long long* end = *mppPacket;
        *mppPacket += 2;
        int qwc = (end - header) / 2;
        header[0] = (qwc - 1) | 0x10000000;
        header[1] = 0;
        header[2] = 0;
        header[3] = static_cast<unsigned long long>(static_cast<unsigned int>(qwc - 2) | 0x50000000) << 32;
        static_cast<cPS2GraphicsMan*>(cAppMan::TheAppMan->GraphicsMan)->AddDMAToWorld(DMATag, end, false);
    }
}

// RGBAQ, ST and XYZ for one vertex (pos.W is Q).
inline void cLineBuilder::AddVertex(const tBxVertex& vertex, const t4Vector& pos)
{
    union {
        float f;
        int i;
    } q, us, ut;
    q.f = pos.Vector.W;
    *(*mppPacket)++ = vertex.R | static_cast<unsigned long long>(vertex.G) << 8 |
                      static_cast<unsigned long long>(vertex.B) << 16 | static_cast<unsigned long long>(vertex.A) << 24 |
                      static_cast<unsigned long long>(q.i) << 32;
    us.f = vertex.U * pos.Vector.W;
    ut.f = vertex.V * pos.Vector.W;
    *(*mppPacket)++ = static_cast<unsigned long long>(us.i) | (static_cast<unsigned long long>(ut.i) << 32);
    *(*mppPacket)++ = static_cast<int>(pos.Vector.X) |
                      static_cast<unsigned long long>(static_cast<int>(pos.Vector.Y)) << 16 |
                      static_cast<unsigned long long>(static_cast<int>(pos.Vector.Z * pos.Vector.W)) << 32;
    StripLen++;
}

inline void cLineBuilder::BeginStrip(const tBxVertex& vertex, const t4Vector& pos)
{
    if (DMATag == 0) {
        DMATag = *mppPacket;
        *mppPacket += 4;
    } else if (CurrentPrim != 0) {
        // Pad the packet to a quadword and write the open strip's tags (its vertex count in the GIF tag).
        if (StripLen & 1) {
            *(*mppPacket)++ = 0;
        }
        *CurrentPrim++ = 0x1400000000000001;
        *CurrentPrim++ = 0;
        *CurrentPrim++ = 0x4A;
        *CurrentPrim++ = 0;
        *CurrentPrim++ = static_cast<unsigned long long>(StripLen | 0x8000) | 0x3400000000000000;
        *CurrentPrim++ = 0x521;
    }
    CurrentPrim = *mppPacket;
    StripLen = 0;
    *mppPacket += 6;
    AddVertex(vertex, pos);
}

// Draws a sphere as a circle facing the camera, 16 points round (fewer with distance, or every detail-th), as an
// untextured line strip in view space. Nothing beyond 3000 units.
void cPS2GraphicsMan::DrawSphere(const t4Vector& center, float radius, const tARGB& colour, int detail)
{
    t4Matrix view = GetView();
    t4Vector viewCenter = view * center;
    if (3000.0f < viewCenter.z()) {
        return;
    }
    int step;
    if (detail > 0) {
        step = detail;
    } else if (2000.0f < viewCenter.z()) {
        step = 4;
    } else if (750.0f < viewCenter.z()) {
        step = 2;
    } else {
        step = 1;
    }
    static t4Vector circle[16] = {
        t4Vector(0.0f, 1.0f, 0.0f, 0.0f),
        t4Vector(0.38f, 0.92f, 0.0f, 0.0f),
        t4Vector(0.71f, 0.71f, 0.0f, 0.0f),
        t4Vector(0.92f, 0.38f, 0.0f, 0.0f),
        t4Vector(1.0f, 0.0f, 0.0f, 0.0f),
        t4Vector(0.92f, -0.38f, 0.0f, 0.0f),
        t4Vector(0.71f, -0.71f, 0.0f, 0.0f),
        t4Vector(0.38f, -0.92f, 0.0f, 0.0f),
        t4Vector(0.0f, -1.0f, 0.0f, 0.0f),
        t4Vector(-0.38f, -0.92f, 0.0f, 0.0f),
        t4Vector(-0.71f, -0.71f, 0.0f, 0.0f),
        t4Vector(-0.92f, -0.38f, 0.0f, 0.0f),
        t4Vector(-1.0f, 0.0f, 0.0f, 0.0f),
        t4Vector(-0.92f, 0.38f, 0.0f, 0.0f),
        t4Vector(-0.71f, 0.71f, 0.0f, 0.0f),
        t4Vector(-0.38f, 0.92f, 0.0f, 0.0f),
    };
    SetTexture(-1, 0);
    SetBlendMode(0);
    PushView();
    IdentityView();
    tBxVertex vertices[17];
    int count = 0;
    for (int i = 0; i < 16; i += step) {
        vertices[count].R = static_cast<int>(colour.R * 128.0f);
        vertices[count].G = static_cast<int>(colour.G * 128.0f);
        vertices[count].B = static_cast<int>(colour.B * 128.0f);
        vertices[count].A = static_cast<int>(colour.A * 128.0f);
        t4Vector point = viewCenter + radius * circle[i];
        vertices[count].Position = point;
        count++;
    }
    vertices[count].R = static_cast<int>(colour.R * 128.0f);
    vertices[count].G = static_cast<int>(colour.G * 128.0f);
    vertices[count].B = static_cast<int>(colour.B * 128.0f);
    vertices[count].A = static_cast<int>(colour.A * 128.0f);
    t4Vector point = viewCenter + radius * circle[0];
    vertices[count].Position = point;
    count++;
    RenderLineStrip(count, vertices, 0);
    SetBlendMode(0);
    PopView();
}

// The start of a vertical blank (interrupt 2); arg is the manager.
int GSInterruptHandler(int cause, void* arg, void* addr)
{
    return 1;
}

void cPS2GraphicsMan::OnGSInterrupt()
{
    FlipWaitCount++;
    if (KickState == 4 && FlipWaitCount >= MinFlipWait) {
        KickState = 5;
        FlipWaitCount = 0;
        iSignalSema(SemaId);
    }
}

// The end of a transfer on DMA channel 1 (VIF1); arg is the manager.
int DMAInterruptHandler(int channel, void* arg, void* addr)
{
    return 1;
}

void cPS2GraphicsMan::OnDMAInterrupt()
{
    if (KickState == 1) {
        KickState = 2;
        iSignalSema(SemaId);
    } else if (KickState == 3) {
        KickState = 4;
    }
}

bool cPS2GraphicsMan::IsFrameReady()
{
    return true;
}

bool cPS2GraphicsMan::func_001E40F0()
{
    DeleteQueuedObjects(1);
    return true;
}

int cPS2GraphicsMan::RenderThreadEntry(void* arg)
{
    return static_cast<cPS2GraphicsMan*>(arg)->RunDmaKickThread();
}

int cPS2GraphicsMan::RunDmaKickThread()
{
    return 0;
}

// 90.0%, see doc/problematic_functions.md
// Descriptive name: SSX 3 (descriptive): gFlipPacket at 0x004FFCC0.
 // the flip's GS packet (gFlipPacket in SSX 3)

// Flips the display and frame buffers, waits for the DMA channels, VIF1 and the GS FIFO to drain (and for a vsync if
// waitVsync), writes the display registers (PMODE with enable1, SMODE2, DISPFB1, DISPLAY1, BGCOLOR), then sends the GS
// the frame's set-up: with the filter on, a copy of the drawn frame into the display buffer through the brightness
// colour; then the draw context and a clear of the frame buffer. With a squashed TV picture the bars above and below
// are cleared to black.
void cPS2GraphicsMan::FlipDisplayBuffers(bool enable1, bool waitVsync)
{
    Unknown6C4++;
}

bool cPS2GraphicsMan::UploadImage(int unknown1, int unknown2, int unknown3, int unknown4, int unknown5)
{
    return true; // TODO(step 2): pictures straight into the frame
}


// Uploads rows of an image from main memory to the GS through the scratchpad: the bytes per row come from the pixel
// format, then each chunk of at most 0x7FFF0 bytes gets a 0x90-byte packet (a DMA cnt tag, an A+D GIF tag with
// BITBLTBUF, TRXPOS, TRXREG, TEXFLUSH and TRXDIR, an IMAGE GIF tag and a DMA ref, refe on the last chunk). dbp is
// FrameBufferPage << 5 from UploadImage.
void cPS2GraphicsMan::UploadImageRows(int src, int dbp, int w, int height, int dbw, int psm, int dsax, int dsay)
{
    (void)src; (void)dbp; (void)w; (void)height; (void)dbw; (void)psm; (void)dsax; (void)dsay;
}

// Cuts a line's ends to the screen, one plane at a time (codes are the ends' outcodes); returns false if none of it is left.
bool cPS2GraphicsMan::ClipLineSegment(tBxVertex* vertices, t4Vector* points, int* codes)
{
    int outside = codes[0] | codes[1];
    if (outside & 0x20) {
        float w0 = points[0].w();
        float plane = ScreenMin.w();
        float t = (w0 - plane) / (w0 - points[1].w());
        int k = (codes[0] & 0x20) == 0;
        float dx = t * (points[0].x() - points[1].x());
        float dy = t * (points[0].y() - points[1].y());
        float tv = t * points[1].w() / plane;
        points[k].x() = points[0].x() - dx;
        points[k].y() = points[0].y() - dy;
        points[k].z() = ScreenMin.z();
        points[k].w() = ScreenMin.w();
        vertices[k].U = vertices[0].U + tv * (vertices[1].U - vertices[0].U);
        vertices[k].V = vertices[0].V + tv * (vertices[1].V - vertices[0].V);
        vertices[k].R = static_cast<int>(vertices[0].R + tv * (vertices[1].R - vertices[0].R));
        vertices[k].G = static_cast<int>(vertices[0].G + tv * (vertices[1].G - vertices[0].G));
        vertices[k].B = static_cast<int>(vertices[0].B + tv * (vertices[1].B - vertices[0].B));
        vertices[k].A = static_cast<int>(vertices[0].A + tv * (vertices[1].A - vertices[0].A));
        codes[k] = 0;
        if (points[k].x() < ScreenMin.x()) {
            codes[k] |= 2;
        }
        if (points[k].x() > ScreenMax.x()) {
            codes[k] |= 1;
        }
        if (points[k].y() < ScreenMin.y()) {
            codes[k] |= 8;
        }
        if (points[k].y() > ScreenMax.y()) {
            codes[k] |= 4;
        }
        if (codes[0] & codes[1]) {
            return false;
        }
        outside = codes[0] | codes[1];
    }
    if (outside & 0x10) {
        float w0 = points[0].w();
        float plane = ScreenMax.w();
        float t = (w0 - plane) / (w0 - points[1].w());
        int k = (codes[0] & 0x10) == 0;
        float dx = t * (points[0].x() - points[1].x());
        float dy = t * (points[0].y() - points[1].y());
        float tv = t * points[1].w() / plane;
        points[k].x() = points[0].x() - dx;
        points[k].y() = points[0].y() - dy;
        points[k].z() = ScreenMax.z();
        points[k].w() = ScreenMax.w();
        vertices[k].U = vertices[0].U + tv * (vertices[1].U - vertices[0].U);
        vertices[k].V = vertices[0].V + tv * (vertices[1].V - vertices[0].V);
        vertices[k].R = static_cast<int>(vertices[0].R + tv * (vertices[1].R - vertices[0].R));
        vertices[k].G = static_cast<int>(vertices[0].G + tv * (vertices[1].G - vertices[0].G));
        vertices[k].B = static_cast<int>(vertices[0].B + tv * (vertices[1].B - vertices[0].B));
        vertices[k].A = static_cast<int>(vertices[0].A + tv * (vertices[1].A - vertices[0].A));
        codes[k] = 0;
        if (points[k].x() < ScreenMin.x()) {
            codes[k] |= 2;
        }
        if (points[k].x() > ScreenMax.x()) {
            codes[k] |= 1;
        }
        if (points[k].y() < ScreenMin.y()) {
            codes[k] |= 8;
        }
        if (points[k].y() > ScreenMax.y()) {
            codes[k] |= 4;
        }
        if (codes[0] & codes[1]) {
            return false;
        }
        outside = codes[0] | codes[1];
    }
    if (outside & 8) {
        float t = (points[0].y() - ScreenMin.y()) / (points[0].y() - points[1].y());
        int k = (codes[0] & 8) == 0;
        float dx = t * (points[0].x() - points[1].x());
        float dz = t * (points[0].z() - points[1].z());
        float dw = t * (points[0].w() - points[1].w());
        points[k].x() = points[0].x() - dx;
        points[k].y() = ScreenMin.y();
        points[k].z() = points[0].z() - dz;
        points[k].w() = points[0].w() - dw;
        vertices[k].U = vertices[0].U + t * (vertices[1].U - vertices[0].U);
        vertices[k].V = vertices[0].V + t * (vertices[1].V - vertices[0].V);
        vertices[k].R = static_cast<int>(vertices[0].R + t * (vertices[1].R - vertices[0].R));
        vertices[k].G = static_cast<int>(vertices[0].G + t * (vertices[1].G - vertices[0].G));
        vertices[k].B = static_cast<int>(vertices[0].B + t * (vertices[1].B - vertices[0].B));
        vertices[k].A = static_cast<int>(vertices[0].A + t * (vertices[1].A - vertices[0].A));
        codes[k] = 0;
        if (points[k].x() < ScreenMin.x()) {
            codes[k] |= 2;
        }
        if (points[k].x() > ScreenMax.x()) {
            codes[k] |= 1;
        }
        if (codes[0] & codes[1]) {
            return false;
        }
        outside = codes[0] | codes[1];
    }
    if (outside & 4) {
        float t = (points[0].y() - ScreenMax.y()) / (points[0].y() - points[1].y());
        int k = (codes[0] & 4) == 0;
        float dx = t * (points[0].x() - points[1].x());
        float dz = t * (points[0].z() - points[1].z());
        float dw = t * (points[0].w() - points[1].w());
        points[k].x() = points[0].x() - dx;
        points[k].y() = ScreenMax.y();
        points[k].z() = points[0].z() - dz;
        points[k].w() = points[0].w() - dw;
        vertices[k].U = vertices[0].U + t * (vertices[1].U - vertices[0].U);
        vertices[k].V = vertices[0].V + t * (vertices[1].V - vertices[0].V);
        vertices[k].R = static_cast<int>(vertices[0].R + t * (vertices[1].R - vertices[0].R));
        vertices[k].G = static_cast<int>(vertices[0].G + t * (vertices[1].G - vertices[0].G));
        vertices[k].B = static_cast<int>(vertices[0].B + t * (vertices[1].B - vertices[0].B));
        vertices[k].A = static_cast<int>(vertices[0].A + t * (vertices[1].A - vertices[0].A));
        codes[k] = 0;
        if (points[k].x() < ScreenMin.x()) {
            codes[k] |= 2;
        }
        if (points[k].x() > ScreenMax.x()) {
            codes[k] |= 1;
        }
        if (codes[0] & codes[1]) {
            return false;
        }
        outside = codes[0] | codes[1];
    }
    if (outside & 2) {
        float plane = ScreenMin.x();
        float t = (points[0].x() - plane) / (points[0].x() - points[1].x());
        int k = (codes[0] & 2) == 0;
        float dy = t * (points[0].y() - points[1].y());
        float dz = t * (points[0].z() - points[1].z());
        float dw = t * (points[0].w() - points[1].w());
        points[k].x() = plane;
        points[k].y() = points[0].y() - dy;
        points[k].z() = points[0].z() - dz;
        points[k].w() = points[0].w() - dw;
        vertices[k].U = vertices[0].U + t * (vertices[1].U - vertices[0].U);
        vertices[k].V = vertices[0].V + t * (vertices[1].V - vertices[0].V);
        vertices[k].R = static_cast<int>(vertices[0].R + t * (vertices[1].R - vertices[0].R));
        vertices[k].G = static_cast<int>(vertices[0].G + t * (vertices[1].G - vertices[0].G));
        vertices[k].B = static_cast<int>(vertices[0].B + t * (vertices[1].B - vertices[0].B));
        vertices[k].A = static_cast<int>(vertices[0].A + t * (vertices[1].A - vertices[0].A));
        codes[k] = 0;
    }
    if (outside & 1) {
        float plane = ScreenMax.x();
        float t = (points[0].x() - plane) / (points[0].x() - points[1].x());
        int k = (codes[0] & 1) == 0;
        float dy = t * (points[0].y() - points[1].y());
        float dz = t * (points[0].z() - points[1].z());
        float dw = t * (points[0].w() - points[1].w());
        points[k].x() = plane;
        points[k].y() = points[0].y() - dy;
        points[k].z() = points[0].z() - dz;
        points[k].w() = points[0].w() - dw;
        vertices[k].U = vertices[0].U + t * (vertices[1].U - vertices[0].U);
        vertices[k].V = vertices[0].V + t * (vertices[1].V - vertices[0].V);
        vertices[k].R = static_cast<int>(vertices[0].R + t * (vertices[1].R - vertices[0].R));
        vertices[k].G = static_cast<int>(vertices[0].G + t * (vertices[1].G - vertices[0].G));
        vertices[k].B = static_cast<int>(vertices[0].B + t * (vertices[1].B - vertices[0].B));
        vertices[k].A = static_cast<int>(vertices[0].A + t * (vertices[1].A - vertices[0].A));
        codes[k] = 0;
    }
    return true;
}

// One block holds both packed vertex buffers and both strip arrays; mbOK says whether it was allocated.
cPS2GridMesh::cPS2GridMesh(int width, int height, cPS2GraphicsMan* gfxMan, int flags)
{
    m_pGfxMan = gfxMan;
    m_iWidth = width;
    m_iHeight = height;
    m_iNumStrip = height - 1;
    m_iStripLen = width * 2;
    int size = GetPacketSize(m_iNumStrip, m_iStripLen);
    int total = size * 2;
    total += m_iNumStrip * 32;
    char* mem = new ("GridMeshMem", flags) char[total];
    m_pMem = mem;
    if (mem == 0) {
        mbOK = false;
    } else {
        char* cursor = mem;
        mbOK = true;
        Packets[0] = cursor;
        cursor += size;
        Packets[1] = cursor;
        cursor += size;
        Strips[0] = ps2_ptr_cast<tGridStrip*>(cursor);
        cursor += m_iNumStrip * sizeof(tGridStrip);
        Strips[1] = ps2_ptr_cast<tGridStrip*>(cursor);
        BuildPacket(m_iNumStrip, m_iStripLen, Strips[0], Packets[0]);
        BuildPacket(m_iNumStrip, m_iStripLen, Strips[1], Packets[1]);
        m_bUpdate = 0;
        m_ActiveHandle = -1;
    }
}

cGridMesh::~cGridMesh()
{
}

cPS2GridMesh::~cPS2GridMesh()
{
    delete[] m_pMem;
}

// Packs each strip's two rows of vertices, interleaved, into the buffer not in use.
void cPS2GridMesh::Update(t3Vector* verts)
{
    int buffer = m_ActiveHandle == 0;
    for (int strip = 0; strip < m_iNumStrip; strip++) {
        int width = m_iWidth;
        tGridStrip* pAStrip = &Strips[buffer][strip];
        int row = strip * width;
        int nextRow = row + width;
        int k = 0;
        for (int i = 0; i < m_iWidth; i++) {
            PackVertex(pAStrip->Verts, k, verts[row]);
            PackVertex(pAStrip->Verts, k + 1, verts[nextRow]);
            k += 2;
            row++;
            nextRow++;
        }
    }
    m_bUpdate = 1;
}

// As Update(t3Vector*), for the UVs.
void cPS2GridMesh::Update(t2Vector* uvs)
{
    int buffer = m_ActiveHandle == 0;
    for (int strip = 0; strip < m_iNumStrip; strip++) {
        int width = m_iWidth;
        tGridStrip* pAStrip = &Strips[buffer][strip];
        int row = strip * width;
        int nextRow = row + width;
        int k = 0;
        for (int i = 0; i < m_iWidth; i++) {
            PackUv(pAStrip->Uvs, k, uvs[row]);
            PackUv(pAStrip->Uvs, k + 1, uvs[nextRow]);
            k += 2;
            row++;
            nextRow++;
        }
    }
    m_bUpdate = 1;
}

// Packs each strip's two rows of vertices and colours, interleaved, into the buffer not in use.
void cPS2GridMesh::Update(t3Vector* verts, t3Vector* colours)
{
    int buffer = 0;
    if (m_ActiveHandle == 0) {
        buffer = 1;
    }
    for (int strip = 0; strip < m_iNumStrip; strip++) {
        int width = m_iWidth;
        tGridStrip* pAStrip = &Strips[buffer][strip];
        int row = strip * width;
        int nextRow = row + width;
        int k = 0;
        for (int i = 0; i < m_iWidth; i++) {
            PackColour(pAStrip->Colours, k, colours[row]);
            PackVertex(pAStrip->Verts, k, verts[row]);
            PackColour(pAStrip->Colours, k + 1, colours[nextRow]);
            PackVertex(pAStrip->Verts, k + 1, verts[nextRow]);
            k += 2;
            row++;
            nextRow++;
        }
    }
    m_bUpdate = 1;
}

// Packs each strip's two rows of vertices, colours and UVs, interleaved, into the buffer not in use, or into both the
// first time.
void cPS2GridMesh::Update(t3Vector* verts, t3Vector* colours, t2Vector* uvs)
{
    int first = 0;
    if (m_ActiveHandle < 0) {
        m_ActiveHandle = 0;
        first = 1;
    }
    int buffer = 0;
    if (m_ActiveHandle == 0) {
        buffer = 1;
    }
    int strip;
    for (strip = 0; strip < m_iNumStrip; strip++) {
        tGridStrip* pAStrip = &Strips[buffer][strip];
        int row = strip * m_iWidth;
        int nextRow = row + m_iWidth;
        int k = 0;
        for (int i = 0; i < m_iWidth; i++) {
            PackUv(pAStrip->Uvs, k, uvs[row]);
            PackColour(pAStrip->Colours, k, colours[row]);
            PackVertex(pAStrip->Verts, k, verts[row]);
            PackUv(pAStrip->Uvs, k + 1, uvs[nextRow]);
            PackColour(pAStrip->Colours, k + 1, colours[nextRow]);
            PackVertex(pAStrip->Verts, k + 1, verts[nextRow]);
            k += 2;
            row++;
            nextRow++;
        }
    }
    if (first) {
        buffer = 1;
        for (strip = 0; strip < m_iNumStrip; strip++) {
            tGridStrip* pAStrip = &Strips[buffer][strip];
            int row = strip * m_iWidth;
            int nextRow = row + m_iWidth;
            int k = 0;
            for (int i = 0; i < m_iWidth; i++) {
                PackUv(pAStrip->Uvs, k, uvs[row]);
                PackColour(pAStrip->Colours, k, colours[row]);
                PackVertex(pAStrip->Verts, k, verts[row]);
                PackUv(pAStrip->Uvs, k + 1, uvs[nextRow]);
                PackColour(pAStrip->Colours, k + 1, colours[nextRow]);
                PackVertex(pAStrip->Verts, k + 1, verts[nextRow]);
                k += 2;
                row++;
                nextRow++;
            }
        }
    }
    m_bUpdate = 1;
}

void cPS2GridMesh::Render(const t4Matrix* instanceMatrix, const tMaterialBlockRecord* materials, t4Matrix* textureMatrix)
{
    Render(instanceMatrix, materials->Materials[0].m_pMaterial->Textures[0], textureMatrix);
}

// Shows the strip buffer that was updated last, then queues the grid: the instance's matrix, the texture's and a call to the
// current strip buffer.
void cPS2GridMesh::Render(const t4Matrix* instanceMatrix, int texture, t4Matrix* textureMatrix)
{
    int update = m_bUpdate;
    Unknown54->Unknown10 = m_pGfxMan->Unknown6C4;
    if (update) {
        m_bUpdate = 0;
        m_ActiveHandle = (m_ActiveHandle + 1) & 1;
    }
    m_pGfxMan->ComputeNetMatrix();
    tDrawState* state = m_pGfxMan->mCurrentDrawState;
    if (state->Unknown10 != 5 || state->Unknown00 != 0) {
        state->Unknown10 = 5;
        state->Unknown00 = 0;
        m_pGfxMan->mDrawStateDirty = true;
    }
    m_pGfxMan->SetBlendMode(3);
    m_pGfxMan->SetTexture(texture, 0);
    unsigned long long* start = m_pGfxMan->VifPtr;
    const unsigned long long* matrix = ps2_ptr_cast<const unsigned long long*>(instanceMatrix);
    const unsigned long long* uvMatrix = ps2_ptr_cast<const unsigned long long*>(textureMatrix);
    start[0] = 0x1000000C;
    start[1] = 0;
    start[2] = 0;
    start[3] = 0x6C0B800000000000;
    start[4] = matrix[0];
    start[5] = matrix[1];
    start[6] = matrix[2];
    start[7] = matrix[3];
    start[8] = matrix[4];
    start[9] = matrix[5];
    start[10] = matrix[6];
    start[11] = matrix[7];
    start[12] = uvMatrix[0];
    start[13] = uvMatrix[1];
    start[14] = uvMatrix[2];
    start[15] = uvMatrix[3];
    start[16] = uvMatrix[4];
    start[17] = uvMatrix[5];
    start[18] = uvMatrix[8];
    start[19] = uvMatrix[9];
    start[20] = uvMatrix[10];
    start[21] = uvMatrix[11];
    start[22] = uvMatrix[12];
    start[23] = uvMatrix[13];
    start[24] = uvMatrix[14];
    start[25] = uvMatrix[15];
    start[26] = static_cast<unsigned long long>(ps2_ptr_cast<unsigned int>(Packets[m_ActiveHandle])) << 32 | 0x50000000;
    start[27] = 0;
    unsigned long long* end = start + 28;
    m_pGfxMan->VifPtr = end + 2;
    m_pGfxMan->AddDMAToWorld(start, end, false);
}

// Splits the strips into chunks of at most 0xDD quadwords, then totals the DMA packet quadwords of one buffer.
int cPS2GridMesh::GetPacketSize(int numStrip, int stripLen)
{
    int step = stripLen * 3 + 1;
    NumChunks = 0;
    Chunks[0].NumStrips = 0;
    Chunks[0].NumVertices = 0;
    do {
        if (NumChunks == 0) {
            Chunks[NumChunks].Size = 12;
        } else {
            Chunks[NumChunks].Size = 1;
        }
        Chunks[NumChunks].Size += Chunks[NumChunks].NumStrips;
        Chunks[NumChunks].Size += Chunks[NumChunks].NumVertices * 3;
        int size = Chunks[NumChunks].Size + step;
        if (size < 0xDE) {
            Chunks[NumChunks].Size = size;
            numStrip--;
            Chunks[NumChunks].NumStrips++;
            Chunks[NumChunks].NumVertices += stripLen;
            if (numStrip == 0) {
                NumChunks++;
            }
        } else {
            NumChunks++;
            Chunks[NumChunks].NumStrips = 0;
            Chunks[NumChunks].NumVertices = 0;
        }
    } while (numStrip > 0);
    BufferQwc = 1;
    for (int i = 0; i < NumChunks; i++) {
        // Each array's size in quadwords, rounded up (bytes / 16 plus one for a remainder).
        int total = 4;
        total += ((Chunks[i].NumStrips * 2) & 15 ? 1 : 0) + (Chunks[i].NumStrips * 2) / 16;
        total += 3;
        total += ((Chunks[i].NumVertices * 4) & 15 ? 1 : 0) + (Chunks[i].NumVertices * 4) / 16;
        total += 3;
        total += ((Chunks[i].NumVertices * 6) & 15 ? 1 : 0) + (Chunks[i].NumVertices * 6) / 16;
        total += 1;
        total += ((Chunks[i].NumVertices * 6) & 15 ? 1 : 0) + (Chunks[i].NumVertices * 6) / 16;
        total += 1;
        BufferQwc += total;
    }
    BufferQwc += 2;
    return BufferQwc << 4;
}

// A VIF UNPACK code: VU address, element count, FLG bit (address relative to TOPS) and the command byte, as the
// high word (SSX 3's).
static inline unsigned int VifUnpackCode(int addr, int num, int flg, unsigned int cmd)
{
    return (addr | cmd) | ((num << 16) | (flg << 15));
}

// Builds one strip buffer's DMA packet in mem (a VIF unpack of the strip lengths, UVs, colours and vertices for each
// chunk, then the program call) and points the strips at their data in it.
void cPS2GridMesh::BuildPacket(int numStrip, int stripLen, tGridStrip* strips, char* mem)
{
    unsigned int first = ps2_ptr_cast<unsigned int>(D_130) >> 3;
    unsigned int next = ps2_ptr_cast<unsigned int>(D_1E0) >> 3;
    MEM_fill(mem, 0, BufferQwc << 4);
    unsigned long long* p = ps2_ptr_cast<unsigned long long*>(mem);
    int strip = 0;
    // The packet's quadwords. Nothing reads them: of each sum retail still works out `size & 15`.
    int qwc = 0;
    unsigned long long nreg = 3;
    unsigned long long prim = 0x5C;
    unsigned long long regs = 0x412;
    *p++ = (BufferQwc - 3) | 0x10000000;
    *p++ = 0;
    for (int i = 0; i < NumChunks; i++) {
        int base = i == 0 ? 0xB : 0;
        *p++ = 0x0100010100000000;
        *p++ = static_cast<unsigned long long>(static_cast<unsigned int>(base) | 0x6C028000) << 32;
        *p++ = static_cast<unsigned long long>(Chunks[i].NumVertices) | (1UL << 15) | (1UL << 46) | (prim << 47) |
               (nreg << 60);
        *p++ = regs;
        *p++ = Chunks[i].NumStrips;
        *p++ = Chunks[i].NumVertices;
        *p++ = 0x0100010100000000;
        *p++ = static_cast<unsigned long long>(VifUnpackCode(base + 2, Chunks[i].NumStrips, 1, 0x66000000)) << 32;
        unsigned char* lengths = ps2_ptr_cast<unsigned char*>(p);
        for (int j = 0; j < Chunks[i].NumStrips; j++) {
            *lengths++ = static_cast<unsigned char>(stripLen) * 3;
            *lengths++ = 0;
        }
        int lengthQwords = (Chunks[i].NumStrips * 2) / 16;
        unsigned long long* uvCode = p + ((Chunks[i].NumStrips * 2) & 15 ? lengthQwords + 1 : lengthQwords) * 2;
        qwc += (Chunks[i].NumStrips * 2) & 15 ? (Chunks[i].NumStrips * 2) / 16 + 1 : (Chunks[i].NumStrips * 2) / 16;
        int colourBase = base + 1;
        int vertBase = base + 2;
        int offset = Chunks[i].NumStrips + 2;
        int uvAddr = base + offset;
        int colourAddr = colourBase + offset;
        int vertAddr = vertBase + offset;
        uvCode[0] = 0x3000000005000000;
        uvCode[1] = 0;
        uvCode[2] = 0x0000100000001000;
        uvCode[3] = 0x5050505020000000;
        uvCode[4] = 0x0100010300000000;
        uvCode[5] = static_cast<unsigned long long>(VifUnpackCode(uvAddr, Chunks[i].NumVertices, 1, 0x75000000)) << 32;
        p = uvCode + 6;
        short* uvs = ps2_ptr_cast<short*>(p);
        int uvQwords = (Chunks[i].NumVertices * 4) / 16;
        unsigned long long* colourCode = p + ((Chunks[i].NumVertices * 4) & 15 ? uvQwords + 1 : uvQwords) * 2;
        qwc += (Chunks[i].NumVertices * 4) & 15 ? (Chunks[i].NumVertices * 4) / 16 + 1 : (Chunks[i].NumVertices * 4) / 16;
        colourCode[0] = 0x3000000005000000;
        colourCode[1] = 0;
        colourCode[2] = 0x0000800000000000;
        colourCode[3] = 0x4040404020000000;
        colourCode[4] = 0x0100010300000000;
        colourCode[5] = static_cast<unsigned long long>(VifUnpackCode(colourAddr, Chunks[i].NumVertices, 1, 0x79000000))
                        << 32;
        p = colourCode + 6;
        short* colours = ps2_ptr_cast<short*>(p);
        int colourQwords = (Chunks[i].NumVertices * 6) / 16;
        unsigned long long* vertCode = p + ((Chunks[i].NumVertices * 6) & 15 ? colourQwords + 1 : colourQwords) * 2;
        qwc += (Chunks[i].NumVertices * 6) & 15 ? (Chunks[i].NumVertices * 6) / 16 + 1 : (Chunks[i].NumVertices * 6) / 16;
        vertCode[0] = 0x0100010300000000;
        vertCode[1] = static_cast<unsigned long long>(VifUnpackCode(vertAddr, Chunks[i].NumVertices, 1, 0x79000000)) << 32;
        p = vertCode + 2;
        short* verts = ps2_ptr_cast<short*>(p);
        int vertQwords = (Chunks[i].NumVertices * 6) / 16;
        unsigned long long* callCode = p + ((Chunks[i].NumVertices * 6) & 15 ? vertQwords + 1 : vertQwords) * 2;
        qwc += (Chunks[i].NumVertices * 6) & 15 ? (Chunks[i].NumVertices * 6) / 16 + 1 : (Chunks[i].NumVertices * 6) / 16;
        if (i == 0) {
            callCode[0] = 0;
            callCode[1] = static_cast<unsigned long long>(first | 0x14000000) << 32;
            p = callCode + 2;
        } else {
            callCode[0] = 0;
            callCode[1] = static_cast<unsigned long long>(next | 0x14000000) << 32;
            p = callCode + 2;
        }
        for (int j = 0; j < Chunks[i].NumStrips; j++) {
            int vertex = j * stripLen;
            strips[strip].cnt = stripLen;
            strips[strip].Uvs = uvs + vertex * 2;
            strips[strip].Colours = colours + vertex * 3;
            strips[strip].Verts = verts + vertex * 3;
            strip++;
        }
    }
    *p++ = 0x60000001;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0x0100010100000000;
}

void cPS2GraphicsMan::SetLensFXCallBack(void (*callback)(void* data), void* data)
{
    m_lensFxCallback = callback;
    m_lensFxCallbackArg = data;
}

// Builds each blended matrix as the weighted sum of its bone matrices.
void cPS2GraphicsMan::GenerateBlendedMatrices(const t4Matrix* matrices, int* partOffsets, const tMdfBlendedMatrix* table,
                                              int count, t4Matrix* out)
{
    if (!out) {
        out = BlendedMats;
    }
    for (int i = 0; i < count; i++) {
        const tMdfBlendedMatrix* entry = &table[i];
        t4Matrix* blended = &out[i];
        const tMdfBlendedMatrixComponent* component = entry->m_matrixList;
        *blended = matrices[partOffsets[component->m_iPartId] + component->m_iMatrixId];
        *blended *= component->m_iWeight / 100.0f;
        component++;
        for (int j = 1; j < entry->m_iNumMatrices; j++) {
            t4Matrix matrix = matrices[partOffsets[component->m_iPartId] + component->m_iMatrixId];
            matrix *= component->m_iWeight / 100.0f;
            *blended = *blended + matrix;
            component++;
        }
    }
}

void cPS2GridMesh::PackUv(short* uvs, int index, const t2Vector& uv)
{
    uvs[index * 2 + 0] = static_cast<int>(uv.Vector.X * 4096.0f);
    uvs[index * 2 + 1] = static_cast<int>(uv.Vector.Y * 4096.0f);
}

void cPS2GridMesh::PackColour(short* verts, int index, const t3Vector& pos)
{
    int i = index * 3;
    verts[i] = static_cast<int>(pos.Vector.X * 32767.0f);
    verts[i + 1] = static_cast<int>(pos.Vector.Y * 32767.0f);
    verts[i + 2] = static_cast<int>(pos.Vector.Z * 32767.0f);
}

void cPS2GridMesh::PackVertex(short* verts, int index, const t3Vector& pos)
{
    int i = index * 3;
    verts[i] = static_cast<int>(pos.Vector.X * 32767.0f);
    verts[i + 1] = static_cast<int>(pos.Vector.Y * 32767.0f);
    verts[i + 2] = static_cast<int>(pos.Vector.Z * 32767.0f);
}





int cPS2GraphicsMan::GetOutCode(const t4Vector& pos)
{
    ComputeNetMatrix();
    t4Vector point = ScreenNetMatrix * pos;
    point.w() = 1.0f / point.w();
    point.x() *= point.w();
    point.y() *= point.w();
    return projOutCode(point);
}


void cPS2GraphicsMan::AddDMAToWorld(unsigned long long* start, unsigned long long* end, bool flag)
{
    if (mDrawStateDirty) {
        mDrawStateMan->setState(mCurrentDrawState);
        mDrawStateDirty = false;
    }
    if (mDrawStateDirty2 != 0) {
        mDrawStateMan->SetTextures(mCurrentDrawState->Unknown08, mCurrentDrawState->Unknown0A);
        mDrawStateDirty2 = 0;
    }
    mDrawStateMan->AddDMA(start, end, flag);
}

void cPS2GraphicsMan::ApplyDrawState()
{
    if (mDrawStateDirty) {
        mDrawStateMan->setState(mCurrentDrawState);
        mDrawStateDirty = false;
    }
    if (mDrawStateDirty2 != 0) {
        mDrawStateMan->SetTextures(mCurrentDrawState->Unknown08, mCurrentDrawState->Unknown0A);
        mDrawStateDirty2 = 0;
    }
}

void cPS2GraphicsMan::SetTVDisplayFormat(const tTVDisplayFormat& format)
{
    mTVDisplayFormat = format;
}

float cPS2GraphicsMan::GetViewportFOV()
{
    return ViewportStack[mViewportStackIdx].FOV;
}

tViewportWindow cPS2GraphicsMan::GetViewportWindow()
{
    const tViewportEntry& entry = ViewportStack[mViewportStackIdx];
    return tViewportWindow(static_cast<int>(entry.WindowX), static_cast<int>(entry.WindowY),
                           static_cast<int>(entry.WindowW), static_cast<int>(entry.WindowH));
}

// Sets the top viewport's window, kept inside the TV's safe area, and its scissor.
void cPS2GraphicsMan::SetViewportWindow(float x, float y, float w, float h)
{
    switch (mTVDisplayFormat.mDisplayFormat) {
    case GM_FULLSCREEN:
    case GM_WIDESCREEN:
    case GM_ANIMORPHIC: {
        float top = mTVDisplayFormat.mfTVYOffset * GetScreenHeight();
        if (y < top) {
            y = top;
        }
        float bottom = mTVDisplayFormat.mfTVYScale * GetScreenHeight();
        if (bottom < h) {
            h = bottom;
        }
        break;
    }
    }
    ViewportStack[mViewportStackIdx].WindowX = x;
    ViewportStack[mViewportStackIdx].WindowY = y;
    ViewportStack[mViewportStackIdx].WindowW = w;
    ViewportStack[mViewportStackIdx].WindowH = h;
    Scissor.X = bracket(0, EA::Math::floatToInt(x), GetScreenWidth() - 1);
    Scissor.Y = bracket(0, EA::Math::floatToInt(y), GetScreenHeight() - 1);
    Scissor.W = bracket(0, EA::Math::floatToInt(w), GetScreenWidth() - Scissor.X);
    Scissor.H = bracket(0, EA::Math::floatToInt(h), GetScreenHeight() - Scissor.Y);
    mDrawStateMan->SetScissor(&Scissor);
}

void cPS2GraphicsMan::PopViewport()
{
    mViewportStackIdx--;
    tViewportEntry* entry = &ViewportStack[mViewportStackIdx];
    SetViewportWindow(entry->WindowX, entry->WindowY, entry->WindowW, entry->WindowH);
    if (entry->Projection != PROJECTION_PERSPECTIVE) {
        SetViewportOrthographic(entry->Left, entry->Top, entry->Right, entry->Bottom, entry->NearZ, entry->FarZ);
    } else {
        SetViewportPerspective(entry->FOV, entry->NearZ, entry->FarZ);
    }
}

void cPS2GraphicsMan::PushViewport()
{
    ViewportStack[mViewportStackIdx + 1] = ViewportStack[mViewportStackIdx];
    mViewportStackIdx++;
}

unsigned int cPS2GraphicsMan::GetScreenHeight()
{
    return DisplayModes[CurrentDisplayMode].FrameHeight;
}

unsigned int cPS2GraphicsMan::GetScreenWidth()
{
    return DisplayModes[CurrentDisplayMode].FrameWidth;
}

int cPS2GraphicsMan::GetDisplayMode()
{
    return CurrentDisplayMode;
}

const char* cPS2GraphicsMan::GetDisplayModeName(int mode)
{
    return DisplayModes[mode].Name;
}

int cPS2GraphicsMan::GetNumDisplayModes()
{
    return NumDisplayModes;
}

bool cPS2GridMesh::IsOk()
{
    return mbOK;
}







void cPS2GraphicsMan::SetScreenClearColour(const tRGB& colour)
{
    ScreenClearColour = static_cast<unsigned int>(colour.R * 255.0f) |
                        static_cast<unsigned int>(colour.G * 255.0f) << 8 |
                        static_cast<unsigned int>(colour.B * 255.0f) << 16;
}

void cPS2GraphicsMan::PageFlip(bool flag)
{
    FlipDisplayBuffers(flag, true);
}

// Waits for the next vertical sync and returns the field being displayed (GS_CSR bit 13).
int cPS2GraphicsMan::WaitVSync()
{
    return 0;
}

int cPS2GraphicsMan::GetCurrentField()
{
    return 0;
}


void cPS2GraphicsMan::AddProjectiveTexture(const t4Vector* vector, const t4Matrix* first, const t4Matrix* second, float value,
                                    int index)
{
    mBezierMan->QueueProjectiveTexture(vector, first, second, value, index);
}

void cPS2GraphicsMan::addPatch(tPatchRecord* patch, const unsigned char* lod, const tPatchCacheRef* cache, bool flag)
{
    mBezierMan->AddPatch(patch, lod, cache, flag);
}

void cPS2GraphicsMan::drawPatches()
{
    mBezierMan->DrawPatches(this);
}

void cPS2GraphicsMan::clearPatches()
{
    mBezierMan->ClearPatches();
}

void cPS2GraphicsMan::SetLightMats(const tLightMats& mats)
{
    LightMatrix0 = mats.Matrix0;
    LightMatrix1 = mats.Matrix1;
}

bool cPS2GraphicsMan::IsRenderIdle()
{
    return func_001E40F0();
}

bool cPS2GraphicsMan::IsRenderReady()
{
    return IsFrameReady();
}


void cPS2GraphicsMan::SetFixAlpha(unsigned char value, int selector)
{
    if (selector == 0) {
        if (mCurrentDrawState->Unknown0C != value) {
            mCurrentDrawState->Unknown0C = value;
            mDrawStateDirty = true;
        }
    } else {
        if (mCurrentDrawState->Unknown0D != value) {
            mCurrentDrawState->Unknown0D = value;
            mDrawStateDirty = true;
        }
    }
}

void cPS2GraphicsMan::func_001E91E8(int mode, int context)
{
    tDrawState* state;
    switch (mode) {
    case 1:
        state = mCurrentDrawState;
        if (state->Unknown17 != 6 || state->Unknown15 != 3) {
            state->Unknown15 = 3;
            state->Unknown17 = 6;
            mDrawStateDirty = true;
        }
        break;
    case 2:
        state = mCurrentDrawState;
        if (state->Unknown17 != 7 || state->Unknown15 != 3) {
            state->Unknown15 = 3;
            state->Unknown17 = 7;
            mDrawStateDirty = true;
        }
        break;
    case 0:
        state = mCurrentDrawState;
        if (state->Unknown17 != 3 || state->Unknown15 != 0) {
            state->Unknown15 = 0;
            state->Unknown17 = 3;
            mDrawStateDirty = true;
        }
        break;
    case 4:
        state = mCurrentDrawState;
        if (state->Unknown17 != 9 || state->Unknown15 != 3) {
            state->Unknown15 = 3;
            state->Unknown17 = 9;
            mDrawStateDirty = true;
        }
        break;
    case 5:
        state = mCurrentDrawState;
        if (state->Unknown17 != 0xA || state->Unknown15 != 3) {
            state->Unknown15 = 3;
            state->Unknown17 = 0xA;
            mDrawStateDirty = true;
        }
        break;
    case -1:
    case 3:
        state = mCurrentDrawState;
        if (state->Unknown17 != 1 || state->Unknown15 != 3) {
            state->Unknown15 = 3;
            state->Unknown17 = 1;
            mDrawStateDirty = true;
        }
        break;
    }
}

void cPS2GraphicsMan::SetTextureClamp(int value, int selector)
{
    tDrawState* state = mCurrentDrawState;
    if (selector == 0) {
        if (state->Unknown14 == value) {
            return;
        }
        state->Unknown14 = value;
        mDrawStateDirty = true;
        return;
    }
    if (state->Unknown16 != value) {
        state->Unknown16 = value;
        mDrawStateDirty = true;
    }
}

void cPS2GraphicsMan::SetTexture(int textureId, unsigned int context)
{
    tDrawState* state = mCurrentDrawState;
    if (context == 0) {
        if (state->Unknown08 != textureId) {
            state->Unknown08 = textureId;
            mDrawStateDirty2 = 1;
        }
        return;
    }
    if (state->Unknown0A != textureId) {
        state->Unknown0A = textureId;
        mDrawStateDirty2 = 1;
    }
}

void cPS2GraphicsMan::SetVu1Program(int value, int value2)
{
    tDrawState* state = mCurrentDrawState;
    unsigned long long* packet = ps2_ptr_cast<unsigned long long*>(value2);
    if (state->Unknown10 != value || state->Unknown00 != packet) {
        mDrawStateDirty = true;
        state->Unknown10 = value;
        state->Unknown00 = packet;
    }
}

void cPS2GraphicsMan::SetAlphaSort(int value, int value2)
{
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown0E != value || state->Unknown04 != value2) {
        state->Unknown0E = value;
        state->Unknown04 = value2;
        mDrawStateDirty = true;
    }
}

void cPS2GraphicsMan::SetBlendMode(int value)
{
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown15 != value || state->Unknown17 != value) {
        state->Unknown15 = value;
        state->Unknown17 = value;
        mDrawStateDirty = true;
    }
}

int cPS2GraphicsMan::GetDrawLayer()
{
    return mCurrentDrawState->Unknown0F;
}

void cPS2GraphicsMan::SetDrawLayer(int value)
{
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown0F != value) {
        state->Unknown0F = value;
        mDrawStateDirty = true;
    }
}

void cPS2GraphicsMan::SetPixelTest(int value, int value2, float f)
{
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown12 != value || state->Unknown13 != value2 || static_cast<float>(state->Unknown06) != f) {
        mDrawStateDirty = true;
        state->Unknown12 = value;
        state->Unknown13 = value2;
        state->Unknown06 = static_cast<short>(f * 128.0f);
    }
}

void cPS2GraphicsMan::SetDepthMask(int value)
{
    tDrawState* state = mCurrentDrawState;
    if (state->Unknown11 != value) {
        state->Unknown11 = value;
        mDrawStateDirty = true;
    }
}

void cPS2GraphicsMan::SetDrawState(const tDrawStateSettings& settings)
{
    SetDepthMask(settings.Unknown00);
    SetPixelTest(settings.Unknown04, settings.Unknown08, settings.Unknown0C);
    SetDrawLayer(settings.Unknown10);
    SetBlendMode(settings.Unknown14);
    SetAlphaSort(settings.Unknown18, settings.Unknown1C);
    SetTexture(settings.Unknown20, 0);
    SetTexture(settings.Unknown24, 1);
    SetTextureClamp(settings.Unknown28, 0);
    SetTextureClamp(settings.Unknown2C, 1);
}

void cPS2GraphicsMan::SetDefaultDrawState()
{
    mCurrentDrawState->setDefaults();
    mDrawStateDirty = true;
    mDrawStateDirty2 = 1;
    ApplyDrawState();
}

void cPS2GraphicsMan::PopDrawState()
{
    mCurrentDrawState--;
    mDrawStateDepth--;
    mDrawStateDirty = true;
    mDrawStateDirty2 = 1;
}

// Pushes a copy of the draw state (the implicit assignment keeps the destination's vtable pointer).
void cPS2GraphicsMan::PushDrawState()
{
    mCurrentDrawState[1] = mCurrentDrawState[0];
    mCurrentDrawState++;
    mDrawStateDepth++;
}

void cPS2GraphicsMan::RotateView(float angle, const t4Vector& axis)
{
    rotateMatrix(*CurrentView, axis, angle);
    NetMatrixValid = 0;
}

void cPS2GraphicsMan::TranslateView(const t4Vector& translation)
{
    CurrentView->translate(translation);
    NetMatrixValid = 0;
}

void cPS2GraphicsMan::IdentityView()
{
    *CurrentView = t4Matrix::Identity;
    NetMatrixValid = 0;
}

void cPS2GraphicsMan::AppendView(const t4Matrix& view)
{
    *CurrentView *= view;
    NetMatrixValid = 0;
}

const t4Matrix& cPS2GraphicsMan::GetView()
{
    return *CurrentView;
}

void cPS2GraphicsMan::SetView(const t4Matrix& view)
{
    *CurrentView = view;
    NetMatrixValid = 0;
}

// A view looking from position with the three angles, turned so that z is up.
void cPS2GraphicsMan::SetView(float xAngle, float zAngle, float yAngle, const t4Vector& position)
{
    *CurrentView = t4Matrix::Identity;
    CurrentView->Rows[1].y() = 0.0f;
    CurrentView->Rows[2].y() = 1.0f;
    CurrentView->Rows[1].z() = 1.0f;
    CurrentView->Rows[2].z() = 0.0f;
    rotateMatrix(*CurrentView, t4Vector(1.0f, 0.0f, 0.0f, 0.0f), -xAngle);
    rotateMatrix(*CurrentView, t4Vector(0.0f, 0.0f, 1.0f, 0.0f), -zAngle);
    rotateMatrix(*CurrentView, t4Vector(0.0f, 1.0f, 0.0f, 0.0f), -yAngle);
    t4Vector offset = -1.0f * position;
    offset.Vector.W = -offset.Vector.W;
    CurrentView->translate(offset);
    NetMatrixValid = 0;
}

void cPS2GraphicsMan::PopView()
{
    CurrentView--;
    mViewStackIdx--;
    NetMatrixValid = 0;
}

void cPS2GraphicsMan::PushView()
{
    CurrentView[1] = CurrentView[0];
    CurrentView++;
    mViewStackIdx++;
}

void cPS2GraphicsMan::SetShinyBoarder(bool shiny)
{
    mShinyBoarder = shiny;
}

int cPS2GraphicsMan::GS_ID()
{
    return 0x55; // what a PS2's GS reports
}

int cPS2GraphicsMan::GS_Revision()
{
    return 0;
}

void cPS2GraphicsMan::func_001E9F48(int value)
{
    Unknown640 = static_cast<tUnknown640>(value);
}

void cPS2GraphicsMan::func_001E9F50(int value)
{
    Unknown644 = value;
}

void cPS2GraphicsMan::func_001E9F58(int value)
{
    Unknown648 = value;
}

float cPS2GraphicsMan::GetFilterBrightness()
{
    return FilterBrightness;
}

void cPS2GraphicsMan::SetFilterBrightness(float brightness)
{
    FilterBrightness = bracket(0.0f, brightness, 2.0f);
}

void cPS2GraphicsMan::DisableFilter()
{
    FilterEnabled = false;
}

void cPS2GraphicsMan::EnableFilter()
{
    FilterEnabled = true;
}

int cPS2GraphicsMan::GetPSMFormat()
{
    return mFramePSM;
}

int cPS2GraphicsMan::GetFrameBufferWidth()
{
    return FrameBufferWidth;
}

int cPS2GraphicsMan::func_001E9FD0()
{
    return Unknown6D4;
}

void cPS2GraphicsMan::SetMinFlipWait(int wait)
{
    MinFlipWait = wait;
}

void* cPS2GraphicsMan::GetDrawStateMan()
{
    return mDrawStateMan;
}

cPS2TexMan* cPS2GraphicsMan::GetTextureMan()
{
    return mTexMan;
}

void* cPS2GraphicsMan::getCurrentFrameCount()
{
    return ps2_ptr_cast<void*>(Unknown6C4);
}

unsigned char cPS2GraphicsMan::GetAlphaSort()
{
    return mCurrentDrawState->Unknown0E;
}

unsigned char cPS2GraphicsMan::GetBlendMode()
{
    return mCurrentDrawState->Unknown15;
}

const tTVDisplayFormat& cPS2GraphicsMan::GetTVDisplayFormat()
{
    return mTVDisplayFormat;
}

void cPS2GraphicsMan::SetViewportWindow(const tViewportWindow& window)
{
    SetViewportWindow(static_cast<float>(window.X), static_cast<float>(window.Y), static_cast<float>(window.W),
                      static_cast<float>(window.H));
}

cBezierMan* cPS2GraphicsMan::GetBezierMan()
{
    return mBezierMan;
}


































// The unit's .data, at the end of the file (doc/data_sections.md).
#include "render/ps2graphicsman.h"

tDisplayMode modes[1] = { { "", 512, 448, 1, 0x31, 1 } };
int D_0033F0AC = 0;
