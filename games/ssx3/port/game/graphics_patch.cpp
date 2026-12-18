// The course surface, natively: a cached bezier patch grid as triangle strips.
//
// The course is made of bicubic patches (tPatchRecord). cPS2BezierMan sorts the visible ones into lists by level
// of detail, and tBezierCache evaluates each one once into an n x n grid (4, 6 or 8 points a side) of positions,
// texture coordinates and light map coordinates. On the PS2 a VIF packet then unpacked that grid to VU1, whose
// bezier programs (not in the decomp) built the strips, lit them with the light map and kicked them to the GS.
//
// Natively cPS2BezierMan::DrawPatchNative sets the patch's textures and clamp mode as QueuePatches did, and this
// draws the grid: n - 1 strips of 2n vertices, row i paired with row i + 1, the positions (world space) through the
// clip matrix, with the light map (texture 1, at the cache's light map coordinates) multiplied in; a patch without
// one gets a stand-in light from the grid's own normals. SSX3AR_NO_LIGHTMAPS turns the light maps off.
#include "common.h"
#include "render/ps2graphicsman.h"

#include <math.h>
#include <stdlib.h>

#include "graphics_man_internal.h"

using port::gfx::Vertex;

void portDrawPatchGrid(cPS2GraphicsMan* graphics, const t3Vector* pos, const t2Vector* uv, const t2Vector* lightUV,
                       int n)
{
    if (!pos || !uv || n < 2) {
        return;
    }
    // A normal per grid point from its neighbours (one-sided at the edges), for the stand-in light.
    float shade[64];
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            const t3Vector& a = pos[(i > 0 ? i - 1 : i) * n + j];
            const t3Vector& b = pos[(i < n - 1 ? i + 1 : i) * n + j];
            const t3Vector& c = pos[i * n + (j > 0 ? j - 1 : j)];
            const t3Vector& d = pos[i * n + (j < n - 1 ? j + 1 : j)];
            float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
            float vx = d.x - c.x, vy = d.y - c.y, vz = d.z - c.z;
            float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
            float len = sqrtf(nx * nx + ny * ny + nz * nz);
            if (len > 0.0f) {
                nx /= len;
                ny /= len;
                nz /= len;
            }
            // The winding of the grid isn't known; light the side facing up.
            if (nz < 0.0f) {
                nx = -nx;
                ny = -ny;
                nz = -nz;
            }
            shade[i * n + j] = port::gfx::stand_in_light(nx, ny, nz);
        }
    }
    port::gfx::draw_tag = 3;
    // With a light map (the draw state's texture 1, a "strm_lpg" page) the baked lighting replaces the stand-in:
    // the base texture as it is, then the light map applied as Ice-Saw 2 applies it (graphics_gl.cpp).
    bool lightmap = lightUV != nullptr && graphics->m_pCurrentDrawState->m_textureState.m_texid[1] >= 0 &&
                    !PORT_ENV_ONCE("SSX3AR_NO_LIGHTMAPS");
    port::gfx::lightmap_next = lightmap;
    for (int i = 0; i < n - 1; i++) {
        Vertex* v = port::gfx::queue_draw(graphics, port::gfx::kTriangleStrip, true, n * 2);
        const port::gfx::ClipMap cm = port::gfx::clip_map(graphics);
        for (int j = 0; j < n; j++) {
            for (int k = 0; k < 2; k++) {
                int index = (i + k) * n + j;
                Vertex& out = v[j * 2 + k];
                const t3Vector& p = pos[index];
                port::gfx::clip_apply(cm, t4Vector(p.x, p.y, p.z, 1.0f), out);
                out.s = uv[index].x;
                out.t = uv[index].y;
                out.r = out.g = out.b = lightmap ? 128.0f : shade[index];
                if (lightmap) {
                    out.s1 = lightUV[index].x;
                    out.t1 = lightUV[index].y;
                }
                out.a = 128.0f;
            }
        }
    }
    port::gfx::lightmap_next = false;
    port::gfx::draw_tag = 0;
}

// One projected texture (a rider's shadow) over a patch's grid, as cPS2BezierMan::DrawProjTexPasses drew it: the
// shadow texture over what is there, darkening by its alpha (the rider's silhouette; clear elsewhere). Natively the
// texture covers the ground square DrawCharShadowModel recorded (seen straight down), so the hit test and the
// coordinates come from that square rather than retail's matrices.
void portDrawPatchProjTex(cPS2GraphicsMan* graphics, const t3Vector* pos, int n, const tShdwRend& projTex,
                          const t3Vector& boxMin, const t3Vector& boxMax)
{
    port::gfx::ShadowSquare sq;
    if (!pos || n < 2 || projTex.mShdwTexID < 0 || PORT_ENV_ONCE("SSX3AR_NO_SHADOWS") ||
        !port::gfx::get_shadow_square(projTex.mShdwTexID, sq)) {
        return;
    }
    if (boxMax.x < sq.centreX - sq.half || boxMin.x > sq.centreX + sq.half || boxMax.y < sq.centreY - sq.half ||
        boxMin.y > sq.centreY + sq.half) {
        return;
    }
    port::gfx::draw_tag = 4;
    graphics->PushDrawState();
    sDrawState* st = graphics->m_pCurrentDrawState;
    st->m_textureState.m_texid[0] = projTex.mShdwTexID;
    st->m_textureState.m_texid[1] = -1;
    st->clampMode(3, 0);
    st->blendMode(6); // Cd - Cd * As
    st->depthMaskMode(1);
    st->alphaTestMode(0);
    float strength = 0.55f * (projTex.Value > 1.0f ? 1.0f : projTex.Value);
    for (int i = 0; i < n - 1; i++) {
        Vertex* v = port::gfx::queue_draw(graphics, port::gfx::kTriangleStrip, true, n * 2);
        const port::gfx::ClipMap cm = port::gfx::clip_map(graphics);
        for (int j = 0; j < n; j++) {
            for (int k = 0; k < 2; k++) {
                const t3Vector& p = pos[(i + k) * n + j];
                Vertex& out = v[j * 2 + k];
                port::gfx::clip_apply(cm, t4Vector(p.x, p.y, p.z, 1.0f), out);
                out.s = (p.x - sq.centreX) / sq.half * 0.5f + 0.5f;
                out.t = (p.y - sq.centreY) / sq.half * 0.5f + 0.5f;
                out.r = out.g = out.b = 128.0f;
                out.a = 128.0f * strength;
            }
        }
    }
    graphics->PopDrawState();
    port::gfx::draw_tag = 0;
}

