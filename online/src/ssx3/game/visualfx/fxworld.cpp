#include "visualfx/fxworld.h"

#include "ai/riderhandler.h"
#include "eamath.h"
#include "render/particle.h"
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

void drawParticles(const cDynamicColourEmitter& emitter, tRiderEffects& to)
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
            const tByteColour &a = emitter.m_colours[index], &b = emitter.m_colours[older];
            const auto tint = [f](unsigned char x, unsigned char y) { return (static_cast<float>(x) + static_cast<float>(y - x) * f) / 255.0f; };
            const t4Vector spread = e.Cr0 * s.C0 + e.Cr1 * s.C1 + e.Ct * t;
            tRiderEffects::tPuff puff;
            puff.Texture = texture;
            puff.P = at(t);
            puff.Moved = puff.P - at(t - TICK_DT * e.Damp);
            puff.Size = std::abs(e.Size0 + e.SizeR * s.Size + e.SizeFinalDelta * (t / life));
            puff.Colour[0] = share((e.C0.x * tint(a.r, b.r) + spread.x) / 128.0f);
            puff.Colour[1] = share((e.C0.y * tint(a.g, b.g) + spread.y) / 128.0f);
            puff.Colour[2] = share((e.C0.z * tint(a.b, b.b) + spread.z) / 128.0f);
            puff.Colour[3] = share((e.C0.w * tint(a.a, b.a) + spread.w) / 128.0f);
            if (puff.Colour[3] > 0.0f) {
                to.Puffs.push_back(puff);
            }
        }
    }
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

} // namespace ssx::online::ssx3::game
