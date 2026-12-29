// This file is ours, but for RenderParticleEmitter: copied from SSX Tricky's port (port/game/graphics_particles.cpp), changed
// only to write its particles down.
#include "render/graphicsman.h"
#include "math/eamath.h"
#include "render/particle.h"

namespace ssx::online::ssx1::ride {
void cGraphicsMan::DrawSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0, const t2Vector& uv1, const tARGB& colour)
{
    if (To && colour.A > 0.0f) {
        To->Puffs.push_back({ Texture, position, Moved, size.Vector.X, uv0, uv1, { colour.R, colour.G, colour.B, colour.A }, Blend,
                               size.Vector.X != 0.0f ? size.Vector.Y / size.Vector.X : 1.0f, Viewer });
    }
}

void cGraphicsMan::boarderrenderRenderStrip(int count, const tBxVertex* vertices, int)
{
    if (!To || count < 4) {
        return;
    }
    To->Ribbons.push_back({ Texture, static_cast<int>(To->Edges.size()), count, Blend, Repeats, Layer == DRAW_LAYER_TERRAIN, Viewer });
    To->Edges.insert(To->Edges.end(), vertices, vertices + count);
}

static float clamp_colour(float c, float most = 255.0f)
{
    return c > 0.0f ? c > most ? most : c : 0.0f;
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

void cGraphicsMan::RenderParticleEmitter(const tParticleEmitter& e)
{
    if (!To) {
        return;
    }
    const t2Vector corner0(e.UpperUV.x(), e.UpperUV.y()), corner1(e.LowerUV.x(), e.LowerUV.y());
    Seeds s(e);
    for (int k = 0; k < e.NumParticles; k++, s.step()) {
        const float t = e.EndTime - (float)k * e.TimeStep;
        if (t < 0.0f) break;
        const float life = e.Life0 + e.LifeR * s.life;
        const t4Vector start = e.Position + e.Xr0 * s.x0 + e.Xr1 * s.x1 + e.Xi * (float)k;
        const t4Vector velocity = e.V0 + e.Vr0 * s.v0 + e.Vr1 * s.v1 + e.Vr2 * s.v2;
        const t4Vector colour = e.C0 + e.Cr0 * s.c0 + e.Cr1 * s.c1 + e.Ct * t;
        const float size = e.Size0 + e.SizeR * s.size;
        const auto at = [&](float tb) {
            const float td = tb < 2.7f ? tb : 2.7f;
            const float drag = td * (td * 0.113f - 0.73f);
            return start + e.Force * tb + (e.Force - velocity) * drag;
        };
        const int blur = e.NumBlur > 0 ? e.NumBlur : 1;
        for (int b = 0; b < blur; b++) {
            const float tb = t - e.BlurStep * (float)b;
            if (tb < 0.0f) break;
            if (tb >= life) continue; // a particle's trail outlives it
            const float alpha = clamp_colour(colour.w() * (1.0f - (float)b * e.BlurAlpha));
            if (!(alpha > 0.0f)) continue;
            const t4Vector pos = at(tb);
            // How far it has come, and since when it is there.
            const t4Vector moved = pos - at(tb > TICK_DT ? tb - TICK_DT : 0.0f);
            To->Puffs.push_back({ Texture, pos, moved, size, corner0, corner1,
                                  { clamp_colour(colour.x()) / 128.0f, clamp_colour(colour.y()) / 128.0f, clamp_colour(colour.z()) / 128.0f, alpha / 128.0f }, Blend });
        }
    }
}

} // namespace ssx::online::ssx1::ride
