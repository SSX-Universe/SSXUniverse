// The lighting Tricky's VU1 programs gave models and riders, natively (graphics_model.cpp, graphics_char.cpp).
//
// A light rig is two matrices (tLightMats, render/lightman.cpp's setLightMats): the first holds three directions, one a
// column (its rows x, y, z), the second their colours, one a row (r, g, b), and the ambient colour in its fourth row.
// RenderModel sent the first three rows of the one and all of the other with the mesh's world matrix, and the program
// lit each normal, turned into the world, as ambient + the sum of max(0, n . direction) * colour. A colour of 1.0 is
// full brightness on the GS (128), clamped at 255: object/objnodes.cpp's ambient is 1.992 (255 / 128), and the rigs
// stored with the front end's instances have 128, as bright as it goes. The world's and the riders' textures are kept
// at half, and that makes up for it, up to twice full.
#pragma once

#include <math.h>

#include "math/matrix.h"

namespace port {
namespace gfx {

struct LightRig {
    float dir[3][3];    // unit directions
    float colour[4][3]; // the three lights' colours, then the ambient
};

inline LightRig light_rig(const t4Matrix& directions, const t4Matrix& colours)
{
    LightRig rig;
    for (int k = 0; k < 3; k++) {
        float d[3] = {(&directions.Rows[0].Vector.X)[k], (&directions.Rows[1].Vector.X)[k],
                      (&directions.Rows[2].Vector.X)[k]};
        // Unit length: InitCharMatrices scales the rig's directions by the rider's size, which the normals made up for.
        const float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        for (int a = 0; a < 3; a++) rig.dir[k][a] = len > 0.0f ? d[a] / len : 0.0f;
    }
    for (int k = 0; k < 4; k++) {
        rig.colour[k][0] = colours.Rows[k].Vector.X;
        rig.colour[k][1] = colours.Rows[k].Vector.Y;
        rig.colour[k][2] = colours.Rows[k].Vector.Z;
    }
    return rig;
}

// The colour at a unit normal in the world, in the GS's raw values (128 for 1.0, clamped to 255).
inline void light_colour(const LightRig& rig, const float n[3], unsigned char rgb[3])
{
    float c[3] = {rig.colour[3][0], rig.colour[3][1], rig.colour[3][2]};
    for (int k = 0; k < 3; k++) {
        const float d = n[0] * rig.dir[k][0] + n[1] * rig.dir[k][1] + n[2] * rig.dir[k][2];
        if (d <= 0.0f) continue;
        for (int a = 0; a < 3; a++) c[a] += d * rig.colour[k][a];
    }
    for (int a = 0; a < 3; a++) {
        const float v = c[a] * 128.0f;
        rgb[a] = (unsigned char)(v <= 0.0f ? 0.0f : v >= 255.0f ? 255.0f : v);
    }
}

// The same rig as the host's light rows (SsxGfxSkin::light: ten colours, a polynomial of the normal's direction: 1;
// xx, yy, zz; xy, xz, yz; x, y, z), which the graphics card works out at each skinned normal. A light's max(0, c) is
// its closest quadratic, 3/32 + c/2 + 15c^2/32 (the first three terms of its Legendre series), as near as ten rows
// come. The host clamps the sum to 1 and the draw scales it by 255 / 128, so the rows are the rig times 128 / 255, the
// sum 1 being 255 as above.
inline void light_rows(const LightRig& rig, float rows[10][4])
{
    const float unit = 128.0f / 255.0f;
    for (int r = 0; r < 10; r++) rows[r][0] = rows[r][1] = rows[r][2] = rows[r][3] = 0.0f;
    for (int a = 0; a < 3; a++) rows[0][a] = rig.colour[3][a] * unit;
    for (int k = 0; k < 3; k++) {
        const float* d = rig.dir[k];
        const float* col = rig.colour[k];
        const float a0 = 3.0f / 32.0f, a1 = 0.5f, a2 = 15.0f / 32.0f;
        const float terms[10] = {a0,
                                 a2 * d[0] * d[0], a2 * d[1] * d[1], a2 * d[2] * d[2],
                                 a2 * 2.0f * d[0] * d[1], a2 * 2.0f * d[0] * d[2], a2 * 2.0f * d[1] * d[2],
                                 a1 * d[0], a1 * d[1], a1 * d[2]};
        for (int r = 0; r < 10; r++) {
            for (int a = 0; a < 3; a++) rows[r][a] += terms[r] * col[a] * unit;
        }
    }
    rows[0][3] = 1.0f; // alpha: the sum is clamped to 0..1 and alpha stays full
}

} // namespace gfx
} // namespace port
