// The drawing that the race display's copies ask for, as rectangles. This file is ours (hudworld.h).
#include "fe/hudworld.h"

#include "render/font.h"

#include <stdio.h>

namespace ssx::online::ssx3::game {

thread_local cHUDWorld* HUDWorld = 0;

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
    Quads.push_back(tHUDQuad{ texture, x0 + Shift, y0, x1 - x0, y1 - y0, u0, v0, u1, v1, shown, State.Layer });
}

void cGraphicsMan::DrawRotatedSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0, const t2Vector& uv1,
                                     const tARGB& colour, float rotation, int count)
{
    int texture = State.m_textureState.m_texid[0];
    if (texture == kNothing || !(colour.A > 0.0f)) {
        return;
    }
    tARGB shown(fminf(colour.A, 1.0f), fminf(colour.R, 1.0f), fminf(colour.G, 1.0f), fminf(colour.B, 1.0f));
    for (int i = 0; i < count; i++) {
        Quads.push_back(tHUDQuad{ texture, position.x + Shift - size.x, position.y - size.y, size.x * 2.0f, size.y * 2.0f, uv0.x, uv0.y, uv1.x, uv1.y, shown, State.Layer });
        Quads.back().Angle = rotation;
    }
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

// Filled without a texture, where 255 is all there is of a colour.
void cGraphicsMan::RenderIndexedTriList(int numTriangles, int numVertices, const unsigned char* triangles, const t3Vector* positions,
                                        const t2Vector*, const tARGB* colours, const t3Vector& offset)
{
    for (int i = 0; i < numTriangles; i++) {
        tHUDQuad q = { -1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, tARGB(1.0f, 1.0f, 1.0f, 1.0f), State.Layer, tHUDQuad::kTriangle };
        bool seen = false;
        for (int k = 0; k < 3; k++) {
            int index = triangles[i * 3 + k];
            if (index >= numVertices) {
                return;
            }
            const tARGB& c = colours[index];
            q.Points[k] = t2Vector(positions[index].x + offset.x + Shift, positions[index].y + offset.y);
            q.Colours[k] = tARGB(c.A / 255.0f, c.R / 255.0f, c.G / 255.0f, c.B / 255.0f);
            seen |= c.A > 0.0f;
        }
        if (seen) {
            Quads.push_back(q);
        }
    }
}

// Lines get half of a colour, as if for a texture; their colour runs from end to end.
void cGraphicsMan::RenderLineStrip(int numVertices, const tBxVertex* v, int)
{
    for (int i = 0; i + 1 < numVertices; i++) {
        tHUDQuad q = { -1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, tARGB(1.0f, 1.0f, 1.0f, 1.0f), State.Layer, tHUDQuad::kLine };
        for (int k = 0; k < 2; k++) {
            q.Points[k] = t2Vector(v[i + k].p.x + Shift, v[i + k].p.y);
            q.Colours[k] = tARGB(static_cast<int>(v[i + k].a) / 128.0f, static_cast<int>(v[i + k].r) / 255.0f, static_cast<int>(v[i + k].g) / 255.0f,
                                 static_cast<int>(v[i + k].b) / 255.0f);
        }
        if (v[i].a > 0 || v[i + 1].a > 0) {
            Quads.push_back(q);
        }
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

bool tHUDResults::operator==(const tHUDResults& o) const
{
    for (int i = 0; i < 6; i++) {
        const tRow &a = Rows[i], &b = o.Rows[i];
        if (a.Rank != b.Rank || a.TimeMs != b.TimeMs || a.Points != b.Points || strcmp(a.Knocks, b.Knocks) != 0 || a.Me != b.Me || a.Here != b.Here || memcmp(a.Name, b.Name, sizeof(a.Name)) != 0) {
            return false;
        }
    }
    return NumRows == o.NumRows && MyPlace == o.MyPlace && MyTimeMs == o.MyTimeMs && MyPoints == o.MyPoints && MyOut == o.MyOut && NewRecord == o.NewRecord && Party == o.Party &&
           AllDone == o.AllDone && OffersAgain == o.OffersAgain && CanAgain == o.CanAgain && memcmp(Track, o.Track, sizeof(Track)) == 0 &&
           memcmp(Status, o.Status, sizeof(Status)) == 0;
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
