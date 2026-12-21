// Copied from SSX 3 (the decomp's src/render/bxps2deferman.cpp).
#include "common.h"
#include "render/dmautil.h"
#include "render/ps2bezierman.h"
#include "render/ps2defermanager.h"
#include "render/ps2graphicsman.h"
#include "render/bxps2ds.h"

namespace ssx::online::ssx3::game {

static inline bool isSameMatrix(const t4Matrix& a, const t4Matrix& b)
{
    return a.Matrix.M[0][0] == b.Matrix.M[0][0] && a.Matrix.M[0][1] == b.Matrix.M[0][1] &&
           a.Matrix.M[0][2] == b.Matrix.M[0][2] && a.Matrix.M[0][3] == b.Matrix.M[0][3] &&
           a.Matrix.M[1][0] == b.Matrix.M[1][0] && a.Matrix.M[1][1] == b.Matrix.M[1][1] &&
           a.Matrix.M[1][2] == b.Matrix.M[1][2] && a.Matrix.M[1][3] == b.Matrix.M[1][3] &&
           a.Matrix.M[2][0] == b.Matrix.M[2][0] && a.Matrix.M[2][1] == b.Matrix.M[2][1] &&
           a.Matrix.M[2][2] == b.Matrix.M[2][2] && a.Matrix.M[2][3] == b.Matrix.M[2][3] &&
           a.Matrix.M[3][0] == b.Matrix.M[3][0] && a.Matrix.M[3][1] == b.Matrix.M[3][1] &&
           a.Matrix.M[3][2] == b.Matrix.M[3][2] && a.Matrix.M[3][3] == b.Matrix.M[3][3];
}

static inline bool isSameVector(const t4Vector& a, const t4Vector& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

// Finds the cached view state with the same projection, clip matrix and screen scale and offset as the one given
// (the graphics manager's, read as a tDeferViewState) and makes it current, or adds a copy (unnamed). There
// is no capacity check.
void cPS2DeferManager::SelectViewState(const t4Matrix* matrices)
{
    const tDeferViewState* in = reinterpret_cast<const tDeferViewState*>(matrices);
    mCurViewState = -1;
    for (int i = 0; i < mNumViewStates; i++) {
        if (isSameMatrix(ViewStates[i].ViewProj, in->ViewProj) && isSameMatrix(ViewStates[i].WorldClip, in->WorldClip) &&
            isSameVector(ViewStates[i].ScreenScale, in->ScreenScale) &&
            isSameVector(ViewStates[i].ScreenOffset, in->ScreenOffset)) {
            mCurViewState = i;
            break;
        }
    }
    if (mCurViewState < 0) {
        ViewStates[mNumViewStates].World = in->World;
        ViewStates[mNumViewStates].View = in->View;
        ViewStates[mNumViewStates].WorldView = in->WorldView;
        ViewStates[mNumViewStates].GuardScale = in->GuardScale;
        ViewStates[mNumViewStates].GuardOffset = in->GuardOffset;
        ViewStates[mNumViewStates].ViewProj = in->ViewProj;
        ViewStates[mNumViewStates].WorldClip = in->WorldClip;
        ViewStates[mNumViewStates].ScreenScale = in->ScreenScale;
        ViewStates[mNumViewStates].ScreenOffset = in->ScreenOffset;
        mCurViewState = mNumViewStates;
        mNumViewStates++;
    }
}

// Finds the scissor in the table and makes it current, or appends it (there is no capacity check).
void cPS2DeferManager::SetScissor(const tScissorRect& scissor)
{
    int i;
    mActivePortIndex = -1;
    for (i = 0; i < mNumPorts; i++) {
        if (mPorts[i].X == scissor.X && mPorts[i].Y == scissor.Y && mPorts[i].W == scissor.W &&
            mPorts[i].H == scissor.H) {
            mActivePortIndex = i;
            break;
        }
    }
    if (mActivePortIndex < 0) {
        mPorts[mNumPorts].X = scissor.X;
        mPorts[mNumPorts].Y = scissor.Y;
        mPorts[mNumPorts].W = scissor.W;
        mPorts[mNumPorts].H = scissor.H;
        mActivePortIndex = mNumPorts;
        mNumPorts++;
    }
}

void cPS2DeferManager::SetDrawState(const sDrawState& state)
{
    mCurDrawState = state;
}

// .data
unsigned int gDeferGSPacketA[48] = {0x0, 0x0, 0x0, 0x6C0B0006, 0x80, 0x80, 0x80, 0x80, 0x8000, 0x302E4000, 0x412, 0x0, 0x8000, 0x312E4000, 0x412, 0x0, 0x8000, 0x302EC000, 0x412, 0x0, 0x8000, 0x312EC000, 0x412, 0x0, 0x2, 0x1, 0x8, 0x8, 0x10, 0x8, 0x30, 0x18, 0x3, 0x2, 0xC, 0x12, 0x24, 0x18, 0x6C, 0x48, 0x4, 0x3, 0x10, 0x20, 0x40, 0x30, 0xC0, 0x90};
unsigned int gDeferGSPacketB[48] = {0x0, 0x0, 0x0, 0x6C02001F, 0x8000, 0x312E4000, 0x412, 0x0, 0x8000, 0x312EC000, 0x412, 0x0, 0x0, 0x0, 0x0, 0x6C0103C8, 0x8000, 0x302EC000, 0x412, 0x0, 0x0, 0x0, 0x0, 0x6C0103E4, 0x8000, 0x302EC000, 0x412, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0};

// Static DMA chains that upload and start the VU1 programs of the defer manager's draw types (no source names).
extern char D_0042E590[]; // type 1
extern char D_00430A80[]; // type 2
extern char D_00435BD0[]; // type 3
extern char D_00439A40[]; // type 4
extern char D_0043B3F0[]; // type 5
extern char D_00434990[]; // types 6 and 7

} // namespace ssx::online::ssx3::game
