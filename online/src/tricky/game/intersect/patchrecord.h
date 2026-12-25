// Copied from SSX Tricky's decomp (intersect/patchrecord.h): changed only to run in SSX Online (// ONLINE:).
#ifndef INTERSECT_PATCHRECORD_H
#define INTERSECT_PATCHRECORD_H

#include "math/matrix.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {
// Descriptive names: what a texture layer of a patch is, the values of tPatchRecord::getTextureKind.
enum tPatchTextureKind { PATCH_TEXTURE_BASE = 1, PATCH_TEXTURE_LIGHTMAP = 5 };

// A bicubic patch of the terrain (SSX 3's name, as the members with an m). Size 0x1C0.
struct tPatchRecord {
    /* 0x000 */ float m_fMapScale[4]; // its part of the light map: the start (0, 1) and the size (2)
    /* 0x010 */ char Unknown010[0x40];
    // The x, y, z and w control rows multiplied by the bicubic basis.
    /* 0x050 */ t4Matrix m_fBm0;
    /* 0x090 */ t4Matrix m_fBm1;
    /* 0x0D0 */ t4Matrix m_fBm2;
    /* 0x110 */ t4Matrix m_fBm3;
    /* 0x150 */ t3Vector m_fvMin; // the bounding box
    /* 0x15C */ t3Vector m_fvMax;
    /* 0x168 */ float Corners[4][4];
    /* 0x1A8 */ int m_eSurfaceType;
    /* 0x1AC */ int m_iFlags; // three bits for each texture's kind; negative for patches that are only in showoff courses
    /* 0x1B0 */ short m_sTextures[4]; // -1 for none
    /* 0x1B8 */ char Unknown1B8[8];
};

} // namespace ssx::online::tricky::game

#endif /* INTERSECT_PATCHRECORD_H */
