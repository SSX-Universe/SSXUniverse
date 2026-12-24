// Riders, natively: what cPS2GraphicsMan::DrawCharModel drew through the character VU1 program (graphics_char.cpp).
#pragma once

struct t4Matrix;
struct t4Vector;
class tPS2DrawState;

namespace port {
namespace gfx {

// Where the character program put its view: the net matrix (view and projection), the screen's scale and offset
// (cPS2GraphicsMan::ScreenScale, ScreenOffset) and the frame's size in pixels.
struct CharView {
    const t4Matrix* net;
    const t4Vector* screenScale;
    const t4Vector* screenOffset;
    int width, height;
    // The light rig InitCharMatrices sent (cPS2GraphicsMan::LightMatrix0 and LightMatrix1: graphics_light.h), or null.
    const t4Matrix* lightDirections;
    const t4Matrix* lightColours;
    // A flat colour in the GS's raw values (128 = 1.0) in place of the light, for the shadow model; or null.
    const float* flatColour;
};

// One key's DMA chain (tMdfKey::Packet) skinned by the track's bones (bones[k] is the blended matrix sendMatrices
// uploaded to slot k), drawn with state; textured with state's first texture when textured.
void draw_char_chain(const unsigned char* chain, const t4Matrix* const* bones, int boneCount, const CharView& view,
                     const tPS2DrawState& state, bool textured);

} // namespace gfx
} // namespace port
