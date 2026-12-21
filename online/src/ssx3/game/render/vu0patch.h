// Copied from SSX 3 (the decomp's src/render/vu0patch.h).
#ifndef RENDER_VU0PATCH_H
#define RENDER_VU0PATCH_H

#include "common.h"
#include "vector.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// The object at gVu0Patch that cAIFwdDiffCache::TesselatePatch runs the VU0 patch tesselation through (unnamed,
// PS2 only; the PSP evaluates patches in C). The render statics (func_00393048) build it, and its constructor fills
// cSinCosTable::gSinCosTable. cPS2GraphicsMan::Init stores the VIF0 DMA channel in it and has it upload the two VU0
// microprogram chains (retail passes the object to both). The patch methods are EA hand-written VU0 code.
struct tVu0Patch {
    tVu0Patch()
    {
        Unknown0 = 0;
        buildSinTable(cSinCosTable::gSinCosTable);
    }
    void UploadProgramChainA(); // uploads the VU0 microprogram chain D_0043BD00 (devvy: vu0_uploadProgramChainA)
    void UploadProgramChainB(); // uploads the VU0 microprogram chain D_0043CCA0 (devvy: vu0_uploadProgramChainB)
    // Loads the patch's four basis matrices into VU0 vf1-vf16 and starts the microprogram at VU0 address 0.
    void LoadBasis(const t4Matrix* basis); // descriptive name
    // Copies the 10 x 10 evaluated points from VU0 data memory to dest.
    void ReadResults(t4Vector* dest); // descriptive name
    // Reads vi1, which waits for the running microprogram to finish.
    int GetVi1(); // descriptive name

    /* 0x0 */ struct sceDmaChan* Unknown0; // the VIF0 DMA channel (sceDmaGetChan(0))
};

extern tVu0Patch gVu0Patch;

} // namespace ssx::online::ssx3::game

#endif /* RENDER_VU0PATCH_H */
