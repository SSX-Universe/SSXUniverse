// Copied from SSX 3 (the decomp's src/inline/ps2graphicsman_3950C0.cpp).
#include "common.h"
#include "eamath.h"
#include "render/ps2graphicsman.h"

namespace ssx::online::ssx3::game {
// eamath.h first, so that the header's view inlines can inline t4Matrix::rotate.

// The compiler-generated assignment, out of line: every member in order. Its body stays in this unit:
// render/ps2graphicsman's PushViewport calls it, and from the header GCC inlines it there.
cPS2GraphicsMan::sViewportStack& cPS2GraphicsMan::sViewportStack::operator=(const sViewportStack& other)
{
    Window.X = other.Window.X;
    Window.Y = other.Window.Y;
    Window.W = other.Window.W;
    Window.H = other.Window.H;
    NearZ = other.NearZ;
    FarZ = other.FarZ;
    FOV = other.FOV;
    ZBias = other.ZBias;
    Orthographic = other.Orthographic;
    CurrentFarZ = other.CurrentFarZ;
    CurrentFOV = other.CurrentFOV;
    SortZRange = other.SortZRange;
    ScreenMin = other.ScreenMin;
    ScreenMax = other.ScreenMax;
    SortZScale = other.SortZScale;
    ScreenMatrix = other.ScreenMatrix;
    ViewMatrix = other.ViewMatrix;
    GuardBandProjMatrix = other.GuardBandProjMatrix;
    GuardBandMatrix = other.GuardBandMatrix;
    GuardBandScale = other.GuardBandScale;
    GuardBandOffset = other.GuardBandOffset;
    ProjMatrix = other.ProjMatrix;
    CurrentNetMatrix = other.CurrentNetMatrix;
    ScreenScale = other.ScreenScale;
    ScreenOffset = other.ScreenOffset;
    Scissor = other.Scissor;
    ScissorIndex = other.ScissorIndex;
    return *this;
}

// cPS2GraphicsMan's implicit destructor (the class declares none; it only calls cGraphicsMan's). GCC emits it
// with the class's vtable, so this unit compiles render/ps2graphicsman.h as its implementation to compare it.

// Kept in this unit: cGraphicsMan::construct calls it, and from the header GCC inlines it there.
cPS2GraphicsMan::cPS2GraphicsMan()
{
}

void cPS2GraphicsMan::SetFilterBrightness(float brightness)
{
    float level = 0.0f;
    float max = 2.0f;
    if (brightness >= 0.0f) {
        level = ps2_min(brightness, max);
    }
    FilterBrightness = level;
}

// The body of AddDMAToWorld without the VifPtr step (DevvyDont's cPS2GraphicsMan_AddDMAToWorld, structure only):
// queues the packet from start to end with the current draw state, unless the defer manager already holds 0xA28.
void cPS2GraphicsMan::AddDMAToWorldNoVif(uint64_t* start, uint64_t* end, bool flag)
{
    sDrawState* drawState = m_pCurrentDrawState;
    cPS2DeferManager* deferMan = mpDeferMan;
    if (deferMan->mNumSubmitDMA < 0xA28) {
        drawState->Unknown8 = (drawState->Unknown8 & ~0x1F) | (deferMan->mActivePortIndex & 0x1F);
        int unknown = deferMan->mCurViewState;
        // The packet is written through the uncached alias of the packet array (address | 0x30000000), so the index
        // is added to the aliased address.
        tDeferPacket* packet = ps2_ptr_cast<tDeferPacket*>(
            reinterpret_cast<char*>(deferMan->Packets) + (deferMan->mNumSubmitDMA++ << 7));
        packet->DrawState = *drawState;
        packet->Start = start;
        packet->End = end;
        packet->ViewState = unknown;
        packet->Flag = flag;
    }
}

// The GS chip's revision (GS_CSR bits 16-23).
int cPS2GraphicsMan::GS_Revision()
{
    return (*reinterpret_cast<volatile uint64_t*>(0x12001000) >> 16) & 0xFF;
}

// The GS chip's ID (GS_CSR bits 24-31).
int cPS2GraphicsMan::GS_ID()
{
    return (*reinterpret_cast<volatile uint64_t*>(0x12001000) >> 24) & 0xFF;
}

// Kept in this unit: GetNetMatrix (in the header) calls it, and from the header GCC inlines it there.
void cPS2GraphicsMan::updateNetMat()
{
    if (!NetMatrixValid) {
        ComputeNetMatrix();
    }
}

// A view looking from position with the three angles (rotations about x, z and y, in that order; the world is
// turned so that z is up).
void cPS2GraphicsMan::SetView(float xAngle, float zAngle, float yAngle, const t4Vector& position)
{
    *CurrentView = t4Matrix::Identity;
    CurrentView->Matrix.M[1][1] = 0.0f;
    CurrentView->Matrix.M[2][1] = 1.0f;
    CurrentView->Matrix.M[1][2] = 1.0f;
    CurrentView->Matrix.M[2][2] = 0.0f;
    CurrentView->rotate(t4Vector::XAxis, -xAngle);
    CurrentView->rotate(t4Vector::ZAxis, -zAngle);
    CurrentView->rotate(t4Vector::YAxis, -yAngle);
    t4Vector offset = position * -1.0f;
    offset.w = -offset.w;
    // The offset row becomes offset * the view (offset.x * row 0 + offset.y * row 1 + offset.z * row 2 + offset.w * row 3),
    // which is what translate computes, in the same order retail's VU0 code summed it.
    CurrentView->translate(offset);
    NetMatrixValid = 0;
}

void cPS2GraphicsMan::RotateView(float angle, const t4Vector& axis)
{
    CurrentView->rotate(axis, angle);
    NetMatrixValid = 0;
}

// The integer depth-sort key of a point: rebuilds the matrices first when they are stale, then transforms the
// point by the 0x58A0 matrix, scales its w by the vector at 0x5920 (w), clamps it to 0..its x and converts it
// (DevvyDont's cPS2GraphicsMan_CalcSortZ; retail did the maths in one hand-written VU0 block).
int cPS2GraphicsMan::CalcSortZ(const t4Vector& point)
{
    int64_t sortZ;
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    // The point through the net matrix (point.x * row 0 + ... + point.w * row 3); only its w is used.
    t4Vector projected = CurrentNetMatrix * point;
    float depth = projected.w * SortZScale.w;
    // Clamped to 0..Unknown5920.x (a NaN becomes 0, as fMax returns its second operand then).
    depth = EA::Math::fMax(depth, 0.0f);
    depth = EA::Math::fMin(depth, SortZScale.x);
    // Truncated to an integer (saturating at 0x7FFFFFFF like retail's conversion); retail returned it through a
    // 16-bit VU0 integer register, so only the low 16 bits are kept.
    int whole = depth >= 2147483648.0f ? 0x7FFFFFFF : (int)depth;
    sortZ = (int64_t)(whole & 0xFFFF);
    return (int)sortZ;
}

bool cPS2GraphicsMan::IsRenderReady()
{
    return IsFrameReady();
}

bool cPS2GraphicsMan::IsRenderIdle()
{
    return IsFlipIdle();
}

// The GS control and status register (GS_CSR). Bit 13 is FIELD.
int cPS2GraphicsMan::GetCurrentField()
{
    return (*reinterpret_cast<volatile uint64_t*>(0x12001000) >> 13) & 1;
}

// Waits for the next vertical sync and returns the field being displayed (GS_CSR bit 13).
int cPS2GraphicsMan::WaitVSync()
{
    *reinterpret_cast<volatile uint64_t*>(0x12001000) = 8; // clear the VSync interrupt flag
    if (!(*reinterpret_cast<volatile uint64_t*>(0x12001000) & 8)) {
        uint64_t ready;
        // Retail padded each poll with three nops (a short delay between register reads); the port polls without it.
        // PORT TODO: GS_CSR (0x12001000) does not exist natively; this wait needs the platform's vsync/present wait.
        do {
            ready = *reinterpret_cast<volatile uint64_t*>(0x12001000) & 8;
        } while (!ready);
    }
    return (*reinterpret_cast<volatile uint64_t*>(0x12001000) >> 13) & 1;
}

} // namespace ssx::online::ssx3::game
