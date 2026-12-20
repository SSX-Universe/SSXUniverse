// Copied from SSX 3 (the decomp's src/render/font.h).
#ifndef RENDER_FONT_H
#define RENDER_FONT_H

#include "common.h"
#include "vector.h"
#include "outside.h"

#include <stdarg.h>

namespace ssx::online::ssx3::game {

struct tRect;

// One character of a font texture. Size 0xC.
struct tGlyph {
    /* 0x0 */ unsigned short code;
    /* 0x2 */ unsigned char width;
    /* 0x3 */ unsigned char height;
    /* 0x4 */ unsigned short u;
    /* 0x6 */ unsigned short v;
    /* 0x8 */ signed char advance;
    /* 0x9 */ signed char xoffset;
    /* 0xA */ signed char yoffset;
    /* 0xB */ unsigned char pad;
};

// The header of a font file in memory; no source name. Only the fields linkFont reads are declared.
struct tFontFile {
    /* 0x00 */ char Unknown00[0xA];
    /* 0x0A */ short NumGlyphs;
    /* 0x0C */ char Unknown0C[0x4];
    /* 0x10 */ signed char OffsetX;
    /* 0x11 */ signed char OffsetY;
    /* 0x12 */ char Unknown12[0x2];
    /* 0x14 */ int GlyphTableOffset;
    /* 0x18 */ char Unknown18[0x4];
    /* 0x1C */ int ShapeOffset;
};

// A bitmap font. Size 0x90; layout from the PSP debug info, matching the PS2 code.
class cFont {
public:
    cFont();
    ~cFont();
    void purge();
    void linkFont(const char* data, int texture, int width, int height);
    void text(float x, float y, const char* str);
    void text(float x, float y, const unsigned short* str);
    void vtextf(float x, float y, const char* format, va_list args);
    void textf(float x, float y, const char* format, ...);
    void centertext(float x, float y, const char* str);
    void centertext(float x, float y, const unsigned short* str);
    // Copy the part of str that fits in width at scale into dest (max characters, breaking after a whole word) and
    // return where the rest starts, or 0 when it all fits. Parameter order from the PSP map:
    // textSmartLimit(float, const char*, float, char*, int) const.
    const char* textSmartLimit(float scale, const char* str, float width, char* dest, int max) const;
    const unsigned short* textSmartLimit(float scale, const unsigned short* str, float width, unsigned short* dest,
                                         int max) const;
    // At the current x scale (a PSP inline).
    const char* textSmartLimit(const char* str, float width, char* dest, int max) const
    {
        return textSmartLimit(Scale.x, str, width, dest, max);
    }
    void righttext(float x, float y, const char* str);
    void righttext(float x, float y, const unsigned short* str);
    // Width of str drawn at the given scale; fills rect with its bounds if rect isn't null.
    float textExtent(float scaleX, float scaleY, const char* str, tRect* rect, bool shadow) const;
    float textExtent(float scaleX, float scaleY, const unsigned short* str, tRect* rect, bool shadow) const;
    float textExtent(const char* str, tRect* rect, bool shadow) const
    {
        return textExtent(Scale.x, Scale.y, str, rect, shadow);
    }
    float textExtent(const unsigned short* str, tRect* rect, bool shadow) const
    {
        return textExtent(Scale.x, Scale.y, str, rect, shadow);
    }
    void setShadowOffset(const t2Vector& offset) { ShadowOffset = offset; }
    void clearShadowOffset() { setShadowOffset(t2Vector(0.0f, 0.0f)); }
    int getTextureID() const { return TextureID; }
    float getMaxCharHeight() const { return MaxCharHeight * BaseScale.y; }
    float charAdvance(char ch) const;
    float charAdvance(unsigned short ch) const;
    // Codes up to LastLinearCode index Glyphs directly; the rest are sorted and binary searched.
    const tGlyph* findChar(int code) const
    {
        if (NumGlyphs == 0 || code < FirstCode) {
            return 0;
        }
        if (code <= LastLinearCode) {
            return Glyphs + code - FirstCode;
        }
        int low = LastLinearCode - FirstCode;
        int high = NumGlyphs;
        do {
            int mid = (low + high) >> 1;
            const tGlyph* glyph = &Glyphs[mid];
            if (code == glyph->code) {
                return glyph;
            }
            if (code < glyph->code) {
                high = mid;
            } else {
                low = mid + 1;
            }
        } while (low < high);
        return MissingGlyph;
    }
    // The scale set on top of the font's own (PSP name; out of line in the PSP build).
    t2Vector getScale() const { return t2Vector(Scale.x / BaseScale.x, Scale.y / BaseScale.y); }
    void setColor(const tARGB& colour) { Color = colour; }
    void clearScale() { Scale = BaseScale; } // PSP name
    void setScale(float x, float y)
    {
        Scale.x = BaseScale.x * x;
        Scale.y = BaseScale.y * y;
    }
    void setScale(const t2Vector& scale)
    {
        Scale.x = BaseScale.x * scale.x;
        Scale.y = BaseScale.y * scale.y;
    }

    /* 0x00 */ int NumGlyphs;
    /* 0x04 */ tGlyph* Glyphs;
    /* 0x08 */ tGlyph* MissingGlyph;
    /* 0x0C */ int FirstCode;
    /* 0x10 */ int LastLinearCode;
    /* 0x14 */ int MaxCharHeight;
    /* 0x18 */ t2Vector Offset;
    /* 0x20 */ t2Vector UVScale;
    /* 0x28 */ t2Vector ShadowOffset;
    /* 0x30 */ t2Vector BaseScale;
    /* 0x38 */ t2Vector Scale;
    /* 0x40 */ tARGB Color;
    /* 0x50 */ tARGB ShadowColor;
    /* 0x60 */ int TextureID;
    /* 0x64 */ char FontName[32];
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_FONT_H */
