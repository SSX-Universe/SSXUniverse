// What a draw is made from (graphics_record.h): the draw state the game asked its graphics manager for, in one piece.
//
// This game keeps it as a tRenderState with the two textures beside it (render/ps2graphicsman.h), where SSX Tricky has
// one record; the members here have the names of Tricky's, whose port the recording code came from.
#pragma once

class cPS2GraphicsMan;

struct tPS2DrawState {
    int AlphaSort;    // 0 first in its layer, 1 last, 2 by AlphaSortKey
    int AlphaSortKey;
    int DrawLayer;    // higher layers are drawn later
    int Shader;       // eVu1Shader
    int Texture0;     // -1 for none
    int Texture1;
    int TextureClamp0;
    int BlendMode0;
    int BlendMode1;   // what the second texture is laid on with
    int FixAlpha0;    // no mode of this game's blends by a fixed value
    int DepthMask;    // 1 stops depth writes
    int DepthTest;    // eGMDepthTest
    int AlphaTest;    // eGMAlphaTest
    int AlphaReference; // 128 is 1.0
};

namespace port {
namespace gfx {

// The graphics manager's state as it is now; it also tells the recording which view the next draws are in.
tPS2DrawState current_state(const cPS2GraphicsMan& graphics);

} // namespace gfx
} // namespace port
