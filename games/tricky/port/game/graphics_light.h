// The lighting Tricky's VU1 programs gave models and riders, natively (graphics_model.cpp, graphics_char.cpp).
//
// A light rig is two matrices (tLightMats, render/lightman.cpp's setLightMats): the first holds three directions, one a
// column (its rows x, y, z), the second their colours, one a row (r, g, b), and the ambient colour in its fourth row.
// RenderModel sent the first three rows of the one and all of the other with the mesh's world matrix, and the program
// (its shader 5, read in the game's executable) lit each normal as it is stored in the model, without turning it by that
// matrix: a course's instances have their rig's directions in their own space, and what moves turns its lights into it
// (turnLightMats). A rider's normals are turned by their bones, with directions to match. The light is
// ambient + the sum of max(0, n . direction) * colour, in the GS's own units (128 for full brightness, clamped at 255): the title screen's rig is an ambient of 128, character select's an ambient
// of 32 and two lights of 160, which against the original's pictures give its dim, shaded stage.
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

// The rig of a model that isn't a rider. The program took its directions as long as they are, so what length they have goes
// into the colours.
inline LightRig model_light_rig(const t4Matrix& directions, const t4Matrix& colours)
{
    LightRig rig = light_rig(directions, colours);
    for (int k = 0; k < 3; k++) {
        const float x = (&directions.Rows[0].Vector.X)[k], y = (&directions.Rows[1].Vector.X)[k],
                    z = (&directions.Rows[2].Vector.X)[k];
        const float length = sqrtf(x * x + y * y + z * z);
        for (int a = 0; a < 3; a++) rig.colour[k][a] *= length;
    }
    return rig;
}

// The colour at a unit normal in the directions' space, in the GS's raw values (128 for 1.0, clamped to 255).
inline void light_colour(const LightRig& rig, const float n[3], unsigned char rgb[3])
{
    float c[3] = {rig.colour[3][0], rig.colour[3][1], rig.colour[3][2]};
    for (int k = 0; k < 3; k++) {
        const float d = n[0] * rig.dir[k][0] + n[1] * rig.dir[k][1] + n[2] * rig.dir[k][2];
        if (d <= 0.0f) continue;
        for (int a = 0; a < 3; a++) c[a] += d * rig.colour[k][a];
    }
    for (int a = 0; a < 3; a++) {
        const float v = c[a];
        rgb[a] = (unsigned char)(v <= 0.0f ? 0.0f : v >= 255.0f ? 255.0f : v);
    }
}

// The same rig as the host's lamps (SsxGfxSkin::lamps), which the graphics card works out at each vertex's normal. The host
// clamps the sum to 1 and the draw scales it by 255 / 128, so the rows are the rig over 255. Returns how many lamps there
// are; rows has room for three (seven rows).
inline int lamp_rows(const LightRig& rig, float rows[7][4])
{
    const float unit = 1.0f / 255.0f;
    for (int r = 0; r < 7; r++) rows[r][0] = rows[r][1] = rows[r][2] = rows[r][3] = 0.0f;
    for (int a = 0; a < 3; a++) rows[0][a] = rig.colour[3][a] * unit;
    for (int k = 0; k < 3; k++) {
        for (int a = 0; a < 3; a++) {
            rows[1 + k * 2][a] = rig.dir[k][a];
            rows[2 + k * 2][a] = rig.colour[k][a] * unit;
        }
    }
    return 3;
}

} // namespace gfx
} // namespace port
