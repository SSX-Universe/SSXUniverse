// Particles and falling snow, natively: cPS2GraphicsMan::RenderParticleEmitter, RenderDynamicParticleEmitter and
// RenderSnowBoxFlakes/Fluffs.
//
// On the PS2 these uploaded an emitter (tParticleEmitter, 21 quadwords) or a snow box (tSnowBoxData) to VU1 and a
// microprogram (not in the decomp) made every particle from it. The emitter's CPU side spells out the model the
// programs used, and this file rebuilds it:
//
// - Random values: each of the nine seeds is a float in [1, 2) stepped by VU0's R register (EA::Math::fVURandom);
//   particle k of a static emitter uses each seed stepped k times (stepContinous steps them once for every
//   particle it retires, keeping each live particle's values). The ranges are stored offset by -1.5 so a value
//   in [1, 2) spreads them around their middle.
// - Time: in damped units (seconds times Damp). Particle k is EndTime - k * TimeStep old; its life is
//   Life0 + LifeR * r.
// - Motion (calcBoundBox's model): start + Force * t + (Force - velocity) * d(t), d(t) = t * (0.113 t - 0.73) with t
//   capped at 2.7 inside d (the drag curve; after it only the force moves the particle).
// - Start: Position + Xr0 * r + Xr1 * r + Xi * k. Velocity: V0 + Vr0 * r + Vr1 * r + Vr2 * r.
// - Size: Size0 + SizeR * r, growing by SizeFinalDelta over the life. Colour (128 = 1.0): C0 + Cr0 * r + Cr1 * r +
//   Ct * t. Texture: UpperUV to LowerUV. NumBlur copies, BlurStep apart in time, each at BlurAlpha.
// - Dynamic emitters: one sub-emitter restarted per frame (ring of positions and velocities, newest at
//   m_subEmitterId + 1); sub-emitter j's Step particles are (j * Step + k) * TimeStep old, start between its
//   position and the next older one's, and move off with its velocity added. Its velocity's w is its seed (0 when
//   disabled), so its particles keep their random values from frame to frame.
// - Snow: each flake's place in the unit box comes from the three seeds; the box's offset (wind and gravity) moves
//   it, it wraps into the cell being drawn and the box matrix maps it to the world.
//
// Each particle is a camera-facing quad. The microprograms' exact shapes (and the fluffs' look) aren't known; this
// is a reconstruction from the CPU side (PORT: provisional).
#include "common.h"
#include "render/ps2graphicsman.h"

#include <math.h>
#include <string.h>

#include <vector>

#include "eamath.h"
#include "render/particle.h"
#include "render/rendertoggles.h"
#include "visualfx/snowfall.h"

#include "../core/log.h"
#include "graphics_man_internal.h"

using port::gfx::Vertex;

namespace {

// The camera's right and up axes in the world: the view matrix's first two rows or columns, whichever maps back
// to the view's x and y.
void camera_axes(cPS2GraphicsMan* gm, t4Vector& right, t4Vector& up)
{
    t4Matrix view = gm->GetView();
    t4Vector rowX(view.Matrix.M[0][0], view.Matrix.M[0][1], view.Matrix.M[0][2], 0.0f);
    t4Vector rowY(view.Matrix.M[1][0], view.Matrix.M[1][1], view.Matrix.M[1][2], 0.0f);
    t4Vector colX(view.Matrix.M[0][0], view.Matrix.M[1][0], view.Matrix.M[2][0], 0.0f);
    t4Vector colY(view.Matrix.M[0][1], view.Matrix.M[1][1], view.Matrix.M[2][1], 0.0f);
    t4Vector test = view * rowX;
    bool rows = fabsf(test.x - 1.0f) < fabsf((view * colX).x - 1.0f);
    right = rows ? rowX : colX;
    up = rows ? rowY : colY;
}

struct Particle {
    t4Vector pos;
    float size;
    float rgba[4];
};

// Queues the particles as quads with the current draw state.
void draw_particles(cPS2GraphicsMan* gm, const std::vector<Particle>& particles, float u0, float v0, float u1,
                    float v1)
{
    if (particles.empty()) return;
    if (gm->NetMatrixValid == 0) gm->ComputeNetMatrix();
    t4Vector right, up;
    camera_axes(gm, right, up);
    Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangles, true, (int)particles.size() * 6);
    static const float corner[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    const port::gfx::ClipMap cm = port::gfx::clip_map(gm);
    for (const Particle& p : particles) {
        float half = p.size * 0.5f;
        for (int c = 0; c < 6; c++, v++) {
            t4Vector w = p.pos + right * (corner[c][0] * half) + up * (corner[c][1] * half);
            w.w = 1.0f;
            port::gfx::clip_apply(cm, w, *v);
            v->s = corner[c][0] < 0 ? u0 : u1;
            v->t = corner[c][1] < 0 ? v1 : v0;
            v->r = p.rgba[0];
            v->g = p.rgba[1];
            v->b = p.rgba[2];
            v->a = p.rgba[3];
        }
    }
}

float clamp_colour(float c)
{
    return c < 0.0f ? 0.0f : c > 255.0f ? 255.0f : c;
}

struct Seeds {
    float x0, x1, v0, v1, v2, c0, c1, size, life;
    explicit Seeds(const tParticleEmitter& e)
        : x0(e.SeedX0), x1(e.SeedX1), v0(e.SeedV0), v1(e.SeedV1), v2(e.SeedV2), c0(e.SeedC0), c1(e.SeedC1),
          size(e.SeedSize), life(e.SeedLife)
    {
    }
    explicit Seeds(float seed)
        : x0(seed), x1(EA::Math::fVURandom(seed)), v0(EA::Math::fVURandom(x1)), v1(EA::Math::fVURandom(v0)),
          v2(EA::Math::fVURandom(v1)), c0(EA::Math::fVURandom(v2)), c1(EA::Math::fVURandom(c0)),
          size(EA::Math::fVURandom(c1)), life(EA::Math::fVURandom(size))
    {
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

// One particle of an emitter at age t (damped units) from start with velocity, its blur copies appended.
void emit(const tParticleEmitter& e, const Seeds& s, float t, const t4Vector& start, const t4Vector& velocity,
          const float tint[4], std::vector<Particle>& out)
{
    float life = e.Life0 + e.LifeR * s.life;
    if (t < 0.0f || t >= life) return;
    int blur = e.NumBlur > 0 ? e.NumBlur : 1;
    for (int b = 0; b < blur; b++) {
        float tb = t - e.BlurStep * (float)b;
        if (tb < 0.0f) break;
        float td = tb < 2.7f ? tb : 2.7f;
        float drag = td * (td * 0.113f - 0.73f);
        Particle p;
        p.pos = start + e.Force * tb + (e.Force - velocity) * drag;
        p.pos.w = 1.0f;
        p.size = e.Size0 + e.SizeR * s.size + e.SizeFinalDelta * (tb / life);
        if (p.size <= 0.0f) continue;
        t4Vector c = e.C0 + e.Cr0 * s.c0 + e.Cr1 * s.c1 + e.Ct * tb;
        float fade = blur > 1 ? e.BlurAlpha * (float)(blur - b) : 1.0f;
        p.rgba[0] = clamp_colour(c.x * tint[0]);
        p.rgba[1] = clamp_colour(c.y * tint[1]);
        p.rgba[2] = clamp_colour(c.z * tint[2]);
        p.rgba[3] = clamp_colour(c.w * tint[3] * fade);
        if (p.rgba[3] <= 0.0f) continue;
        out.push_back(p);
    }
}

// A dynamic emitter's particles (colours, when given, tint each sub-emitter's: 128 = 1.0).
void build_dynamic(const tParticleEmitter& e, int numSub, int newest, const t4Vector* positions,
                   const t4Vector* velocities, const tByteColour* colours, std::vector<Particle>& out)
{
    if (numSub <= 0 || e.NumParticles <= 0 || e.Damp == 0.0f) return;
    int step = e.NumParticles / numSub;
    if (step <= 0) step = 1;
    for (int j = 0; j < numSub; j++) {
        int index = (j + newest) % numSub;
        int older = (j + 1 + newest) % numSub;
        const t4Vector& vel = velocities[index];
        if (!(vel.w > 0.0f)) continue; // disabled when it was restarted
        Seeds s(vel.w);
        float tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        if (colours) {
            tint[0] = colours[index].r / 128.0f;
            tint[1] = colours[index].g / 128.0f;
            tint[2] = colours[index].b / 128.0f;
            tint[3] = colours[index].a / 128.0f;
        }
        t4Vector pos = positions[index];
        t4Vector next = j + 1 < numSub ? positions[older] : pos;
        t4Vector v = vel / e.Damp;
        for (int k = 0; k < step; k++, s.step()) {
            float t = (float)(j * step + k) * e.TimeStep;
            float f = (float)k / (float)step;
            t4Vector start = pos + (next - pos) * f + e.Position + e.Xr0 * s.x0 + e.Xr1 * s.x1;
            t4Vector velocity = e.V0 + e.Vr0 * s.v0 + e.Vr1 * s.v1 + e.Vr2 * s.v2 + v;
            velocity.w = 0.0f;
            emit(e, s, t, start, velocity, tint, out);
        }
    }
}

} // namespace

void cPS2GraphicsMan::RenderParticleEmitter(const tParticleEmitter& e)
{
    if (cRenderToggles::m_DisableStaticEmitters) return;
    PushDrawState();
    SetAlphaSort(2, 0);
    SetDrawLayer(7);
    std::vector<Particle> particles;
    Seeds s(e);
    const float tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    for (int k = 0; k < e.NumParticles; k++, s.step()) {
        float t = e.EndTime - (float)k * e.TimeStep;
        t4Vector start = e.Position + e.Xr0 * s.x0 + e.Xr1 * s.x1 + e.Xi * (float)k;
        t4Vector velocity = e.V0 + e.Vr0 * s.v0 + e.Vr1 * s.v1 + e.Vr2 * s.v2;
        velocity.w = 0.0f;
        emit(e, s, t, start, velocity, tint, particles);
    }
    draw_particles(this, particles, e.UpperUV.x, e.UpperUV.y, e.LowerUV.x, e.LowerUV.y);
    PopDrawState();
}

void cPS2GraphicsMan::RenderDynamicParticleEmitter(const cDynamicEmitter* emitter)
{
    if (cRenderToggles::m_DisableDynamicEmitters) return;
    const tParticleEmitter& e = emitter->m_emitter;
    std::vector<Particle> particles;
    build_dynamic(e, emitter->m_numSubEmitters, emitter->m_subEmitterId + 1, emitter->m_positions,
                  emitter->m_velocities, 0, particles);
    draw_particles(this, particles, e.UpperUV.x, e.UpperUV.y, e.LowerUV.x, e.LowerUV.y);
}

void cPS2GraphicsMan::RenderDynamicParticleEmitter(const cDynamicColourEmitter* emitter)
{
    if (cRenderToggles::m_DisableDynamicEmitters) return;
    const tParticleEmitter& e = emitter->m_emitter;
    std::vector<Particle> particles;
    build_dynamic(e, emitter->m_numSubEmitters, emitter->m_subEmitterId + 1, emitter->m_positions,
                  emitter->m_velocities, emitter->m_colours, particles);
    draw_particles(this, particles, e.UpperUV.x, e.UpperUV.y, e.LowerUV.x, e.LowerUV.y);
}

namespace {

// A snow box's flakes: each from the three seeds (stepped per flake), moved by the particle offset, wrapped into the
// cell from min to max (box units) and mapped to the world; size scales the box's flake size.
void build_snow(const tSnowBoxData& d, float sizeScale, std::vector<Particle>& out)
{
    float sx = (float)(d.mRandSeed & 0x7FFFFF) / (float)0x800000 + 1.0f;
    float sy = (float)(d.mRandSeed2 & 0x7FFFFF) / (float)0x800000 + 1.0f;
    float sz = (float)(d.mRandSeed3 & 0x7FFFFF) / (float)0x800000 + 1.0f;
    const float* minP = &d.mMinX;
    const float* maxP = &d.mMaxX;
    const t4Vector& off = d.mParticleOffset;
    for (int i = 0; i < d.mNumFlakes; i++) {
        sx = EA::Math::fVURandom(sx);
        sy = EA::Math::fVURandom(sy);
        sz = EA::Math::fVURandom(sz);
        float p[3] = {sx + off.x, sy + off.y, sz + off.z};
        float lo[3] = {minP[0], minP[1], minP[2]};
        float hi[3] = {maxP[0], maxP[1], maxP[2]};
        for (int a = 0; a < 3; a++) {
            float span = hi[a] - lo[a];
            if (span <= 0.0f) span = 1.0f;
            float f = (p[a] - lo[a]) / span;
            f -= floorf(f);
            p[a] = lo[a] + f * span;
        }
        Particle part;
        part.pos = d.mSnowBoxToWorldMatrix * t4Vector(p[0], p[1], p[2], 1.0f);
        part.pos.w = 1.0f;
        part.size = d.mFlakeSize * sizeScale;
        part.rgba[0] = clamp_colour(d.mColour.x);
        part.rgba[1] = clamp_colour(d.mColour.y);
        part.rgba[2] = clamp_colour(d.mColour.z);
        part.rgba[3] = clamp_colour(d.mColour.w);
        out.push_back(part);
    }
}

} // namespace

void cPS2GraphicsMan::RenderSnowBoxFlakes(const tSnowBoxData& data)
{
    SetAlphaSort(2, 0);
    std::vector<Particle> particles;
    build_snow(data, 1.0f, particles);
    draw_particles(this, particles, 0.0f, 0.0f, 1.0f, 1.0f);
    SetAlphaSort(0, 0);
}

void cPS2GraphicsMan::RenderSnowBoxFluffs(const tSnowBoxData& data)
{
    SetAlphaSort(2, 0);
    std::vector<Particle> particles;
    build_snow(data, 1.0f, particles);
    draw_particles(this, particles, 0.0f, 0.0f, 1.0f, 1.0f);
    SetAlphaSort(0, 0);
}

// A course patch's snow sparkles (cPS2BezierMan::DrawSparkles sent the patch's coefficient rows bm, the sparkle
// rotation, colour and sizes to a VU1 program that isn't in the decomp). Rebuilt from those inputs (PORT:
// provisional): count points scattered over the patch from VU0-style random numbers seeded by the patch itself, so
// each one stays where it is from frame to frame; each has a random facet direction turned by the rotation, which
// DrawPatches spins with the camera's position, and glints while that faces up, so the sparkles twinkle as the
// rider moves. Their size is sizes[0] in the world, held between sizes[1] and sizes[2] PS2 screen pixels. The draw
// state (QueueSparkles) adds the snow under them by their alpha (blend mode 21).
void portDrawPatchSparkles(cPS2GraphicsMan* graphics, const t4Vector* bm, int count, const t4Matrix& rotation,
                           const t4Vector& colour, const float* sizes)
{
    if (!bm || count <= 0 || PORT_ENV_ONCE("SSX3AR_NO_SPARKLES")) {
        return;
    }
    if (count > 512) count = 512;
    if (graphics->NetMatrixValid == 0) graphics->ComputeNetMatrix();
    // A seed in [1, 2) from the patch's own first coefficient bits.
    unsigned int bits;
    memcpy(&bits, &bm[3].x, sizeof(bits));
    bits ^= (unsigned int)(bm[7].y * 7.0f) * 2654435761u;
    float seed = 1.0f + (float)(bits & 0x7FFFFF) / (float)0x800000;
    t4Vector right, up;
    camera_axes(graphics, right, up);
    const port::gfx::ClipMap cm = port::gfx::clip_map(graphics);
    std::vector<Particle> particles;
    particles.reserve(count);
    for (int k = 0; k < count; k++) {
        float r[5];
        for (int j = 0; j < 5; j++) {
            seed = EA::Math::fVURandom(seed);
            r[j] = seed - 1.0f; // [0, 1)
        }
        // The point on the patch at (s, t): bm rows as tBezierCache::BuildPositions evaluates them.
        float s = r[0], t = r[1];
        t4Vector rowS(s * s * s, s * s, s, 1.0f), rowT(t * t * t, t * t, t, 1.0f);
        t4Vector partial[4];
        for (int q = 0; q < 4; q++) {
            partial[q] = bm[4 * q] * rowS.x + bm[4 * q + 1] * rowS.y + bm[4 * q + 2] * rowS.z + bm[4 * q + 3] * rowS.w;
        }
        t4Vector pos = partial[0] * rowT.x + partial[1] * rowT.y + partial[2] * rowT.z + partial[3] * rowT.w;
        pos.w = 1.0f;
        // The facet, turned by the camera-driven rotation: glints while it points up within about 40 degrees,
        // brightest straight up (about one sparkle in eight shows at a time).
        t4Vector facet(r[2] * 2.0f - 1.0f, r[3] * 2.0f - 1.0f, r[4] * 2.0f - 1.0f, 0.0f);
        float len = sqrtf(facet.x * facet.x + facet.y * facet.y + facet.z * facet.z);
        if (len < 1e-4f) continue;
        t4Vector turned = rotation * facet;
        float glint = (turned.z / len - 0.75f) * 4.0f;
        if (glint <= 0.0f) continue;
        if (glint > 1.0f) glint = 1.0f;
        // World size held to the screen-size range (PS2 pixels: the 640-wide screen spans clip x -1 .. 1).
        port::gfx::Vertex c, e;
        port::gfx::clip_apply(cm, pos, c);
        if (c.w <= 0.0f) continue;
        t4Vector edge = pos + right * sizes[0];
        edge.w = 1.0f;
        port::gfx::clip_apply(cm, edge, e);
        if (e.w <= 0.0f) continue;
        float pixels = fabsf(e.x / e.w - c.x / c.w) * 320.0f;
        float size = sizes[0];
        if (pixels > 1e-4f) {
            float held = pixels < sizes[1] ? sizes[1] : pixels > sizes[2] ? sizes[2] : pixels;
            size = sizes[0] * held / pixels;
        }
        if (size <= 0.0f) continue;
        Particle part;
        part.pos = pos;
        part.size = size;
        part.rgba[0] = clamp_colour(colour.x);
        part.rgba[1] = clamp_colour(colour.y);
        part.rgba[2] = clamp_colour(colour.z);
        part.rgba[3] = clamp_colour(colour.w * glint);
        particles.push_back(part);
    }
    draw_particles(graphics, particles, 0.0f, 0.0f, 1.0f, 1.0f);
}
