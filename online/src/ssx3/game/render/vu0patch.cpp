// Copied from SSX 3 (the decomp's src/render/vu0patch.cpp).
#include "common.h"
#include "outside.h"
#include "eamath.h"
#include "render/vu0patch.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// The VU0 microprogram chain (data, no source name). Kept for reference; the port does not upload it.
extern char D_0043BD00[];

// Retail uploaded the VU0 microprogram chain D_0043BD00 through the VIF0 DMA channel (D0) and waited for it (devvy:
// vu0_uploadProgramChainA). The port has no VU0: the patch tesselation the microprogram did is C++ in LoadBasis
// below, so there is nothing to upload and this does nothing.
void tVu0Patch::UploadProgramChainA()
{
}

// The VU0 microprogram chain (data, no source name). Kept for reference; the port does not upload it.
extern char D_0043CCA0[];

// Retail uploaded the VU0 microprogram chain D_0043CCA0 (the tesselation's table of powers among it) through the VIF0
// DMA channel (D0) and waited for it (devvy: vu0_uploadProgramChainB). The port builds the table itself
// (PatchPowers below), so this does nothing.
void tVu0Patch::UploadProgramChainB()
{
}

// The 10 x 10 points of the last patch LoadBasis evaluated, in the order ReadResults copies them out (retail kept
// them in VU0 data memory at 0x11004200).
static t4Vector sPatchPoints[100];

// The tesselation's ten rows of powers (t^3, t^2, t, 1) for t = i / 9. Retail read them from a precomputed table
// (0x0043CCB8, uploaded with chain B) whose powers are rounded separately, not built by float multiplies; each is
// worked out in double here and rounded once to float.
// PORT TODO: assumed to be correctly rounded; check against the bits of the retail table at 0x0043CCB8.
static const t4Vector* PatchPowers()
{
    static t4Vector powers[10];
    static bool built = false;
    if (!built) {
        for (int i = 0; i < 10; i++) {
            double t = i / 9.0;
            powers[i] = t4Vector((float)(t * t * t), (float)(t * t), (float)t, 1.0f);
        }
        built = true;
    }
    return powers;
}

// Ported from DevvyDont's vu0_runProgramWithMatrices: retail loaded the patch's 16 basis rows (the four matrices
// from basis on) into VU0 and ran the tesselation microprogram. The port evaluates the patch here: for row i and
// column j of the 10 x 10 grid, point = sum over k of (basis[k] * powers[i]) * powers[j].k, where
// basis[k] * powers[i] = row 0 * p.x + row 1 * p.y + row 2 * p.z + row 3 * p.w of matrix k (the same evaluation
// as tBezierCache::BuildPositions and cWorldLine::IntersectSubPatch). ReadResults copies the points out.
// PORT TODO: the microprogram itself was not available; the grid order (i outer, the within-matrix direction) is
// inferred from how cWorldInt reads mVertex[u][v], and w is evaluated like x, y and z.
void tVu0Patch::LoadBasis(const t4Matrix* basis)
{
    const t4Vector* bm = reinterpret_cast<const t4Vector*>(basis);
    const t4Vector* powers = PatchPowers();
    t4Vector* out = sPatchPoints;
    t4Vector partial[4];
    for (int i = 0; i < 10; i++) {
        const t4Vector& row = powers[i];
        for (int k = 0; k < 4; k++) {
            partial[k] = bm[4 * k] * row.x + bm[4 * k + 1] * row.y + bm[4 * k + 2] * row.z + bm[4 * k + 3] * row.w;
        }
        for (int j = 0; j < 10; j++) {
            const t4Vector& column = powers[j];
            *out++ = partial[0] * column.x + partial[1] * column.y + partial[2] * column.z + partial[3] * column.w;
        }
    }
}

// Copies the 0x640 bytes of evaluated points (10 x 10 t4Vectors) to dest.
void tVu0Patch::ReadResults(t4Vector* dest)
{
    const t4Vector* src = sPatchPoints;
    for (int i = 9; i >= 0; i--) {
        dest[0] = src[0];
        dest[1] = src[1];
        dest[2] = src[2];
        dest[3] = src[3];
        dest[4] = src[4];
        dest[5] = src[5];
        dest[6] = src[6];
        dest[7] = src[7];
        dest[8] = src[8];
        dest[9] = src[9];
        src += 10;
        dest += 10;
    }
}

// Retail read VU0's vi1, which waited for the microprogram to finish. LoadBasis now finishes the work before it
// returns, so there is nothing to wait for; this returns 0.
// PORT TODO: the value the microprogram left in vi1 is unknown; the only caller (cAIFwdDiffCache::TesselatePatch)
// ignores it.
int tVu0Patch::GetVi1()
{
    return 0;
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).

} // namespace ssx::online::ssx3::game
