// Copied from SSX 3 (the decomp's src/render/font.cpp).
#include "render/font.h"

#include "eamath.h"
#include "fe/hudworld.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>

namespace ssx::online::ssx3::game {

// Sets the font to its defaults without loading anything: no glyphs, no shadow offset, a scale of 1, white text,
// a black shadow and no texture. Offset and UVScale stay as they are. Nothing in retail calls it out of line.
cFont::cFont()
{
    ShadowOffset = t2Vector(0.0f, 0.0f);
    BaseScale = t2Vector(1.0f, 1.0f);
    Scale = BaseScale;
    {
        tARGB allOnes;
        allOnes.A = 1.0f;
        allOnes.R = 1.0f;
        allOnes.G = 1.0f;
        allOnes.B = 1.0f;
        Color = allOnes;
    }
    ShadowColor = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    TextureID = -1;
    NumGlyphs = 0;
    Glyphs = 0;
    MissingGlyph = 0;
    MaxCharHeight = 0;
    FirstCode = 0;
    LastLinearCode = 0;
    FontName[0] = 0;
}

cFont::~cFont()
{
    purge();
}

// Copies the file's glyph table. A non-breaking space takes the space's glyph.
// ONLINE: ../../hud.cpp has checked that the table is inside the file, and gives the picture its number.
void cFont::linkFont(const char* data, int texture, int width, int height)
{
    const tFontFile* file = reinterpret_cast<const tFontFile*>(data);
    const tGlyph* table = reinterpret_cast<const tGlyph*>(data + file->GlyphTableOffset);
    Offset = t2Vector(file->OffsetX, file->OffsetY);
    NumGlyphs = file->NumGlyphs;
    Glyphs = new tGlyph[NumGlyphs];
    MaxCharHeight = 0;
    LastLinearCode = FirstCode = table[0].code;
    int space = 0;
    for (int i = 0; i < NumGlyphs; i++) {
        Glyphs[i].code = table[i].code;
        Glyphs[i].width = table[i].width;
        Glyphs[i].height = table[i].height;
        Glyphs[i].u = table[i].u;
        Glyphs[i].v = table[i].v;
        Glyphs[i].advance = table[i].advance;
        Glyphs[i].xoffset = table[i].xoffset;
        Glyphs[i].yoffset = table[i].yoffset;
        if (i != 0 && Glyphs[i].code == LastLinearCode + 1) {
            LastLinearCode = Glyphs[i].code;
        }
        if (Glyphs[i].code == ' ') {
            space = i;
        }
        if (Glyphs[i].code == 0xAC) {
            MissingGlyph = &Glyphs[i];
        }
        if (Glyphs[i].code == 0xA0) { // non-breaking space
            Glyphs[i].width = table[space].width;
            Glyphs[i].height = table[space].height;
            Glyphs[i].u = table[space].u;
            Glyphs[i].v = table[space].v;
            Glyphs[i].advance = table[space].advance;
            Glyphs[i].xoffset = table[space].xoffset;
            Glyphs[i].yoffset = table[space].yoffset;
        }
        int height = Glyphs[i].height + Glyphs[i].yoffset;
        if (MaxCharHeight < height) {
            MaxCharHeight = height;
        }
    }
    UVScale = t2Vector(1.0f / width, 1.0f / height);
    TextureID = texture;
}

void cFont::purge()
{
    delete[] Glyphs;
    Glyphs = 0;
    NumGlyphs = 0;
}

void cFont::vtextf(float x, float y, const char* format, va_list args)
{
    char buffer[0x400];
    vsnprintf(buffer, sizeof(buffer), format, args);
    text(x, y, buffer);
}

// Draws str at (x, y), with a drop shadow one layer further back when the font has a shadow offset.
void cFont::text(float x, float y, const char* str)
{
    cGraphicsMan* graphics = &HUDWorld->Graphics;
    graphics->m_pCurrentDrawState->m_textureState.m_texid[0] = getTextureID();
    t4Vector position(x + Offset.x * Scale.x, y + Offset.y * Scale.y, 0.0f, 0.0f);

    if (ShadowOffset.x != 0.0f || ShadowOffset.y != 0.0f) {
        int layer = graphics->m_pCurrentDrawState->getDrawLayer();
        int shadowLayer = layer - 1;
        if (shadowLayer < 0) {
            shadowLayer = 0;
        }
        graphics->m_pCurrentDrawState->setDrawLayer(shadowLayer);
        graphics->DrawString3D(*this, position.x + ShadowOffset.x, position.y + ShadowOffset.y, str, Scale.x,
            Scale.y, UVScale.x, UVScale.y, ShadowColor, position.z);
        graphics->m_pCurrentDrawState->setDrawLayer(layer);
    }
    graphics->DrawString3D(*this, position.x, position.y, str, Scale.x, Scale.y, UVScale.x, UVScale.y, Color,
        position.z);
}

void cFont::text(float x, float y, const unsigned short* str)
{
    cGraphicsMan* graphics = &HUDWorld->Graphics;
    graphics->m_pCurrentDrawState->m_textureState.m_texid[0] = getTextureID();
    t4Vector position(x + Offset.x * Scale.x, y + Offset.y * Scale.y, 0.0f, 0.0f);

    if (ShadowOffset.x != 0.0f || ShadowOffset.y != 0.0f) {
        int layer = graphics->m_pCurrentDrawState->getDrawLayer();
        int shadowLayer = layer - 1;
        if (shadowLayer < 0) {
            shadowLayer = 0;
        }
        graphics->m_pCurrentDrawState->setDrawLayer(shadowLayer);
        graphics->DrawString3D(*this, position.x + ShadowOffset.x, position.y + ShadowOffset.y, str, Scale.x,
            Scale.y, UVScale.x, UVScale.y, ShadowColor, position.z);
        graphics->m_pCurrentDrawState->setDrawLayer(layer);
    }
    graphics->DrawString3D(*this, position.x, position.y, str, Scale.x, Scale.y, UVScale.x, UVScale.y, Color,
        position.z);
}

// The bounds of str at the given scale, including the shadow offset; returns the width. With shadow set, a
// character reaches its advance rather than its glyph width.
float cFont::textExtent(float scaleX, float scaleY, const char* str, tRect* rect, bool shadow) const
{
    tRect bounds;
    tRect* box = rect ? rect : &bounds;
    box->X = 0.0f;
    box->Y = 0.0f;
    box->W = 0.0f;
    box->H = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    for (; *str; str++) {
        const tGlyph* glyph = findChar(static_cast<unsigned char>(*str));
        if (glyph) {
            float advance = glyph->advance * scaleX;
            box->X = ps2_min(x + glyph->xoffset * scaleX, box->X);
            box->Y = ps2_min(y + glyph->yoffset * scaleY, box->Y);
            box->H = ps2_max(y + (glyph->yoffset + glyph->height) * scaleY, box->H);
            float next;
            if (!shadow) {
                next = x + advance;
                box->W = ps2_max(x + (glyph->xoffset + glyph->width) * scaleX, box->W);
            } else {
                box->W = ps2_max(x + advance, box->W);
                next = x + advance;
            }
            x = next;
        }
    }
    box->W += box->X;
    box->H += box->Y;
    if (ShadowOffset.x < 0.0f) {
        box->X -= ShadowOffset.x;
        box->W -= ShadowOffset.x;
    } else {
        box->W += ShadowOffset.x;
    }
    if (ShadowOffset.y < 0.0f) {
        box->Y -= ShadowOffset.y;
        box->H -= ShadowOffset.y;
    } else {
        box->H += ShadowOffset.y;
    }
    return box->W;
}

// The bounds of str at the given scale, including the shadow offset; returns the width. With shadow set, a
// character reaches its advance rather than its glyph width.
float cFont::textExtent(float scaleX, float scaleY, const unsigned short* str, tRect* rect, bool shadow) const
{
    tRect bounds;
    tRect* box = rect ? rect : &bounds;
    box->X = 0.0f;
    box->Y = 0.0f;
    box->W = 0.0f;
    box->H = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    for (; *str; str++) {
        const tGlyph* glyph = findChar(*str);
        if (glyph) {
            float advance = glyph->advance * scaleX;
            box->X = ps2_min(x + glyph->xoffset * scaleX, box->X);
            box->Y = ps2_min(y + glyph->yoffset * scaleY, box->Y);
            box->H = ps2_max(y + (glyph->yoffset + glyph->height) * scaleY, box->H);
            float next;
            if (!shadow) {
                next = x + advance;
                box->W = ps2_max(x + (glyph->xoffset + glyph->width) * scaleX, box->W);
            } else {
                box->W = ps2_max(x + advance, box->W);
                next = x + advance;
            }
            x = next;
        }
    }
    box->W += box->X;
    box->H += box->Y;
    if (ShadowOffset.x < 0.0f) {
        box->X -= ShadowOffset.x;
        box->W -= ShadowOffset.x;
    } else {
        box->W += ShadowOffset.x;
    }
    if (ShadowOffset.y < 0.0f) {
        box->Y -= ShadowOffset.y;
        box->H -= ShadowOffset.y;
    } else {
        box->H += ShadowOffset.y;
    }
    return box->W;
}

// Copies the part of str that fits in width at scale into dest (max characters, breaking after a whole word) and
// returns where the rest starts, or 0 when it all fits.
const char* cFont::textSmartLimit(float scale, const char* str, float width, char* dest, int max) const
{
    width -= EA::Math::fAbs(ShadowOffset.x);
    if (width < 0.0f)
        width = 0.0f;
    const char* start = str;
    float extent = 0.0f;
    float trailing = extent;
    int lastSpace = -1;
    int count = 0;
    int index = 0;
    while (*str) {
        int isSpace = *str == 0x20;
        if (isSpace) {
            if (width <= extent) {
                dest[lastSpace + 1] = 0;
                const char* rest = start + lastSpace;
                do {
                    rest++;
                } while (*rest == ' ');
                return rest;
            }
            if (index > 0 && start[index - 1] != ' ')
                lastSpace = index - 1;
        }
        const tGlyph* glyph = findChar(static_cast<unsigned char>(*str));
        if (glyph) {
            float right = (glyph->xoffset + glyph->width) * scale;
            extent += trailing + right;
            trailing = glyph->advance * scale - right;
        }
        if (width <= extent && lastSpace == -1) {
            dest[count] = 0;
            return str;
        }
        dest[count] = *str;
        count++;
        index++;
        str++;
        if (count == max - 1)
            break;
    }
    if (width <= extent) {
        dest[lastSpace + 1] = 0;
        const char* rest = start + lastSpace;
        do {
            rest++;
        } while (*rest == ' ');
        return rest;
    }
    dest[count] = 0;
    return 0;
}

// The unsigned short version of textSmartLimit.
const unsigned short* cFont::textSmartLimit(float scale, const unsigned short* str, float width, unsigned short* dest,
                                            int max) const
{
    width -= EA::Math::fAbs(ShadowOffset.x);
    if (width < 0.0f)
        width = 0.0f;
    const unsigned short* start = str;
    float extent = 0.0f;
    float trailing = extent;
    int lastSpace = -1;
    int count = 0;
    int index = 0;
    while (*str) {
        int isSpace = *str == 0x20;
        if (isSpace) {
            if (width <= extent) {
                dest[lastSpace + 1] = 0;
                const unsigned short* rest = start + lastSpace;
                do {
                    rest++;
                } while (*rest == 0x20);
                return rest;
            }
            if (index > 0 && start[index - 1] != 0x20)
                lastSpace = index - 1;
        }
        const tGlyph* glyph = findChar(*str);
        if (glyph) {
            float right = (glyph->xoffset + glyph->width) * scale;
            extent += trailing + right;
            trailing = glyph->advance * scale - right;
        }
        if (width <= extent && lastSpace == -1) {
            dest[count] = 0;
            return str;
        }
        dest[count] = *str;
        count++;
        index++;
        str++;
        if (count == max - 1)
            break;
    }
    if (width <= extent) {
        dest[lastSpace + 1] = 0;
        const unsigned short* rest = start + lastSpace;
        do {
            rest++;
        } while (*rest == 0x20);
        return rest;
    }
    dest[count] = 0;
    return 0;
}

void cFont::centertext(float x, float y, const char* str)
{
    text(x - textExtent(str, 0, false) * 0.5f, y, str);
}

void cFont::centertext(float x, float y, const unsigned short* str)
{
    text(x - textExtent(str, 0, false) * 0.5f, y, str);
}

void cFont::righttext(float x, float y, const char* str)
{
    text(x - textExtent(str, 0, false), y, str);
}

void cFont::righttext(float x, float y, const unsigned short* str)
{
    text(x - textExtent(str, 0, false), y, str);
}

float cFont::charAdvance(char ch) const
{
    const tGlyph* glyph = findChar(ch);
    if (glyph != 0) {
        return glyph->advance;
    }
    return 0.0f;
}

float cFont::charAdvance(unsigned short ch) const
{
    const tGlyph* glyph = findChar(ch);
    if (glyph != 0) {
        return glyph->advance;
    }
    return 0.0f;
}

} // namespace ssx::online::ssx3::game
