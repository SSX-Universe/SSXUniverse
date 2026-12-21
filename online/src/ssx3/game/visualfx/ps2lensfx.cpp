// Copied from SSX 3 (the decomp's src/visualfx/ps2lensfx.cpp).
#include "common.h"
#include "visualfx/lensfx.h"
#include "outside.h"
#include "render/ps2graphicsman.h"
#include "render/dmautil.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// EE and GS hardware registers (names from Sony's eeregs.h).

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A3B48[] = "LensFX";
char D_004A3B50[] = " ";

cLensFxMan* cLensFxMan::construct()
{
    return new cPS2LensFxMan;
}

cPS2LensFxMan::cPS2LensFxMan()
{
}

cPS2LensFxMan::~cPS2LensFxMan()
{
}

// Reads the z buffer under the halo's sample rectangle back from the GS (a local-to-host transfer through VIF1)
// and sets depth to how much of the halo is visible: the share of its box's samples no further than the halo,
// or when part of the box is off screen, how far that share is above a half (0 at worst).
bool cPS2LensFxMan::sampleZBuffer(cLightHalo& halo, float& depth)
{
    // ONLINE: never called natively (cPS2GraphicsMan::SetLensFXCallBack); the host reads the depth around a halo.
    (void)halo;
    (void)depth;
    return false;
}

} // namespace ssx::online::ssx3::game
