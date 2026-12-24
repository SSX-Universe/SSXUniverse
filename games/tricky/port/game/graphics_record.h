// The frame's draws, made into host commands (graphics_record.cpp): Tricky's side of SSX 3's
// port/game/graphics_record.cpp, smaller for now.
//
// The port's graphics manager (graphics_man.cpp) keeps the game's maths: where a sprite or a glyph lands on the
// screen, its texture coordinates and colour, all as the PS2 code works them out. Instead of writing that into GS
// packets, it hands the corners here with the draw state the game set (tPS2DrawState), and at the end of the frame
// the draws go to the host as one SsxGfxFrame. Textures are decoded from the texture manager's own records.
#pragma once

class cPS2TexMan;
class tPS2DrawState;

namespace port {
namespace gfx {

// A corner as the game works it out for the GS: x and y in 16ths of a pixel around the GS's window centre (2048, 2048),
// z on the GS's 24-bit scale (larger is nearer), u and v from 0 to 1 across the texture.
struct ScreenVertex {
    float x, y, z;
    float u, v;
};

// Starts a frame of width x height pixels, with its textures from texMan.
void begin_frame(cPS2TexMan* texMan, int width, int height);

// A screen-aligned rectangle from corner a to corner b (a GS sprite), coloured rgba (the GS's raw values, 128 for 1.0),
// drawn with state; textured with state's first texture when textured.
void sprite(const tPS2DrawState& state, const ScreenVertex& a, const ScreenVertex& b, const unsigned char rgba[4],
            bool textured);

// A corner a VU1 program would have made: the screen matrix's output before the divide (x and y in 16ths of a pixel
// around 2048, z on the GS's scale, all times w, and w), so the host clips and interpolates in perspective; u and v
// across the texture, and a colour in the GS's raw values.
struct HomogeneousVertex {
    float x, y, z, w;
    float u, v;
    unsigned char rgba[4];
};

// A triangle strip of count corners drawn with state, Gouraud shaded; textured with state's first texture when textured.
void strip(const tPS2DrawState& state, const HomogeneousVertex* vertices, int count, bool textured);

// The draw state manager's current view state (cPS2DrawStateMan::CurrentUnknown1C), part of each draw's sort key.
void set_view(int view);

// Notes a draw the port doesn't make yet (what: the manager's function), for the log.
void unported(const char* what);

// Hands the frame to the host, cleared first to clearColour (0x00BBGGRR, the GS's raw values), its draws in the order
// the PS2's draw state manager would have drawn them (cPS2DrawStateMan::SortDrawStates).
void present(unsigned int clearColour);

// A texture got new pixels (cPS2TexMan::SetNewTextureData): it is sent to the host again when next used.
void texture_changed(int textureId);

} // namespace gfx
} // namespace port
