// Copied from SSX Universe's SSX 3 port (games/ssx3/port/game/graphics_particles.cpp): changed only to run in SSX Online (// ONLINE:).
// Particles, falling snow and snow sparkles, natively: cPS2GraphicsMan::RenderParticleEmitter,
// RenderDynamicParticleEmitter, RenderSnowBoxFlakes/Fluffs and the course patches' sparkles.
//
// On the PS2 these uploaded an emitter (tParticleEmitter, 21 quadwords), a snow box (tSnowBoxData) or a patch to VU1,
// and a microprogram made every particle from it. The programs aren't in the decomp; this file does what they do,
// read from the retail executable's VU1 images (draw type 4 at 0x439A40: entries 0x0, 0x510, 0xA00, 0xF10 and 0x1460;
// draw type 5 at 0x43B3F0: entries 0x0 and 0x408):
//
// - Random values: floats in [1, 2) stepped by VU0's R register (EA::Math::fVURandom). A static emitter steps each
//   of its nine seeds once per particle. A dynamic one has a single stream per sub-emitter, seeded by its velocity's
//   w, that gives each particle its nine values in turn.
// - Time: in damped units (seconds times Damp). Particle k is EndTime - k * TimeStep old; its life is
//   Life0 + LifeR * r.
// - Motion: start + Force * t + (Force - velocity) * d(t), d(t) = t * (0.113 t - 0.73) with t capped at 2.7 inside d.
// - Size: Size0 + SizeR * r, growing by SizeFinalDelta over the life. It is the distance from the middle to the edge,
//   held to 64 PS2 pixels (128 in the coloured programs). Colour (128 = 1.0): C0 + Cr0 * r + Cr1 * r + Ct * t, the
//   same for every blur copy; copy b has its alpha times 1 - b * BlurAlpha.
// - Dynamic emitters: sub-emitter j's Step particles are (j * Step + k) * TimeStep old, and take their start, velocity
//   and colour from between it and the next older one. The coloured program multiplies C0 by the colour (255 = 1.0)
//   and holds red, green and blue to 128; the avalanche one uses half the colour, faded by 1 - (t / life)^2.
// - Snow: each flake's place in the unit box comes from the three seeds, moved by the box's offset and by one box back
//   into the cell being drawn. Fluffs fade near and far.
//
// The programs left out a particle whose middle was off the screen; these are cut at the screen's edge instead.
#include "port/sys_alloc.h"
#include "common.h"
#include "render/ps2graphicsman.h"
#include <math.h>
#include <string.h>
#include <algorithm>
#include <vector>
#include "eamath.h"
#include "render/particle.h"
#include "render/rendertoggles.h"
#include "visualfx/snowfall.h"
#include "port/log.h"
#include "port/graphics_man_internal.h"

namespace ssx::online::ssx3::game {

using port::gfx::Vertex;

namespace {

// A particle in clip space (port::gfx::ClipMap's), with its colour in the console's units.
struct Particle {
    Vertex pos;
    float size;
    float rgba[4];
};

// What turns a particle's size into clip space, as the programs' constants did (the projection's scale and the
// screen's in pixels). A width held to a number of PS2 pixels stays in proportion in wider pictures.
struct Screen {
    port::gfx::ClipMap clip;
    float perSizeX, perSizeY;   // clip units per unit of size
    float perPixelX, perPixelY; // clip units (at w 1) per PS2 pixel
};

// For points in the world, or already in the camera's space.
Screen screen_for(const cPS2GraphicsMan* gm, bool world)
{
    Screen s;
    s.clip = world ? port::gfx::clip_map(gm) : port::gfx::clip_map(gm, gm->ProjMatrix);
    int tw, th;
    port::gfx::target_size(&tw, &th);
    const float px = fabsf(gm->ProjMatrix.Matrix.M[0][0]), py = fabsf(gm->ProjMatrix.Matrix.M[1][1]);
    s.perPixelX = 2.0f / (float)tw;
    s.perPixelY = 2.0f / (float)th;
    s.perSizeX = px * fabsf(gm->ScreenScale.x) * s.perPixelX;
    s.perSizeY = py * fabsf(gm->ScreenScale.y) * s.perPixelY;
    const float narrow = py > 0.0f ? px / py * (4.0f / 3.0f) : 1.0f;
    if (narrow < 1.0f) s.perPixelX *= narrow;
    return s;
}

Screen world_screen(cPS2GraphicsMan* gm)
{
    if (gm->NetMatrixValid == 0) gm->ComputeNetMatrix();
    return screen_for(gm, true);
}

// Whether a particle's middle is between the near and far planes, where the programs drew it.
bool in_depth(const Vertex& v)
{
    return v.w > 0.0f && v.z >= 0.0f && v.z <= v.w;
}

// Queues the particles as quads with the current draw state, their half extents held between minPixels and maxPixels.
void draw_particles(cPS2GraphicsMan* gm, const Screen& screen, const port::sys_vector<Particle>& particles, float u0,
                    float v0, float u1, float v1, float minPixels, float maxPixels)
{
    if (particles.empty()) return;
    Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangles, true, (int)particles.size() * 6);
    static const float corner[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    for (const Particle& p : particles) {
        const float w = p.pos.w;
        float hx = fabsf(p.size) * screen.perSizeX, hy = fabsf(p.size) * screen.perSizeY;
        hx = std::min(std::max(hx, minPixels * screen.perPixelX * w), maxPixels * screen.perPixelX * w);
        hy = std::min(std::max(hy, minPixels * screen.perPixelY * w), maxPixels * screen.perPixelY * w);
        for (int c = 0; c < 6; c++, v++) {
            v->x = p.pos.x + corner[c][0] * hx;
            v->y = p.pos.y + corner[c][1] * hy;
            v->z = p.pos.z;
            v->w = w;
            v->s = corner[c][0] < 0 ? u0 : u1;
            v->t = corner[c][1] < 0 ? v1 : v0;
            v->r = p.rgba[0];
            v->g = p.rgba[1];
            v->b = p.rgba[2];
            v->a = p.rgba[3];
        }
    }
}

float clamp_colour(float c, float most = 255.0f)
{
    return c < 0.0f ? 0.0f : c > most ? most : c;
}

struct Seeds {
    float x0, x1, v0, v1, v2, c0, c1, size, life;
    explicit Seeds(const tParticleEmitter& e)
        : x0(e.SeedX0), x1(e.SeedX1), v0(e.SeedV0), v1(e.SeedV1), v2(e.SeedV2), c0(e.SeedC0), c1(e.SeedC1),
          size(e.SeedSize), life(e.SeedLife)
    {
        step();
    }
    // The next nine values of a sub-emitter's stream.
    explicit Seeds(float& stream)
        : x0(next(stream)), x1(next(stream)), v0(next(stream)), v1(next(stream)), v2(next(stream)),
          c0(next(stream)), c1(next(stream)), size(next(stream)), life(next(stream))
    {
    }
    static float next(float& stream)
    {
        stream = EA::Math::fVURandom(stream);
        return stream;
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
void emit(const tParticleEmitter& e, const Screen& screen, const Seeds& s, float t, float life, const t4Vector& start,
          const t4Vector& velocity, const float rgba[4], port::sys_vector<Particle>& out)
{
    const float size = e.Size0 + e.SizeR * s.size + e.SizeFinalDelta * (t / life);
    float fade = 1.0f;
    int blur = e.NumBlur > 0 ? e.NumBlur : 1;
    for (int b = 0; b < blur; b++) {
        float tb = t - e.BlurStep * (float)b;
        if (tb < 0.0f) break;
        float td = tb < 2.7f ? tb : 2.7f;
        float drag = td * (td * 0.113f - 0.73f);
        t4Vector pos = start + e.Force * tb + (e.Force - velocity) * drag;
        pos.w = 1.0f;
        Particle p;
        port::gfx::clip_apply(screen.clip, pos, p.pos);
        if (!in_depth(p.pos)) continue;
        p.size = size;
        p.rgba[0] = rgba[0];
        p.rgba[1] = rgba[1];
        p.rgba[2] = rgba[2];
        p.rgba[3] = clamp_colour(rgba[3] * fade);
        fade -= e.BlurAlpha;
        if (p.rgba[3] > 0.0f) out.push_back(p);
    }
}

enum DynamicProgram { kPlain, kColoured, kAvalanche };

// A dynamic emitter's particles (colours: the sub-emitters', for the coloured and avalanche programs).
void build_dynamic(const tParticleEmitter& e, const Screen& screen, DynamicProgram program, int numSub, int newest,
                   const t4Vector* positions, const t4Vector* velocities, const tByteColour* colours,
                   port::sys_vector<Particle>& out)
{
    if (numSub <= 0 || e.NumParticles <= 0) return;
    int step = e.NumParticles / numSub;
    if (step <= 0) return;
    for (int j = 0; j < numSub; j++) {
        int index = (j + newest) % numSub;
        int older = j + 1 < numSub ? (j + 1 + newest) % numSub : index;
        const t4Vector& vel = velocities[index];
        if (!(vel.w >= 1.0f)) continue; // disabled when it was restarted
        float stream = vel.w;
        for (int k = 0; k < step; k++) {
            const Seeds s(stream);
            const float t = (float)(j * step + k) * e.TimeStep;
            const float life = e.Life0 + e.LifeR * s.life;
            if (t >= life) continue;
            const float f = (float)k / (float)step;
            t4Vector start = positions[index] + (positions[older] - positions[index]) * f + e.Position +
                             e.Xr0 * s.x0 + e.Xr1 * s.x1 + e.Xi * t;
            t4Vector velocity = vel + (velocities[older] - vel) * f + e.V0 + e.Vr0 * s.v0 + e.Vr1 * s.v1 +
                                e.Vr2 * s.v2;
            float rgba[4];
            float tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            if (colours) {
                const tByteColour& a = colours[index];
                const tByteColour& b = colours[older];
                tint[0] = ((float)a.r + ((float)b.r - (float)a.r) * f) / 255.0f;
                tint[1] = ((float)a.g + ((float)b.g - (float)a.g) * f) / 255.0f;
                tint[2] = ((float)a.b + ((float)b.b - (float)a.b) * f) / 255.0f;
                tint[3] = ((float)a.a + ((float)b.a - (float)a.a) * f) / 255.0f;
            }
            if (program == kAvalanche) {
                const float age = t / life;
                for (int c = 0; c < 3; c++) rgba[c] = clamp_colour(tint[c] * 127.5f, 128.0f);
                rgba[3] = clamp_colour((1.0f - age * age) * 128.0f * e.Cr0.w, 128.0f);
            } else {
                const float most = program == kColoured ? 128.0f : 255.0f;
                t4Vector spread = e.Cr0 * s.c0 + e.Cr1 * s.c1 + e.Ct * t;
                rgba[0] = clamp_colour(e.C0.x * tint[0] + spread.x, most);
                rgba[1] = clamp_colour(e.C0.y * tint[1] + spread.y, most);
                rgba[2] = clamp_colour(e.C0.z * tint[2] + spread.z, most);
                rgba[3] = e.C0.w * tint[3] + spread.w;
            }
            emit(e, screen, s, t, life, start, velocity, rgba, out);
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
    port::sys_vector<Particle> particles;
    const Screen screen = world_screen(this);
    Seeds s(e);
    for (int k = 0; k < e.NumParticles; k++, s.step()) {
        const float t = e.EndTime - (float)k * e.TimeStep;
        if (t < 0.0f) break;
        const float life = e.Life0 + e.LifeR * s.life;
        if (t >= life) continue;
        t4Vector start = e.Position + e.Xr0 * s.x0 + e.Xr1 * s.x1 + e.Xi * (float)k;
        t4Vector velocity = e.V0 + e.Vr0 * s.v0 + e.Vr1 * s.v1 + e.Vr2 * s.v2;
        t4Vector c = e.C0 + e.Cr0 * s.c0 + e.Cr1 * s.c1 + e.Ct * t;
        const float rgba[4] = {clamp_colour(c.x), clamp_colour(c.y), clamp_colour(c.z), c.w};
        emit(e, screen, s, t, life, start, velocity, rgba, particles);
    }
    draw_particles(this, screen, particles, e.UpperUV.x, e.UpperUV.y, e.LowerUV.x, e.LowerUV.y, 0.0f, 64.0f);
    PopDrawState();
}

void cPS2GraphicsMan::RenderDynamicParticleEmitter(const cDynamicEmitter* emitter)
{
    if (cRenderToggles::m_DisableDynamicEmitters) return;
    const tParticleEmitter& e = emitter->m_emitter;
    port::sys_vector<Particle> particles;
    const Screen screen = world_screen(this);
    build_dynamic(e, screen, kPlain, emitter->m_numSubEmitters, emitter->m_subEmitterId + 1, emitter->m_positions,
                  emitter->m_velocities, 0, particles);
    draw_particles(this, screen, particles, e.UpperUV.x, e.UpperUV.y, e.LowerUV.x, e.LowerUV.y, 0.0f, 64.0f);
}

void cPS2GraphicsMan::RenderDynamicParticleEmitter(const cDynamicColourEmitter* emitter)
{
    if (cRenderToggles::m_DisableDynamicEmitters) return;
    const tParticleEmitter& e = emitter->m_emitter;
    port::sys_vector<Particle> particles;
    const Screen screen = world_screen(this);
    build_dynamic(e, screen, emitter->m_IsAvalanche ? kAvalanche : kColoured, emitter->m_numSubEmitters,
                  emitter->m_subEmitterId + 1, emitter->m_positions, emitter->m_velocities, emitter->m_colours,
                  particles);
    draw_particles(this, screen, particles, e.UpperUV.x, e.UpperUV.y, e.LowerUV.x, e.LowerUV.y, 0.0f, 128.0f);
}

namespace {

// A snow seed as the R register took it: its low 23 bits.
float snow_seed(int seed)
{
    return 1.0f + (float)(seed & 0x7FFFFF) / (float)0x800000;
}

// A snow box's flakes, or its fluffs, which fade in from the camera and out again towards the box's far side.
void draw_snow(cPS2GraphicsMan* gm, const tSnowBoxData& d, bool fluffs)
{
    // The box's matrix goes to the camera's space; only the projection follows.
    const Screen screen = screen_for(gm, false);
    float r[3] = {EA::Math::fVURandom(snow_seed(d.mRandSeed)), EA::Math::fVURandom(snow_seed(d.mRandSeed2)),
                  EA::Math::fVURandom(snow_seed(d.mRandSeed3))};
    const float offset[3] = {d.mParticleOffset.x, d.mParticleOffset.y, d.mParticleOffset.z};
    const float least[3] = {d.mMinX, d.mMinY, d.mMinZ};
    const float most[3] = {d.mMaxX, d.mMaxY, d.mMaxZ};
    const float(*proj)[4] = gm->ProjMatrix.Matrix.M;
    port::sys_vector<Particle> particles;
    particles.reserve(d.mNumFlakes > 0 ? d.mNumFlakes : 0);
    for (int i = 0; i < d.mNumFlakes; i++) {
        float p[3];
        float over = 0.0f;
        for (int a = 0; a < 3; a++) {
            r[a] = EA::Math::fVURandom(r[a]);
            p[a] = r[a] + offset[a];
            if (p[a] < least[a]) p[a] += 1.0f;
            over = p[a] - most[a];
            if (over >= 0.0f) p[a] -= 1.0f;
        }
        t4Vector pos = d.mSnowBoxToWorldMatrix * t4Vector(p[0], p[1], p[2], 1.0f);
        pos.w = 1.0f;
        Particle part;
        port::gfx::clip_apply(screen.clip, pos, part.pos);
        if (!in_depth(part.pos)) continue;
        part.size = d.mFlakeSize;
        part.rgba[0] = clamp_colour(d.mColour.x);
        part.rgba[1] = clamp_colour(d.mColour.y);
        part.rgba[2] = clamp_colour(d.mColour.z);
        float alpha = d.mColour.w;
        if (fluffs) {
            const float depth = (pos.z * proj[2][2] + proj[3][2]) / d.mBoxScale;
            // The near fade's test reads a register the loop has reused (it holds the last distance past the cell's
            // far side, over, not the 0.3 it was loaded with), so retail only fades the nearest fluffs.
            if (over - depth >= 0.0f) {
                alpha *= clamp_colour(depth * 3.33f, 1.0f);
            } else if (depth > 0.8f) {
                alpha *= clamp_colour(1.0f - (depth - 0.8f) * 3.33f, 1.0f);
            }
        }
        part.rgba[3] = clamp_colour(alpha);
        if (part.rgba[3] > 0.0f) particles.push_back(part);
    }
    draw_particles(gm, screen, particles, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0e6f);
}

} // namespace

void cPS2GraphicsMan::RenderSnowBoxFlakes(const tSnowBoxData& data)
{
    SetAlphaSort(2, 0);
    draw_snow(this, data, false);
    SetAlphaSort(0, 0);
}

void cPS2GraphicsMan::RenderSnowBoxFluffs(const tSnowBoxData& data)
{
    SetAlphaSort(2, 0);
    draw_snow(this, data, true);
    SetAlphaSort(0, 0);
}

// A course patch's snow sparkles (cPS2BezierMan::DrawSparkles; the microprogram at 0x1460): count points scattered
// over the patch, 12 units above it, from random numbers that start from the patch's own coefficients, so each stays
// where it is from frame to frame. Each has a random facet; it shows while the facet is on the camera's side (the
// guard band matrix's z column turned by the rotation, which spins with the camera's position), the brighter the more it
// faces it, so the sparkles twinkle as the rider moves. Their half extent is sizes[0] in the world, held between
// sizes[1] and sizes[2] PS2 pixels. The draw state (QueueSparkles) adds the snow under them by their alpha.
void portDrawPatchSparkles(cPS2GraphicsMan* graphics, const t4Vector* bm, int count, const t4Matrix& rotation,
                           const t4Vector& colour, const float* sizes)
{
    if (!bm || count <= 0 || PORT_ENV_ONCE("SSX3AR_NO_SPARKLES")) {
        return;
    }
    const Screen screen = world_screen(graphics);
    // The program is given the guard band's matrix, whose x and y are a fraction of the screen's.
    const float* z = graphics->GuardBandMatrix.Matrix.M[2];
    const float(*turn)[4] = rotation.Matrix.M;
    float facing[3];
    for (int c = 0; c < 3; c++) {
        facing[c] = turn[0][c] * z[0] + turn[1][c] * z[1] + turn[2][c] * z[2] + turn[2][c] * z[3];
    }
    // The random numbers' state: the sums of the first rows the program starts from.
    const float bias = 1.04412f;
    const float sumA = bm[0].x + bm[1].x + bm[0].y + bm[1].y + bm[0].z + bm[1].z + 3.0f * bias;
    const float sumB = bm[1].x + bm[2].x + bm[1].y + bm[2].y + bm[1].z + bm[2].z + 3.0f * bias;
    float facet[3] = {bm[1].x + bm[2].w + bias, bm[2].y + bm[1].y + bias, bm[3].z + bm[0].w + bias};
    float lastS = sumA, lastT = sumB;
    float s3 = 0.0f, s2 = 0.0f, t3 = 0.0f;
    port::sys_vector<Particle> particles;
    particles.reserve(count);
    for (int k = 0; k < count; k++) {
        facet[2] += s3;
        facet[0] += s2;
        facet[1] += lastT;
        const float seedZ = facet[2] + t3;
        facet[0] += facet[1];
        facet[1] += facet[2];
        facet[2] = EA::Math::fVURandom(seedZ) - 1.5f;
        facet[0] = EA::Math::fVURandom(facet[0]) - 1.5f;
        facet[1] = EA::Math::fVURandom(facet[1]) - 1.5f;
        const float seedS = lastS + lastT;
        const float seedT = lastT + seedS;
        const float s = EA::Math::fVURandom(seedS) - 1.0f;
        const float t = EA::Math::fVURandom(seedT) - 1.0f;
        lastS = s;
        lastT = t;
        s2 = s * s;
        s3 = s2 * s;
        const float t2 = t * t;
        t3 = t2 * t;
        float glint = facet[0] * facing[0] + facet[1] * facing[1] + facet[2] * facing[2];
        if (glint < 0.0f) continue;
        if (glint > 1.0f) glint = 1.0f;
        // The point on the patch at (s, t): bm rows as tBezierCache::BuildPositions evaluates them.
        t4Vector partial[4];
        for (int q = 0; q < 4; q++) {
            partial[q] = bm[4 * q] * s3 + bm[4 * q + 1] * s2 + bm[4 * q + 2] * s + bm[4 * q + 3];
        }
        t4Vector pos = partial[0] * t3 + partial[1] * t2 + partial[2] * t + partial[3];
        pos.z += 12.0f;
        pos.w = 1.0f;
        Particle part;
        port::gfx::clip_apply(screen.clip, pos, part.pos);
        if (!in_depth(part.pos)) continue;
        part.size = sizes[0];
        part.rgba[0] = clamp_colour(colour.x);
        part.rgba[1] = clamp_colour(colour.y);
        part.rgba[2] = clamp_colour(colour.z);
        part.rgba[3] = glint * 128.0f;
        particles.push_back(part);
    }
    draw_particles(graphics, screen, particles, 0.0f, 0.0f, 1.0f, 1.0f, sizes[1], sizes[2]);
}

} // namespace ssx::online::ssx3::game
