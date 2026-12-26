// Particles and falling snow, natively (graphics_particles.cpp).
#pragma once

struct t4Matrix;
struct t4Vector;
struct tParticleEmitter;
struct tSnowBoxData;
struct tPS2DrawState;

namespace port {
namespace gfx {

// Where the particle programs put their points: the net matrix (view and projection), the projection alone (for the
// sizes) and the screen's scale and offset (cPS2GraphicsMan::ScreenScale, ScreenOffset).
struct ParticleView {
    const t4Matrix* net;
    const t4Matrix* proj;
    const t4Vector* screenScale;
    const t4Vector* screenOffset;
};

// A static emitter's particles, drawn with state (its first texture, when it has one).
void draw_emitter(const tParticleEmitter& emitter, const ParticleView& view, const tPS2DrawState& state);
// A snow box's flakes, drawn with state.
void draw_snow_box(const tSnowBoxData& box, const ParticleView& view, const tPS2DrawState& state);

} // namespace gfx
} // namespace port
