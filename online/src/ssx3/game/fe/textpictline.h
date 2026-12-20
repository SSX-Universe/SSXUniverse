// Copied from SSX 3 (the decomp's src/fe/textpictline.h).
#ifndef FE_TEXTPICTLINE_H
#define FE_TEXTPICTLINE_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

class cFont;

// A picture that "@name" in a line stands for (PSP name and layout). Size 0x24. The vectors are t2vect, so the
// table's static initialiser (func_002127E8) slices them from t2Vector temporaries.
struct tHUDPictureDB {
    /* 0x00 */ unsigned int ident;     // hash of the "@name"; 0 ends the table
    /* 0x04 */ unsigned int texHashID; // hash name of the texture element
    /* 0x08 */ int texID;              // texture id for the draw state
    /* 0x0C */ t2vect size;            // width, height
    /* 0x14 */ t2vect uv0;             // top left (onCreateScreen copies the texture element's left and top)
    /* 0x1C */ t2vect uv1;             // bottom right
};

// PSP name and layout. Even elements are runs of text and odd ones pictures.
struct tTextPictElemSpec {
    /* 0x0 */ float width;
    /* 0x4 */ union {
        unsigned short* text;
        const tHUDPictureDB* pict;
    };
};

// A line of text with inline pictures (PSP name and layout). Size 0x14C.
struct tTextPictLine {
    /* 0x000 */ float width;
    /* 0x004 */ float height;
    /* 0x008 */ cFont* pFont;
    /* 0x00C */ float fontOffsetY;
    /* 0x010 */ t2Vector fontScaleBase;
    /* 0x018 */ int numElems;
    /* 0x01C */ tTextPictElemSpec elems[6];
    /* 0x04C */ unsigned short text[128];
};

void splitTextPictLine(tTextPictLine* line);
void makeTextPictLine(tTextPictLine* line, const char* text, cFont* font, const t2Vector& fontScale);
void makeTextPictLine(tTextPictLine* line, const unsigned short* text, cFont* font, const t2Vector& fontScale);
// Draws the line at pos with the given scale and colour; alignX and alignY are the tHUDDef pivots (PSP name and
// signature).
struct tARGB;
void drawTextPictLine(tTextPictLine* line, t2Vector pos, const t2Vector& scale, const tARGB& colour, int alignX,
                      int alignY);

} // namespace ssx::online::ssx3::game

#endif /* FE_TEXTPICTLINE_H */
