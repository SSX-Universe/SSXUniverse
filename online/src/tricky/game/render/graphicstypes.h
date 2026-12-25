// Copied from SSX Tricky's decomp (render/graphicstypes.h): changed only to run in SSX Online (// ONLINE:); a colour only.
#ifndef RENDER_GRAPHICSTYPES_H
#define RENDER_GRAPHICSTYPES_H

#include "common.h"

namespace ssx::online::tricky::game {
// A colour with float components, 0 to 1.
struct tRGB {
    tRGB() {}
    tRGB(float r, float g, float b)
    {
        R = r;
        G = g;
        B = b;
    }
    tRGB(const tRGB& c)
    {
        R = c.R;
        G = c.G;
        B = c.B;
    }
    float& operator[](int channel) { return (&R)[channel]; }
    /* 0x00 */ float R;
    /* 0x04 */ float G;
    /* 0x08 */ float B;
};

} // namespace ssx::online::tricky::game

#endif /* RENDER_GRAPHICSTYPES_H */
