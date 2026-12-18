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
#include <string.h>

#include "graphics_man_internal.h"

using port::gfx::Vertex;

// A patch's identity for frame interpolation: its grid size and corner points (the course doesn't move).
static uint64_t patch_ident(const t3Vector* pos, int n, int pass)
{
    uint32_t a, b, c, d;
    memcpy(&a, &pos[0].x, 4);
    memcpy(&b, &pos[0].y, 4);
    memcpy(&c, &pos[n * n - 1].x, 4);
    memcpy(&d, &pos[n * n - 1].y, 4);
    return port::gfx::make_ident(((uint64_t)a << 32) | b, ((uint64_t)c << 32) | d, ((uint64_t)n << 8) | (uint64_t)pass);
}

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
    port::gfx::draw_ident = patch_ident(pos, n, 0);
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
    port::gfx::draw_ident = 0;
}

// A mixed patch's grid (n x n, the finest level) fitted to its neighbours: lod[e] is the grid size (4, 6 or 8) the
// neighbour across edge e draws, the edges being corners 0-1, 2-3, 0-2 and 1-3 (cTerrainPatchPass::addPatch). On an
// edge coarser than n the neighbour's points are the edge curve at k / (lod - 1) joined by straight lines, so this
// edge's points are moved onto those lines. A patch edge is a cubic in the evenly spaced grid parameter, so the
// neighbour's points come exactly from four of this edge's own. The grid side of each edge is found from the
// patch's corner points, whichever way the grid runs.
void portStitchPatchEdges(t3Vector* pos, int n, const unsigned char* lod, const t3Vector* corners)
{
    if (!pos || !lod || !corners || n < 4) {
        return;
    }
    // The grid corner nearest each patch corner: (row, column) as 0 or n - 1.
    const int gridCorner[4][2] = {{0, 0}, {0, n - 1}, {n - 1, 0}, {n - 1, n - 1}};
    int at[4][2];
    for (int c = 0; c < 4; c++) {
        float best = 0.0f;
        int which = 0;
        for (int g = 0; g < 4; g++) {
            const t3Vector& p = pos[gridCorner[g][0] * n + gridCorner[g][1]];
            float dx = p.x - corners[c].x, dy = p.y - corners[c].y, dz = p.z - corners[c].z;
            float d = dx * dx + dy * dy + dz * dz;
            if (g == 0 || d < best) {
                best = d;
                which = g;
            }
        }
        at[c][0] = gridCorner[which][0];
        at[c][1] = gridCorner[which][1];
    }
    static const int kEdges[4][2] = {{0, 1}, {2, 3}, {0, 2}, {1, 3}};
    for (int e = 0; e < 4; e++) {
        int coarse = lod[e];
        if (coarse < 2 || coarse >= n) {
            continue;
        }
        const int* a = at[kEdges[e][0]];
        const int* b = at[kEdges[e][1]];
        int dr = b[0] == a[0] ? 0 : (b[0] > a[0] ? 1 : -1);
        int dc = b[1] == a[1] ? 0 : (b[1] > a[1] ? 1 : -1);
        if ((dr == 0) == (dc == 0)) {
            continue; // the corners didn't land on one side of the grid
        }
        t3Vector* edge[8];
        for (int i = 0; i < n; i++) {
            edge[i] = &pos[(a[0] + dr * i) * n + (a[1] + dc * i)];
        }
        // The cubic through four of the edge's points (Lagrange), at parameter t in [0, 1].
        const float m = (float)(n - 1);
        const int pick[4] = {0, (n - 1) / 3, (2 * (n - 1) + 2) / 3, n - 1};
        float tk[4];
        t3Vector pk[4];
        for (int k = 0; k < 4; k++) {
            tk[k] = pick[k] / m;
            pk[k] = *edge[pick[k]];
        }
        auto curve = [&](float t) {
            t3Vector r(0.0f, 0.0f, 0.0f);
            for (int k = 0; k < 4; k++) {
                float w = 1.0f;
                for (int j = 0; j < 4; j++) {
                    if (j != k) w *= (t - tk[j]) / (tk[k] - tk[j]);
                }
                r.x += pk[k].x * w;
                r.y += pk[k].y * w;
                r.z += pk[k].z * w;
            }
            return r;
        };
        t3Vector q[8];
        for (int k = 0; k < coarse; k++) {
            q[k] = curve((float)k / (float)(coarse - 1));
        }
        // The end points stay as they are (shared exactly by every neighbour); the ones between move onto the
        // neighbour's straight segments.
        for (int i = 1; i < n - 1; i++) {
            float s = (float)i / m * (float)(coarse - 1);
            int k = (int)s;
            if (k >= coarse - 1) k = coarse - 2;
            float f = s - (float)k;
            edge[i]->x = q[k].x + (q[k + 1].x - q[k].x) * f;
            edge[i]->y = q[k].y + (q[k + 1].y - q[k].y) * f;
            edge[i]->z = q[k].z + (q[k + 1].z - q[k].z) * f;
        }
    }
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
    port::gfx::draw_ident = patch_ident(pos, n, 1);
    port::gfx::overlay_next = true;
    graphics->PushDrawState();
    sDrawState* st = graphics->m_pCurrentDrawState;
    st->m_textureState.m_texid[0] = projTex.mShdwTexID;
    st->m_textureState.m_texid[1] = -1;
    st->clampMode(3, 0);
    st->blendMode(6); // Cd - Cd * As
    st->depthMaskMode(1);
    // Over the patch's own grid, at exactly its depth: the patch state's test is "nearer" (mode 0), which a
    // second pass at the same depth fails, so the pass tests "as near or nearer" (mode 1).
    st->depthTestMode(1);
    st->alphaTestMode(0);
    // How dark the shadow is: retail's VU program for this pass isn't in the decomp; a quarter darker matches the PS2
    // (compared by eye with a capture of the start gate on Snow Jam).
    float strength = 0.25f * (projTex.Value > 1.0f ? 1.0f : projTex.Value);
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
    port::gfx::overlay_next = false;
    port::gfx::draw_tag = 0;
    port::gfx::draw_ident = 0;
}


// A patch's reflection pass, as cPS2BezierMan::DrawSpecularPass queued it: a second pass over the grid with the
// reflection texture alone, blended by the patch's mode (2: added, Cs + Cd; 17: added by the frame's alpha,
// Cs * Ad + Cd). Its texture coordinates are the grid's normals (w 1) through the specular matrix, gPatchBaseMatrix
// after a turn that follows the camera's position, so the base matrix maps each normal to 0.5 + 0.5 x and
// 0.5 - 0.5 y. Retail's VU program for the pass isn't in the decomp; the colour is the texture as it is (128).
void portDrawPatchSpecular(cPS2GraphicsMan* graphics, const t3Vector* pos, const t3Vector* normals, int n,
                           const t4Matrix& specular, int texture, int blend)
{
    if (!pos || !normals || n < 2 || texture < 0 || PORT_ENV_ONCE("SSX3AR_NO_REFLECTIONS")) {
        return;
    }
    port::gfx::draw_tag = 3;
    port::gfx::draw_ident = patch_ident(pos, n, 2);
    port::gfx::overlay_next = true;
    graphics->PushDrawState();
    sDrawState* st = graphics->m_pCurrentDrawState;
    st->m_textureState.m_texid[0] = texture;
    st->m_textureState.m_texid[1] = -1;
    st->clampMode(3, 0);
    st->blendMode(blend);
    st->depthMaskMode(1);
    // Over the patch at exactly its depth (as portDrawPatchProjTex).
    st->depthTestMode(1);
    st->alphaTestMode(0);
    for (int i = 0; i < n - 1; i++) {
        Vertex* v = port::gfx::queue_draw(graphics, port::gfx::kTriangleStrip, true, n * 2);
        const port::gfx::ClipMap cm = port::gfx::clip_map(graphics);
        for (int j = 0; j < n; j++) {
            for (int k = 0; k < 2; k++) {
                int index = (i + k) * n + j;
                const t3Vector& p = pos[index];
                const t3Vector& nr = normals[index];
                Vertex& out = v[j * 2 + k];
                port::gfx::clip_apply(cm, t4Vector(p.x, p.y, p.z, 1.0f), out);
                // The grid's winding (and so its normals' side) varies from patch to patch; reflect off the side
                // facing up so neighbouring patches agree.
                float flip = nr.z >= 0.0f ? 1.0f : -1.0f;
                t4Vector st4 = specular * t4Vector(nr.x * flip, nr.y * flip, nr.z * flip, 1.0f);
                out.s = st4.x;
                out.t = st4.y;
                out.r = out.g = out.b = 128.0f;
                out.a = 128.0f;
            }
        }
    }
    graphics->PopDrawState();
    port::gfx::overlay_next = false;
    port::gfx::draw_tag = 0;
    port::gfx::draw_ident = 0;
}
