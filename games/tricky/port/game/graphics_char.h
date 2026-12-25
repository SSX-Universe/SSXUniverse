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
    // The light rig InitCharMatrices sent (cPS2GraphicsMan::LightDirections and LightColours: graphics_light.h), or null.
    const t4Matrix* lightDirections;
    const t4Matrix* lightColours;
    // A flat colour in the GS's raw values (128 = 1.0) in place of the light, for the shadow model; or null.
    const float* flatColour;
    // The view, for a second pass over the part with the state's second texture as what its shiny parts reflect; or null.
    const t4Matrix* reflect;
};

// A key's morph targets (tMdfKey::MorphPacket): count blocks of size bytes, with the weight of each and the factor the
// deltas go by (DrawCharModel's scale).
struct CharMorphs {
    const unsigned char* targets;
    int size;
    int count;
    const float* weights;
    float scale;
};

// One key's DMA chain (tMdfKey::Packet) skinned by the track's bones (bones[k] is the blended matrix sendMatrices
// uploaded to slot k), drawn with state; textured with state's first texture when textured.
void draw_char_chain(const unsigned char* chain, const t4Matrix* const* bones, int boneCount, const CharView& view,
                     const tPS2DrawState& state, bool textured, const CharMorphs* morphs = nullptr);

} // namespace gfx
} // namespace port
