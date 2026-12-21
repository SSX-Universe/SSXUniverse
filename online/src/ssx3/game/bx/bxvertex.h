// Copied from SSX 3 (the decomp's src/bx/bxvertex.h).
#ifndef BX_BXVERTEX_H
#define BX_BXVERTEX_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// A drawing vertex (PSP name and layout): texture coordinates, the colour as 0-255 words and the position.
// Size 0x30.
struct tBxVertex {
    /* 0x00 */ float u;
    /* 0x04 */ float v;
    /* 0x08 */ float one;
    /* 0x0C */ float pad;
    /* 0x10 */ unsigned int r;
    /* 0x14 */ unsigned int g;
    /* 0x18 */ unsigned int b;
    /* 0x1C */ unsigned int a;
    /* 0x20 */ t4Vector p;
};

} // namespace ssx::online::ssx3::game

#endif /* BX_BXVERTEX_H */
