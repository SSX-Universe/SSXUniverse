// Copied from SSX Tricky's decomp (render/valuetimeline.cpp): changed only to run in SSX Online (// ONLINE:); a rider's trail alone.
#include "render/valuetimeline.h"
#include "outside.h"
#include "render/graphicsman.h"

namespace ssx::online::tricky::ride {
// Descriptive name: How opaque the trail is, from its newest end.
extern float kTrailFade[TRAIL_LENGTH + 1];

// Descriptive name: a vertex takes its position, and its colour in 0-128 steps from one with the alpha first.
inline void setVertex(tBxVertex& vertex, const tARGB& colour, const t4Vector& position)
{
    vertex.R = static_cast<int>(colour.R * 128.0f);
    vertex.G = static_cast<int>(colour.G * 128.0f);
    vertex.B = static_cast<int>(colour.B * 128.0f);
    vertex.A = static_cast<int>(colour.A * 128.0f);
    vertex.Position = position;
}

// Draws the trail as two strips, each from the newest matrix back through the ring.
void tBoarderRenderRecord::draw(tBoarderRenderMatrix* newest, const t4Vector& moved)
{
    tARGB colour = Colour;
    tBxVertex vertices[2 * (TRAIL_LENGTH + 1)];
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    if (cAppMan::TheAppMan->EffectsLoader) {
        graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_BLNK], 0);
    } else {
        graphics->SetTexture(-1, 0);
    }
    graphics->SetBlendMode(GM_BLEND_ALPHA);

    int count = 0;
    const float* fade = &kTrailFade[TRAIL_LENGTH - Count];
    colour.A = fade[0];
    setVertex(vertices[count++], colour, newest->Row0);
    setVertex(vertices[count++], Colour, newest->Row1);
    vertices[0].Moved = vertices[1].Moved = moved; // ONLINE: for the second strip too
    int slot = NextSlot - 1;
    for (int i = 0; i < Count; i++) {
        colour.A = fade[i];
        if (slot < 0) {
            slot = TRAIL_LENGTH - 1;
        }
        setVertex(vertices[count++], colour, Matrices[slot].Row0);
        setVertex(vertices[count++], Colour, Matrices[slot].Row1);
        slot--;
    }
    graphics->DrawMenuStrip(count, vertices, 0);

    count = 0;
    fade = &kTrailFade[TRAIL_LENGTH - Count];
    colour.A = fade[0];
    setVertex(vertices[count++], colour, newest->Row2);
    setVertex(vertices[count++], Colour, newest->Row3);
    int secondSlot = NextSlot - 1;
    for (int i = 0; i < Count; i++) {
        colour.A = fade[i];
        if (secondSlot < 0) {
            secondSlot = TRAIL_LENGTH - 1;
        }
        setVertex(vertices[count++], colour, Matrices[secondSlot].Row2);
        setVertex(vertices[count++], Colour, Matrices[secondSlot].Row3);
        secondSlot--;
    }
    graphics->DrawMenuStrip(count, vertices, 0);

}

// How opaque the trail is, from its newest end: TRAIL_LENGTH + 1 values.
float kTrailFade[8] = { 0.65f, 0.45499998f, 0.31849998f, 0.22294998f, 0.15606499f, 0.10924549f, 0.07647184f, 0.0f };

} // namespace ssx::online::tricky::ride
