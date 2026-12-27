#include "visualfx/fxworld.h"

#include "ai/riderhandler.h"
#include "eamath.h"
#include "intersect/bxnash.h"
#include "render/particle.h"
#include "visualfx/boardtrailfx.h"
#include "visualfx/boardwakefx.h"

#include <algorithm>
#include <cmath>

namespace ssx::online::ssx3::game {
namespace {

unsigned int seed = 1;

// The nine values a particle has of its own, each the next of one stream (graphics_particles.cpp, Seeds).
struct tSeeds {
    explicit tSeeds(float& stream)
    {
        for (float* v : {&X0, &X1, &V0, &V1, &V2, &C0, &C1, &Size, &Life}) {
            stream = EA::Math::fVURandom(stream);
            *v = stream;
        }
    }
    float X0, X1, V0, V1, V2, C0, C1, Size, Life;
};

float share(float value) { return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f; }

} // namespace

float FXRand(float range)
{
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>(seed >> 8) / 16777216.0f * range;
}
float FXRand(float lo, float hi) { return lo + FXRand(1.0f) * (hi - lo); }

tARGB thrownColour(const tARGB& ground, int surface)
{
    const int kIce = 4, kBlackIce = 14;
    if ((surface != kIce && surface != kBlackIce) || SSXApp->getGame()->getNash()->isWorld()) {
        return ground;
    }
    const float kWhite = 0.5f; // as the colours here have it
    const auto paler = [&](float c) { return ps2_max(c, (c + kWhite) * 0.5f); };
    return tARGB(ground.A, paler(ground.R), paler(ground.G), paler(ground.B));
}

// The game has a table of noise; smooth steps from one random value to the next do as well for how much snow flies.
float perlinNoise(float x, int octaves)
{
    const auto value = [](int at) {
        unsigned int h = static_cast<unsigned int>(at) * 2654435761u;
        h = (h ^ (h >> 15)) * 2246822519u;
        return static_cast<float>((h ^ (h >> 13)) & 0xFFFF) / 65535.0f - 0.5f;
    };
    float total = 0.0f, last = 0.0f, amplitude = 1.0f;
    x *= 16.0f; // the table has about that many ups and downs
    for (int i = 0; i < octaves; i++, x *= 2.0f, amplitude *= 0.5f) {
        const float floor = std::floor(x), part = x - floor, smooth = part * part * (3.0f - 2.0f * part);
        last = (value(static_cast<int>(floor)) * (1.0f - smooth) + value(static_cast<int>(floor) + 1) * smooth) * amplitude;
        total += last;
    }
    return total + last;
}

namespace {

// What the microprogram drew of a dynamic emitter: with the sub-emitters' colours, or plain (whose colours go up to 255).
void drawDynamic(const cBaseClass_DynamicEmitter& emitter, const tByteColour* colours, tRiderEffects& to)
{
    const tParticleEmitter& e = emitter.m_emitter;
    const int groups = emitter.m_numSubEmitters;
    const int each = groups > 0 ? e.NumParticles / groups : 0;
    const int texture = emitter.TextureId + static_cast<int>(emitter.mCurrentFlipTexture);
    for (int j = 0; j < groups && each > 0; j++) {
        const int index = (j + emitter.m_subEmitterId + 1) % groups;
        const int older = j + 1 < groups ? (j + 2 + emitter.m_subEmitterId) % groups : index;
        const t4Vector& from = emitter.m_velocities[index];
        if (!(from.w >= 1.0f)) {
            continue; // off when its turn came
        }
        float stream = from.w;
        for (int k = 0; k < each; k++) {
            const tSeeds s(stream);
            const float t = static_cast<float>(j * each + k) * e.TimeStep;
            const float life = e.Life0 + e.LifeR * s.Life;
            if (t >= life) {
                continue;
            }
            const float f = static_cast<float>(k) / static_cast<float>(each);
            const t4Vector start = emitter.m_positions[index] + (emitter.m_positions[older] - emitter.m_positions[index]) * f +
                                   e.Position + e.Xr0 * s.X0 + e.Xr1 * s.X1 + e.Xi * t;
            const t4Vector velocity = from + (emitter.m_velocities[older] - from) * f + e.V0 + e.Vr0 * s.V0 + e.Vr1 * s.V1 + e.Vr2 * s.V2;
            const auto at = [&](float time) {
                const float slowed = ps2_min(time, 2.7f);
                return start + e.Force * time + (e.Force - velocity) * (slowed * (slowed * 0.113f - 0.73f));
            };
            static const tByteColour kWhite(255, 255, 255, 255);
            const tByteColour &a = colours ? colours[index] : kWhite, &b = colours ? colours[older] : kWhite;
            const auto tint = [f](unsigned char x, unsigned char y) { return (static_cast<float>(x) + static_cast<float>(y - x) * f) / 255.0f; };
            const t4Vector spread = e.Cr0 * s.C0 + e.Cr1 * s.C1 + e.Ct * t;
            // 128 is 1. With the sub-emitters' colours that is the most there is; plain ones go up to 255, twice as bright as the picture.
            const auto part = [&](float c) { return ps2_min(ps2_max(c, 0.0f), colours ? 128.0f : 255.0f) / 128.0f; };
            // Its blur copies, each fainter by BlurAlpha.
            float fade = 1.0f;
            for (int c = 0; c < (e.NumBlur > 0 ? e.NumBlur : 1); c++, fade -= e.BlurAlpha) {
                const float tb = t - e.BlurStep * static_cast<float>(c);
                if (tb < 0.0f) {
                    break;
                }
                tRiderEffects::tPuff puff;
                puff.Texture = texture;
                puff.P = at(tb);
                puff.Moved = puff.P - at(tb - TICK_DT * e.Damp);
                puff.Size = std::abs(e.Size0 + e.SizeR * s.Size + e.SizeFinalDelta * (t / life));
                puff.Colour[0] = part(e.C0.x * tint(a.r, b.r) + spread.x);
                puff.Colour[1] = part(e.C0.y * tint(a.g, b.g) + spread.y);
                puff.Colour[2] = part(e.C0.z * tint(a.b, b.b) + spread.z);
                puff.Colour[3] = share((e.C0.w * tint(a.a, b.a) + spread.w) * fade / 128.0f);
                puff.Adds = emitter.BlendMode == 0; // gBlendTable's 7: light on top
                if (puff.Colour[3] > 0.0f) {
                    to.Puffs.push_back(puff);
                }
            }
        }
    }
}

} // namespace

void drawParticles(const cDynamicColourEmitter& emitter, tRiderEffects& to) { drawDynamic(emitter, emitter.m_colours, to); }
void drawParticles(const cDynamicEmitter& emitter, tRiderEffects& to) { drawDynamic(emitter, 0, to); }

void drawSparks(const tParticleEmitter& e, tRiderEffects& to)
{
    // Each of the nine seeds steps once for each particle (graphics_particles.cpp, Seeds(e)).
    float seeds[9] = {e.SeedX0, e.SeedX1, e.SeedV0, e.SeedV1, e.SeedV2, e.SeedC0, e.SeedC1, e.SeedSize, e.SeedLife};
    const auto step = [&] {
        for (float& seed : seeds) seed = EA::Math::fVURandom(seed);
    };
    step();
    for (int k = 0; k < e.NumParticles; k++, step()) {
        const float t = e.EndTime - static_cast<float>(k) * e.TimeStep;
        if (t < 0.0f) {
            break;
        }
        const float life = e.Life0 + e.LifeR * seeds[8];
        if (t >= life) {
            continue;
        }
        const t4Vector start = e.Position + e.Xr0 * seeds[0] + e.Xr1 * seeds[1] + e.Xi * static_cast<float>(k);
        const t4Vector velocity = e.V0 + e.Vr0 * seeds[2] + e.Vr1 * seeds[3] + e.Vr2 * seeds[4];
        const t4Vector c = e.C0 + e.Cr0 * seeds[5] + e.Cr1 * seeds[6] + e.Ct * t;
        const float size = std::abs(e.Size0 + e.SizeR * seeds[7] + e.SizeFinalDelta * (t / life));
        const auto at = [&](float time) {
            const float slowed = ps2_min(time, 2.7f);
            return start + e.Force * time + (e.Force - velocity) * (slowed * (slowed * 0.113f - 0.73f));
        };
        // Its blur copies, each fainter by BlurAlpha.
        float fade = 1.0f;
        for (int b = 0; b < (e.NumBlur > 0 ? e.NumBlur : 1); b++, fade -= e.BlurAlpha) {
            const float tb = t - e.BlurStep * static_cast<float>(b);
            if (tb < 0.0f) {
                break;
            }
            tRiderEffects::tPuff puff;
            puff.Texture = kSparkTexture;
            puff.P = at(tb);
            puff.Moved = puff.P - at(tb - TICK_DT * e.Damp);
            puff.Size = size;
            puff.Colour[0] = share(c.x / 255.0f);
            puff.Colour[1] = share(c.y / 255.0f);
            puff.Colour[2] = share(c.z / 255.0f);
            puff.Colour[3] = share(c.w * fade / 128.0f);
            puff.Adds = true;
            if (puff.Colour[3] > 0.0f) {
                to.Puffs.push_back(puff);
            }
        }
    }
}

void drawFlash(const t4Vector& at, float size, tRiderEffects& to)
{
    tRiderEffects::tPuff puff;
    puff.Texture = kSparkTexture;
    puff.P = at;
    puff.Moved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    puff.Size = size;
    for (float& c : puff.Colour) c = 1.0f;
    puff.Adds = true;
    to.Puffs.push_back(puff);
}

void drawSprite(int texture, const t4Vector& at, const t4Vector& moved, float size, float alpha, float bright, tRiderEffects& to)
{
    tRiderEffects::tPuff puff;
    puff.Texture = texture;
    puff.P = at;
    puff.Moved = moved;
    puff.Size = size;
    puff.Colour[0] = puff.Colour[1] = puff.Colour[2] = share(bright);
    puff.Colour[3] = share(alpha);
    puff.Adds = true;
    to.Puffs.push_back(puff);
}

void drawStrip(int texture, int count, const tBxVertex* verts, const t4Vector& first, const t4Vector& rest, bool wraps, bool adds, tRiderEffects& to)
{
    const auto edge = [&](const tBxVertex& v, const t4Vector& moved) {
        // 128 is 1, and colours go up to 255: twice as bright as the texture.
        const auto part = [](unsigned int c) { return static_cast<float>(c) / 128.0f; };
        to.Edges.push_back({v.p, moved, v.u, v.v, {part(v.r), part(v.g), part(v.b), share(part(v.a))}});
    };
    const int start = static_cast<int>(to.Edges.size()), single = count % 2;
    if (single) {
        edge(verts[0], first);
    }
    for (int i = 0; i < count; i++) {
        edge(verts[i], i < 2 + single ? first : rest);
    }
    to.Ribbons.push_back({texture, start, count + single, adds, wraps});
}

void drawBoardWake(const cBoardWakeFX& wake, int lines, float taperStart, float taperStep, tRiderEffects& to)
{
    const auto edge = [&](int strip, int k) {
        const int i = (wake.mCurrentWakeLine + k) % wake.mWakeMaxNumLines;
        const tBoardWakeVertex& v = wake.mWakeVerts[strip][i];
        const tWakeLine& line = wake.mWakeLines[i];
        tRiderEffects::tEdge e;
        e.P = v.p;
        // As cBoardWakeFX::update moves them; the newest line is still at the board.
        if (line.mAge <= 0.0f) {
            e.Moved = wake.Velocity * TICK_DT;
        } else {
            const float grow = ((1.0f - ps2_min(line.mAge * 20.0f, 1.0f)) * line.mExtraInitalVelocityFactor + 1.0f) * TICK_DT;
            const t4Vector drift = line.mAngleCorrection * ps2_max(1.0f - line.mAge * (1.0f / 0.3f), 0.0f) * TICK_DT;
            e.Moved = strip > 0 ? line.mVel[strip] * grow + drift : drift;
        }
        e.U = v.u, e.V = v.v;
        e.Colour[0] = share(static_cast<float>(v.r) / 128.0f);
        e.Colour[1] = share(static_cast<float>(v.g) / 128.0f);
        e.Colour[2] = share(static_cast<float>(v.b) / 128.0f);
        e.Colour[3] = share(static_cast<float>(v.a) / 128.0f) * std::clamp(taperStart + taperStep * static_cast<float>(k), 0.0f, 1.0f);
        return e;
    };
    for (int strip = 0; strip + 1 < wake.mWakeLineSegs; strip++) {
        to.Ribbons.push_back({kWakeTexture, static_cast<int>(to.Edges.size()), lines * 2});
        for (int k = 0; k < lines; k++) {
            to.Edges.push_back(edge(strip, k));
            to.Edges.push_back(edge(strip + 1, k));
        }
    }
}

void drawBoardTrail(const cBoardTrailFX& trail, tRiderEffects& to)
{
    // renderBoardTrails: at most 48 slices, up to the newest.
    const int length = trail.BufLen, excess = std::max(length - 50, 0), segments = length - 2 - excess;
    if (segments < 2) {
        return;
    }
    const int start = (trail.BufHead - (length - 57) + excess) % kTrailNumSeg;
    // The last slices still go along with the board (blendFromBefore).
    constexpr int kLive = cBoardTrailFX::kLiveSlices;
    const int added = (trail.BufHead - trail.BeforeHead + kTrailNumSeg) % kTrailNumSeg;
    const bool goes = trail.BeforeHead >= 0 && trail.BeforeState != eBTSInAir && trail.State != eBTSInAir && added <= 1;
    static const int kWalls[5][2] = {{2, 0}, {0, 3}, {3, 4}, {4, 1}, {1, 5}};
    const float fade = 1.0f / static_cast<float>(cBoardTrail::NumFadeSegments());
    for (const auto& wall : kWalls) {
        tRiderEffects::tRibbon ribbon{kTrailTexture, static_cast<int>(to.Edges.size()), segments * 2};
        ribbon.OnGround = true;
        to.Ribbons.push_back(ribbon);
        for (int k = 0; k < segments; k++) {
            const int at = (start + k) % kTrailNumSeg, live = kLive - segments + k;
            for (const int column : wall) {
                const tBoardTrailVertex& v = trail.BufVerts[column][at];
                tRiderEffects::tEdge e;
                e.P = v.Position;
                e.Moved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
                if (goes && live >= 0) {
                    const t4Vector moved = v.Position - trail.Before[column][std::min(live + added, kLive - 1)].Position;
                    if (~moved < 2000.0f) { // cm: or it was put elsewhere
                        e.Moved = moved;
                    }
                }
                e.U = v.u, e.V = v.v;
                e.Colour[0] = static_cast<float>(v.R) / 128.0f;
                e.Colour[1] = static_cast<float>(v.G) / 128.0f;
                e.Colour[2] = static_cast<float>(v.B) / 128.0f;
                e.Colour[3] = share(static_cast<float>(v.A) / 128.0f) * share(static_cast<float>(k) * fade);
                to.Edges.push_back(e);
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
