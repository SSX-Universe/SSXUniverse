// Copied from SSX (2000)'s decomp (render/lightman.h): changed only to run in SSX Online (// ONLINE:); the record only.
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#ifndef RENDER_LIGHTMAN_H
#define RENDER_LIGHTMAN_H

#include "common.h"
#include "math/vector.h"

namespace ssx::online::ssx1::game {

// A light of the course data (SSX 3's name). This game's record is 0x58 bytes: Tricky's without the word at 0x0C.
struct tLightRecord {
    /* 0x00 */ int m_eLightType; // 0: from a direction, 1: a spot, 2: from a point, 3: ambient
    /* 0x04 */ unsigned int m_iFlags; // flags; one with any of 0x70 set has a halo, and they pick its size
    /* 0x08 */ float ColourScale; // a factor of the colour; descriptive name
    /* 0x0C */ t3Vector Colour;
    /* 0x18 */ t3Vector m_fvDirection;
    /* 0x24 */ t3Vector m_fvWorldPos;
    /* 0x30 */ char Unknown30[0x18]; // nothing reads it
    /* 0x48 */ float Cone; // the cosine of a spot's edge; descriptive names, to 0x50 (intersect/pointqueries)
    /* 0x4C */ int Falloff; // 0: none, 1 to 3: by the distance, its square or its cube
    /* 0x50 */ float Sharpness; // of a spot
    /* 0x54 */ short FlareSize; // 1 to 3 give the flare's size (descriptive name)
    /* 0x56 */ short FlareDepthOffset; // how far toward the camera its depth is tested, in hundreds (descriptive name)
};

} // namespace ssx::online::ssx1::game

#endif /* RENDER_LIGHTMAN_H */
