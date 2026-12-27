// Copied from SSX (2000)'s decomp (intersect/aifwddiff.h): changed only to run in SSX Online (// ONLINE:); a patch only.
// The layout and most names follow the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp); the members that this game's
// matching functions use are checked by them.
#ifndef INTERSECT_AIFWDDIFF_H
#define INTERSECT_AIFWDDIFF_H

#include "common.h"
#include "math/vector.h"
#include "math/matrix.h"

namespace ssx::online::ssx1::game {

// A terrain patch of the course (SSX 3 name). The x, y, z and w control rows multiplied by the bicubic basis (SSX 3
// names, from Tricky's intersect/worldline.h) are at the same offsets in this game (cWorldLine::IntersectSubPatch);
// the other members are what the patch renderer (render/ps2bezierman) reads. Size 0x1C0, which the course data's
// getPatch steps by.
struct tPatchRecord {
    /* 0x000 */ float m_fMapScale[4]; // its part of the light map: the start (0, 1) and the size (2)
    /* 0x010 */ float m_fUV0[4]; // SSX Tricky's name
    /* 0x020 */ char Unknown020[0x30]; // nothing reads it
    /* 0x050 */ t4Matrix m_fBm0;
    /* 0x090 */ t4Matrix m_fBm1;
    /* 0x0D0 */ t4Matrix m_fBm2;
    /* 0x110 */ t4Matrix m_fBm3;
    /* 0x150 */ float Corners[4][4]; // the corners' x, y and z are read
    /* 0x190 */ t4Vector m_fvMin; // the bounding box; SSX Tricky's names
    /* 0x1A0 */ t4Vector m_fvMax;
    /* 0x1B0 */ int Material; // the material's index
    /* 0x1B4 */ unsigned short Lightmap; // the light map, before mLmapStart is added
    /* 0x1B8 */ int m_eSurfaceType; // SSX Tricky's name
};

} // namespace ssx::online::ssx1::game

#endif /* INTERSECT_AIFWDDIFF_H */
