// Copied from SSX (2000)'s decomp (render/boardtrail.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
extern float kTrailFade[]; // the trail's alpha along its length, eight steps
// The trail's colour, alpha first; the three colours are at most one (descriptive name). Only setARGB uses it.
struct tTrailColour {
    void setARGB(float a, float r, float g, float b);
    void func_001E6600();
    void func_001E6608();
    void func_001E6610();
    void func_001E6618();
    float A;
    float R;
    float G;
    float B;
};

void tTrailColour::setARGB(float a, float r, float g, float b)
{
    ASSERT(r <= 1.0f && g <= 1.0f && b <= 1.0f);
    A = a;
    R = r;
    G = g;
    B = b;
}

void tTrailColour::func_001E6600()
{
}

void tTrailColour::func_001E6608()
{
}

void tTrailColour::func_001E6610()
{
}

void tTrailColour::func_001E6618()
{
}

// Descriptive name: a vertex's colour from one with alpha first.
static inline void setVertexColour(tBxVertex& vertex, const tBoarderRenderVector& colour)
{
    vertex.R = static_cast<int>(colour.Values[1] * 128.0f);
    vertex.G = static_cast<int>(colour.Values[2] * 128.0f);
    vertex.B = static_cast<int>(colour.Values[3] * 128.0f);
    vertex.A = static_cast<int>(colour.Values[0] * 128.0f);
}
// Draws a rider's trail: two ribbons, each from the newest matrix back through the ring, fading along the way. One
// side of a ribbon has the record's alpha, the other the table's.
void drawRiderTrail(tBoarderRenderRecord* record, tBoarderRenderMatrix* newest)
{
    tBoarderRenderVector fade = record->Colour; // alpha first
    tBxVertex vertices[16];
    int count;
    tBxVertex* second = &vertices[1];
    tBxVertex* first = &vertices[0];

    gGraphicsMan.BoarderRenderSetTexture(-1, 1);
    gGraphicsMan.SetPixelTest(0, 0, 0.08f);
    gGraphicsMan.SetDepthMask(1);
    gGraphicsMan.SetBlendMode(3);
    gGraphicsMan.SetAlphaSort(2, 0);

    // the first ribbon
    {
        const float* alpha = &kTrailFade[7 - record->Count];
        fade.Values[0] = *alpha;
        int index = record->NextSlot - 1;
        setVertexColour(*first, fade);
        vertices[0].Position = ps2_ptr_cast<const t4Vector*>(newest)[0];
        setVertexColour(*second, record->Colour);
        vertices[1].Position = ps2_ptr_cast<const t4Vector*>(newest)[1];
        count = 2;
        for (int i = 0; i < record->Count; i++) {
            if (index < 0) {
                index = 6;
            }
            fade.Values[0] = alpha[i];
            tBxVertex& outer = vertices[count++];
            setVertexColour(outer, fade);
            outer.Position = ps2_ptr_cast<const t4Vector*>(&record->Matrices[index])[0];
            tBxVertex& inner = vertices[count++];
            setVertexColour(inner, record->Colour);
            inner.Position = ps2_ptr_cast<const t4Vector*>(&record->Matrices[index])[1];
            index--;
        }
        gGraphicsMan.boarderrenderRenderStrip(count, vertices, 0);
    }
    // the second
    {
        const float* alpha = &kTrailFade[7 - record->Count];
        fade.Values[0] = *alpha;
        int index = record->NextSlot - 1;
        setVertexColour(*first, fade);
        vertices[0].Position = ps2_ptr_cast<const t4Vector*>(newest)[2];
        setVertexColour(*second, record->Colour);
        vertices[1].Position = ps2_ptr_cast<const t4Vector*>(newest)[3];
        count = 2;
        for (int i = 0; i < record->Count; i++) {
            if (index < 0) {
                index = 6;
            }
            fade.Values[0] = alpha[i];
            tBxVertex& outer = vertices[count++];
            setVertexColour(outer, fade);
            outer.Position = ps2_ptr_cast<const t4Vector*>(&record->Matrices[index])[2];
            tBxVertex& inner = vertices[count++];
            setVertexColour(inner, record->Colour);
            inner.Position = ps2_ptr_cast<const t4Vector*>(&record->Matrices[index])[3];
            index--;
        }
        gGraphicsMan.boarderrenderRenderStrip(count, vertices, 0);
    }

    gGraphicsMan.SetPixelTest(0, 2, 0.08f);
    gGraphicsMan.SetDepthMask(0);
    gGraphicsMan.SetAlphaSort(0, 0);
}







// The unit's initialised data (retail's values; scripts/check_data.py compares them).
// The trail's alpha along its length, eight steps.
float kTrailFade[8] = { 0.65f, 0.45499998f, 0.31849998f, 0.22294998f, 0.15606499f, 0.10924549f, 0.07647184f, 0.0f };
} // namespace ssx::online::ssx1::ride
