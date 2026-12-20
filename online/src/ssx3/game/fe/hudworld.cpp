// The drawing that the race display's copies ask for, as rectangles. This file is ours (hudworld.h).
#include "fe/hudworld.h"

#include "render/font.h"

#include <stdio.h>

namespace ssx::online::ssx3::game {

cHUDWorld* HUDWorld = 0;

void cGraphicsMan::Add(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const tARGB& colour)
{
    int texture = State.m_textureState.m_texid[0];
    if (texture == kNothing || !(colour.A > 0.0f)) {
        return;
    }
    if (x1 < x0) {
        std::swap(x0, x1);
        std::swap(u0, u1);
    }
    if (y1 < y0) {
        std::swap(y0, y1);
        std::swap(v0, v1);
    }
    tARGB shown(fminf(colour.A, 1.0f), fminf(colour.R, 1.0f), fminf(colour.G, 1.0f), fminf(colour.B, 1.0f));
    Quads.push_back({ texture, x0 + Shift, y0, x1 - x0, y1 - y0, u0, v0, u1, v1, shown, State.Layer });
}

// The console's colours: 128 leaves a texture as it is, and without one 255 is all there is.
void cGraphicsMan::DrawMenuStrip(int numVertices, const tBxVertex* v, int)
{
    float most = State.m_textureState.m_texid[0] >= 0 ? 128.0f : 255.0f;
    tARGB colour(static_cast<int>(v[0].a) / 128.0f, static_cast<int>(v[0].r) / most, static_cast<int>(v[0].g) / most, static_cast<int>(v[0].b) / most);
    for (int i = 0; i + 3 < numVertices; i += 2) {
        Add(v[i].p.x, v[i].p.y, v[i + 3].p.x, v[i + 3].p.y, v[i].u, v[i].v, v[i + 3].u, v[i + 3].v, colour);
    }
}

template <class T>
static void drawString(cGraphicsMan& graphics, const cFont& font, float x, float y, const T* text, float scaleX, float scaleY,
                       float scaleU, float scaleV, const tARGB& colour)
{
    const float kPaper = 204.0f / 255.0f; // white is light grey in writing (cPS2GraphicsMan::DrawString3D)
    tARGB paper(colour.A, colour.R * kPaper, colour.G * kPaper, colour.B * kPaper);
    for (; *text; text++) {
        const tGlyph* glyph = font.findChar(sizeof(T) == 1 ? static_cast<unsigned char>(*text) : static_cast<unsigned short>(*text));
        if (glyph) {
            float left = x + glyph->xoffset * scaleX;
            float top = y + glyph->yoffset * scaleY;
            graphics.Add(left, top, left + glyph->width * scaleX, top + glyph->height * scaleY, glyph->u * scaleU, glyph->v * scaleV,
                         (glyph->u + glyph->width) * scaleU, (glyph->v + glyph->height) * scaleV, paper);
            x += glyph->advance * scaleX;
        }
    }
}

void cGraphicsMan::DrawString3D(const cFont& font, float x, float y, const char* text, float scaleX, float scaleY, float scaleU,
                                float scaleV, const tARGB& colour, float)
{
    drawString(*this, font, x, y, text, scaleX, scaleY, scaleU, scaleV, colour);
}

void cGraphicsMan::DrawString3D(const cFont& font, float x, float y, const unsigned short* text, float scaleX, float scaleY, float scaleU,
                                float scaleV, const tARGB& colour, float)
{
    drawString(*this, font, x, y, text, scaleX, scaleY, scaleU, scaleV, colour);
}

void port_time_text(int ms, char* text, size_t size)
{
    if (ms >= 3600000) {
        snprintf(text, size, "%02d:%02d:%02d.%03d", ms / 3600000, ms / 60000 % 60, ms / 1000 % 60, ms % 1000);
    } else {
        snprintf(text, size, "%02d:%02d.%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
    }
}

} // namespace ssx::online::ssx3::game
