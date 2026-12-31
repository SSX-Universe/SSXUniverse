// Particles and falling snow natively: cPS2GraphicsMan::RenderParticleEmitter and RenderSnowBoxFlakes. From SSX
// Tricky's port, whose records are the same. The decomp has the programs as well now (render/vu/particle.vu, snow.vu).
//
// On the PS2 these uploaded an emitter (tParticleEmitter, 20 quadwords) or a snow box (tSnowBoxData, 9) to VU1, and a
// microprogram made every particle from it (programs 6 and 7; games/ssx3/port/game/graphics_particles.cpp has SSX 3's,
// much the same):
//
// - Random values: floats in [1, 2) stepped by VU0's R register (EA::Math::fVURandom); each of the nine seeds is
//   stepped once per particle.
// - Time: particle k is EndTime - k * TimeStep old; its life is Life0 + LifeR * r. Blur copy b is where it was
//   b * BlurStep earlier, and is drawn while that is within its life: a particle's trail outlives it.
// - Motion: start + Force * t + (Force - velocity) * d(t), d(t) = t * (0.113 t - 0.73) with t capped at 2.7 inside d.
// - Size: Size0 + SizeR * r, the distance from the middle to the edge. Colour (128 = 1.0):
//   C0 + Cr0 * r + Cr1 * r + Ct * t; blur copy b has its alpha times 1 - b * BlurAlpha.
//
// - A particle whose middle is outside the view, on any side, isn't drawn. That is what keeps those right beside the
//   camera from covering the picture.
//
// The snow box: Count flakes at Origin + AxisX * x + AxisY * z + AxisZ * w, with the Seed's four values stepped for
// each and as they are, in [1, 2) (cSnowFallMan puts Origin a box back for it); the size RangeBase + RangeScale * y. From
// the second flake on x goes on from the y before it, not from its own (the program doesn't go back to it), so the flakes
// are the larger the further along AxisX they are.
// Color's colour; the texture from Uv0's corner to Uv1's.
#include "graphics_particles.h"

#include <math.h>

#include <algorithm>
#include <vector>

#include "common.h"
#include "math/eamath.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "math/vu0micro.h"
#include "render/particle.h"
#include "object/objnodeclasses.h"

#include "graphics_record.h"

namespace port {
namespace gfx {

namespace {

struct Particle {
    float x, y, z, w; // the screen matrix's output before the divide (graphics_record.h's HomogeneousVertex)
    float size;       // world units, middle to edge
    float rgba[4];    // 128 = 1.0
};

float clamp_colour(float c, float most = 255.0f)
{
    return c < 0.0f ? 0.0f : c > most ? most : c;
}

// What puts a point on the screen, as graphics_patch.cpp does, and what turns a size into the screen's units.
struct Screen {
    const t4Matrix* net;
    t4Vector scale, offset;
    float perSizeX, perSizeY; // 16ths of a pixel (times w) per world unit at w = 1; signed, as
                               // the first texture corner goes with the view's lower left
};

Screen make_screen(const ParticleView& view)
{
    Screen s;
    s.net = view.net;
    s.scale = *view.screenScale;
    s.offset = *view.screenOffset;
    s.perSizeX = 16.0f * view.proj->Rows[0].Vector.X * s.scale.x();
    s.perSizeY = 16.0f * view.proj->Rows[1].Vector.Y * s.scale.y();
    return s;
}

// A point to the screen; false when it is outside the view, where the programs drew nothing. The view is the widened one
// on a wide picture.
bool place(const Screen& s, const t4Vector& p, Particle& out)
{
    const t4Vector c = *s.net * t4Vector(p.x(), p.y(), p.z(), 1.0f);
    if (!(c.w() > 0.0f) || fabsf(c.z()) > c.w() || fabsf(c.y()) > c.w() || fabsf(c.x()) > c.w() * gVu0ClipWiden) return false;
    out.x = 16.0f * (c.x() * s.scale.x() + c.w() * s.offset.x());
    out.y = 16.0f * (c.y() * s.scale.y() + c.w() * s.offset.y());
    out.z = screen_z(c, s.scale, s.offset);
    out.w = c.w();
    return true;
}

// The particles as quads with state, the furthest first (step by step, as strip orders them).
void draw(const tPS2DrawState& state, const Screen& s, const std::vector<Particle>& particles, float u0, float v0,
          float u1, float v1)
{
    const bool textured = state.Texture0 >= 0;
    static std::vector<uint64_t> order; // by the step from the furthest, then as they came
    order.clear();
    for (size_t i = 0; i < particles.size(); i++) order.push_back((uint64_t)(0xFFFF - effect_step(particles[i].w)) << 32 | i);
    std::sort(order.begin(), order.end());
    for (const uint64_t at : order) {
        const Particle& p = particles[(uint32_t)at];
        const float hx = p.size * s.perSizeX, hy = p.size * s.perSizeY;
        static const float corner[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
        HomogeneousVertex quad[4];
        for (int c = 0; c < 4; c++) {
            HomogeneousVertex& o = quad[c];
            o.x = p.x + corner[c][0] * hx;
            o.y = p.y + corner[c][1] * hy;
            o.z = p.z;
            o.w = p.w;
            o.u = corner[c][0] < 0 ? u0 : u1;
            o.v = corner[c][1] < 0 ? v0 : v1;
            for (int a = 0; a < 4; a++) o.rgba[a] = (unsigned char)clamp_colour(p.rgba[a]);
            o.u1 = o.v1 = 0.0f;
        }
        strip(state, quad, 4, textured);
    }
}

struct Seeds {
    float x0, x1, v0, v1, v2, c0, c1, size, life;
    explicit Seeds(const tParticleEmitter& e)
        : x0(e.SeedX0), x1(e.SeedX1), v0(e.SeedV0), v1(e.SeedV1), v2(e.SeedV2), c0(e.SeedC0), c1(e.SeedC1),
          size(e.SeedSize), life(e.SeedLife)
    {
        step();
    }
    void step()
    {
        x0 = EA::Math::fVURandom(x0);
        x1 = EA::Math::fVURandom(x1);
        v0 = EA::Math::fVURandom(v0);
        v1 = EA::Math::fVURandom(v1);
        v2 = EA::Math::fVURandom(v2);
        c0 = EA::Math::fVURandom(c0);
        c1 = EA::Math::fVURandom(c1);
        size = EA::Math::fVURandom(size);
        life = EA::Math::fVURandom(life);
    }
};

} // namespace

void draw_emitter(const tParticleEmitter& e, const ParticleView& view, const tPS2DrawState& state)
{
    const Screen screen = make_screen(view);
    static std::vector<Particle> particles; // its memory stays
    particles.clear();
    Seeds s(e);
    for (int k = 0; k < e.NumParticles; k++, s.step()) {
        const float t = e.EndTime - (float)k * e.TimeStep;
        if (t < 0.0f) break;
        const float life = e.Life0 + e.LifeR * s.life;
        const t4Vector start = e.Position + e.Xr0 * s.x0 + e.Xr1 * s.x1 + e.Xi * (float)k;
        const t4Vector velocity = e.V0 + e.Vr0 * s.v0 + e.Vr1 * s.v1 + e.Vr2 * s.v2;
        const t4Vector colour = e.C0 + e.Cr0 * s.c0 + e.Cr1 * s.c1 + e.Ct * t;
        const float size = e.Size0 + e.SizeR * s.size;
        const int blur = e.NumBlur > 0 ? e.NumBlur : 1;
        for (int b = 0; b < blur; b++) {
            const float tb = t - e.BlurStep * (float)b;
            if (tb < 0.0f) break;
            if (tb >= life) continue;
            const float td = tb < 2.7f ? tb : 2.7f;
            const float drag = td * (td * 0.113f - 0.73f);
            const t4Vector pos = start + e.Force * tb + (e.Force - velocity) * drag;
            Particle p;
            if (!place(screen, pos, p)) continue;
            p.size = size;
            p.rgba[0] = clamp_colour(colour.x());
            p.rgba[1] = clamp_colour(colour.y());
            p.rgba[2] = clamp_colour(colour.z());
            p.rgba[3] = clamp_colour(colour.w() * (1.0f - (float)b * e.BlurAlpha));
            if (p.rgba[3] > 0.0f) particles.push_back(p);
        }
    }
    draw(state, screen, particles, e.UpperUV.x(), e.UpperUV.y(), e.LowerUV.x(), e.LowerUV.y());
}

void draw_snow_box(const tSnowBoxData& d, const ParticleView& view, const tPS2DrawState& state)
{
    const Screen screen = make_screen(view);
    float r[4] = {d.Seed.x(), d.Seed.y(), d.Seed.z(), d.Seed.w()};
    static std::vector<Particle> particles; // its memory stays
    particles.clear();
    particles.reserve(d.Count > 0 ? d.Count : 0);
    for (int i = 0; i < d.Count; i++) {
        if (i > 0) r[0] = r[1]; // as the program left it
        for (int a = 0; a < 4; a++) r[a] = EA::Math::fVURandom(r[a]);
        const t4Vector pos = d.Origin + d.AxisX * r[0] + d.AxisY * r[2] + d.AxisZ * r[3];
        Particle p;
        if (!place(screen, pos, p)) continue;
        p.size = d.RangeBase + d.RangeScale * r[1];
        p.rgba[0] = clamp_colour(d.Color.x());
        p.rgba[1] = clamp_colour(d.Color.y());
        p.rgba[2] = clamp_colour(d.Color.z());
        p.rgba[3] = clamp_colour(d.Color.w());
        if (p.rgba[3] > 0.0f) particles.push_back(p);
    }
    draw(state, screen, particles, d.Uv0.x(), d.Uv0.y(), d.Uv1.x(), d.Uv1.y());
}

} // namespace gfx
} // namespace port
