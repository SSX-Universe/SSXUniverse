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

#include "../core/sys_alloc.h"
#include "graphics_man_internal.h"

using port::gfx::Vertex;

// Queues an n x n grid's n - 1 strips of 2n vertices as one draw.
static Vertex* queue_grid(cPS2GraphicsMan* graphics, int n)
{
    int lengths[8];
    const int strips = n - 1 < 8 ? n - 1 : 8;
    for (int i = 0; i < strips; i++) lengths[i] = n * 2;
    return port::gfx::queue_strips(graphics, true, (n - 1) * n * 2, lengths, strips);
}

void portDrawPatchGrid(cPS2GraphicsMan* graphics, const t3Vector* pos, const t2Vector* uv, const t2Vector* lightUV,
                       int n)
{
    if (!pos || !uv || n < 2) {
        return;
    }
    // With a light map (the draw state's texture 1, a "strm_lpg" page) the baked lighting replaces the stand-in:
    // the base texture as it is, then the light map applied as Ice-Saw 2 applies it (graphics_gl.cpp).
    bool lightmap = lightUV != nullptr && graphics->m_pCurrentDrawState->m_textureState.m_texid[1] >= 0 &&
                    !PORT_ENV_ONCE("SSX3AR_NO_LIGHTMAPS");
    // A normal per grid point from its neighbours (one-sided at the edges), for the stand-in light.
    float shade[64];
    for (int i = 0; i < n && !lightmap; i++) {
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
    port::gfx::lightmap_next = lightmap;
    Vertex* v = queue_grid(graphics, n);
    const port::gfx::ClipMap cm = port::gfx::clip_map(graphics);
    const port::gfx::Rows clip = port::gfx::load_rows(cm.m);
    for (int i = 0; i < n - 1; i++, v += n * 2) {
        for (int j = 0; j < n; j++) {
            for (int k = 0; k < 2; k++) {
                int index = (i + k) * n + j;
                Vertex& out = v[j * 2 + k];
                const t3Vector& p = pos[index];
                _mm_storeu_ps(&out.x, port::gfx::transform(clip, p.x, p.y, p.z));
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

// A course far into the distance has thousands of patches in view, so a grid that nobody's shadow lies on is drawn
// from a mesh that stays on the graphics card (as SSX Tricky's port has its snow): one for each entry of the patch cache,
// made when the entry is filled, or when the patch meets its neighbours in another way than before.
namespace {

struct PatchMesh {
    port::gfx::HostMesh mesh;
    unsigned made = 0; // PatchEntry::filled, when the mesh was made
    unsigned key = 0;  // what else it was made for
};
struct PatchEntry {
    unsigned filled = 0; // how often the entry has been filled (portPatchCached)
    PatchMesh views[2];  // each half of a split screen may have other neighbours in view beside it
};
port::sys_vector<PatchEntry> g_patches[3];

PatchMesh& patch_mesh(int level, int index)
{
    return g_patches[level][index].views[cGraphicsMan::TheGraphicsMan->mViewIndex & 1];
}

// The rows all patches of a view share, and the picture they are for.
struct PatchRows {
    unsigned frame = ~0u;
    t4Matrix net, specular;
    float screen[8];
    int target[3];
    uint32_t bones = SSX_GFX_NO_ROWS, sphere = SSX_GFX_NO_ROWS;
} g_rows;

uint32_t patch_bones(cPS2GraphicsMan* gm)
{
    const float screen[8] = {gm->ScreenScale.x, gm->ScreenScale.y, gm->ScreenScale.z, gm->ScreenScale.w,
                             gm->ScreenOffset.x, gm->ScreenOffset.y, gm->ScreenOffset.z, gm->ScreenOffset.w};
    int target[3] = {port::gfx::current_target()};
    port::gfx::target_size(&target[1], &target[2]);
    PatchRows& r = g_rows;
    if (r.frame != port::gfx::frame_count() || memcmp(&r.net, &gm->CurrentNetMatrix, sizeof(r.net)) != 0 ||
        memcmp(r.screen, screen, sizeof(screen)) != 0 || memcmp(r.target, target, sizeof(target)) != 0) {
        r.frame = port::gfx::frame_count();
        r.net = gm->CurrentNetMatrix;
        memcpy(r.screen, screen, sizeof(screen));
        memcpy(r.target, target, sizeof(target));
        r.sphere = SSX_GFX_NO_ROWS;
        port::gfx::bone_rows(port::gfx::add_rows(port::gfx::kBoneRows, &r.bones), port::gfx::clip_map(gm).m, t4Matrix::Identity.Matrix.M);
    }
    return r.bones;
}

} // namespace

// The entry of the patch cache at level was filled anew (tBezierCache::CachePatch).
void portPatchCached(int level, int index)
{
    if (level < 0 || level > 2 || index < 0) return;
    if (index >= (int)g_patches[level].size()) g_patches[level].resize(index + 1);
    g_patches[level][index].filled++;
}

// The patch cache goes, and its meshes with it.
void portPatchesGone()
{
    for (auto& entries : g_patches) port::sys_vector<PatchEntry>().swap(entries);
}

// Whether the current patch, with this box, is drawn from its mesh: it has a light map, and no rider's shadow lies on it
// (as portDrawPatchProjTex finds out), which has to go over the very same points.
bool portPatchFromMesh(cPS2GraphicsMan* graphics, const t3Vector& boxMin, const t3Vector& boxMax)
{
    if (graphics->m_pCurrentDrawState->m_textureState.m_texid[1] < 0 || PORT_ENV_ONCE("SSX3AR_NO_LIGHTMAPS")) return false;
    for (int i = 0; i < graphics->mNumShdw; i++) {
        port::gfx::ShadowSquare sq;
        const int texture = graphics->mShdwRend[i].mShdwTexID;
        if (texture < 0 || !port::gfx::get_shadow_square(texture, sq)) continue;
        if (boxMax.x >= sq.centreX - sq.half && boxMin.x <= sq.centreX + sq.half && boxMax.y >= sq.centreY - sq.half &&
            boxMin.y <= sq.centreY + sq.half) {
            return false;
        }
    }
    return true;
}

// Whether the entry's mesh is still good for a patch drawn with these edges (portStitchPatchEdges's lod, or null) and
// normals; it is made anew with portMakePatchMesh when it isn't.
static unsigned patch_key(const unsigned char* lod, bool normals)
{
    return (lod ? 1u | lod[0] << 1 | lod[1] << 5 | lod[2] << 9 | lod[3] << 13 : 0u) | (normals ? 1u << 20 : 0u);
}

bool portPatchMeshReady(int level, int index, const unsigned char* lod, bool normals)
{
    if (index >= (int)g_patches[level].size()) return false;
    const PatchMesh& p = patch_mesh(level, index);
    return p.mesh.there() && p.made == g_patches[level][index].filled && p.key == patch_key(lod, normals);
}

void portMakePatchMesh(int level, int index, const unsigned char* lod, const t3Vector* pos, const t2Vector* uv,
                       const t2Vector* lightUV, const t3Vector* normals, int n)
{
    if (index >= (int)g_patches[level].size()) g_patches[level].resize(index + 1);
    PatchMesh& p = patch_mesh(level, index);
    SsxGfxMeshVertex vertices[64] = {};
    uint32_t indices[7 * 7 * 6];
    for (int i = 0; i < n * n; i++) {
        SsxGfxMeshVertex& v = vertices[i];
        v.x = pos[i].x;
        v.y = pos[i].y;
        v.z = pos[i].z;
        if (normals) {
            v.nx = normals[i].x;
            v.ny = normals[i].y;
            v.nz = normals[i].z;
        }
        v.index = (float)i;
        v.u = uv[i].x;
        v.v = uv[i].y;
        v.u1 = lightUV[i].x;
        v.v1 = lightUV[i].y;
    }
    // portDrawPatchGrid's strips: row i paired with row i + 1.
    uint32_t* out = indices;
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - 1; j++) {
            const uint32_t a = i * n + j, b = a + n;
            for (uint32_t k : {a, b, a + 1, b, a + 1, b + 1}) *out++ = k;
        }
    }
    p.mesh.make(vertices, n * n, indices, (int)(out - indices));
    p.made = g_patches[level][index].filled;
    p.key = patch_key(lod, normals != nullptr);
}

// portDrawPatchGrid from the entry's mesh; only for patches with a light map.
void portDrawPatchMesh(cPS2GraphicsMan* graphics, int level, int index)
{
    SsxGfxSkin skin = {};
    skin.mesh = patch_mesh(level, index).mesh.id;
    skin.bones = patch_bones(graphics);
    skin.bone_count = 1;
    skin.light = skin.sphere = skin.morphs = SSX_GFX_NO_ROWS;
    for (float& c : skin.colour) c = 128.0f / 255.0f;
    port::gfx::draw_tag = 3;
    port::gfx::lightmap_next = true;
    port::gfx::queue_skin(graphics, true, skin);
    port::gfx::lightmap_next = false;
    port::gfx::draw_tag = 0;
}

// portDrawPatchSpecular from the entry's mesh, which has to have been made with normals.
static void specular_mesh(cPS2GraphicsMan* graphics, int mesh, const t4Matrix& specular)
{
    SsxGfxSkin skin = {};
    skin.mesh = mesh;
    skin.bones = patch_bones(graphics);
    skin.bone_count = 1;
    skin.light = skin.morphs = SSX_GFX_NO_ROWS;
    PatchRows& r = g_rows;
    if (r.sphere == SSX_GFX_NO_ROWS || memcmp(&r.specular, &specular, sizeof(specular)) != 0) {
        r.specular = specular;
        float* rows = port::gfx::add_rows(2, &r.sphere);
        for (int k = 0; k < 4; k++) {
            rows[k] = specular.Matrix.M[k][0];
            rows[4 + k] = specular.Matrix.M[k][1];
        }
    }
    skin.sphere = r.sphere;
    for (float& c : skin.colour) c = 128.0f / 255.0f;
    port::gfx::queue_skin(graphics, true, skin);
}

int portPatchMeshId(int level, int index) { return patch_mesh(level, index).mesh.id; }

// A mixed patch's grid (n x n, the finest level) fitted to its neighbours: lod[e] is the grid size (4, 6 or 8) the
// neighbour across edge e draws, the edges being corners 0-1, 2-3, 0-2 and 1-3 (cTerrainPatchPass::addPatch). Retail
// gave the VU1 program the patch's control points with those sizes (QueueMixedPatch), to work the edge out where the
// neighbour has its points. So on an edge coarser than n each of this edge's points moves onto the neighbour's point
// nearest to it, with its texture and light map coordinates; every one of the neighbour's is used, so the two edges
// are the same line. (Sliding them onto the neighbour's segments instead cut across its bends and left gaps.)
// A patch edge is a cubic in the evenly spaced grid parameter, so the neighbour's points come exactly from four of
// this edge's own. Coordinates run evenly along an edge.
void portStitchPatchEdges(t3Vector* pos, t2Vector* uv, t2Vector* lightUV, int n, const unsigned char* lod)
{
    if (!pos || !uv || !lightUV || !lod || n < 4 || n > 8) {
        return;
    }
    // The corners in grid order: the rows run from corners 0-1 to 2-3 on every patch.
    const int gridCorner[4] = {0, n - 1, (n - 1) * n, n * n - 1};
    static const int kEdges[4][2] = {{0, 1}, {2, 3}, {0, 2}, {1, 3}};
    for (int e = 0; e < 4; e++) {
        const int coarse = lod[e];
        if (coarse < 2 || coarse >= n) {
            continue;
        }
        const int start = gridCorner[kEdges[e][0]];
        const int step = (gridCorner[kEdges[e][1]] - start) / (n - 1);
        // The cubic through four of the edge's points (Lagrange), at parameter t in [0, 1].
        const float m = (float)(n - 1);
        const int pick[4] = {0, (n - 1) / 3, (2 * (n - 1) + 2) / 3, n - 1};
        float tk[4];
        t3Vector pk[4];
        for (int k = 0; k < 4; k++) {
            tk[k] = pick[k] / m;
            pk[k] = pos[start + step * pick[k]];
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
        const t2Vector uv0 = uv[start], uv1 = uv[start + step * (n - 1)];
        const t2Vector light0 = lightUV[start], light1 = lightUV[start + step * (n - 1)];
        // The end points stay as they are (shared exactly by every neighbour).
        for (int i = 1; i < n - 1; i++) {
            const int at = start + step * i;
            const int k = (2 * i * (coarse - 1) + (n - 1)) / (2 * (n - 1)); // the nearest of the neighbour's points
            const float t = (float)k / (float)(coarse - 1);
            pos[at] = k == 0 ? pk[0] : k == coarse - 1 ? pk[3] : curve(t);
            uv[at].x = uv0.x + (uv1.x - uv0.x) * t;
            uv[at].y = uv0.y + (uv1.y - uv0.y) * t;
            lightUV[at].x = light0.x + (light1.x - light0.x) * t;
            lightUV[at].y = light0.y + (light1.y - light0.y) * t;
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
    port::gfx::overlay_next = true;
    port::gfx::keep_alpha_next = true;
    graphics->PushDrawState();
    sDrawState* st = graphics->m_pCurrentDrawState;
    st->m_textureState.m_texid[0] = projTex.mShdwTexID;
    st->m_textureState.m_texid[1] = -1;
    st->clampMode(3, 0);
    st->blendMode(9); // Cd - Cs * As
    st->depthMaskMode(1);
    // Over the patch's own grid, at exactly its depth: the patch state's test is "nearer" (mode 0), which a
    // second pass at the same depth fails, so the pass tests "as near or nearer" (mode 1).
    st->depthTestMode(1);
    st->alphaTestMode(0);
    // Retail drew this pass in the light map's context: (Cd - Cs) * As, with As 1 all over (a 16-bit texture through
    // TEXA) and nothing (0) outside the silhouette. So the silhouette's shade (0.3, cRider::RenderShadow) is taken off
    // the snow: the same amount whether it is bright or already in the shade. Natively the alpha is 0 outside the
    // silhouette, so it is doubled to reach 1 early along its filtered edge.
    Vertex* v = queue_grid(graphics, n);
    const port::gfx::ClipMap cm = port::gfx::clip_map(graphics);
    const port::gfx::Rows clip = port::gfx::load_rows(cm.m);
    for (int i = 0; i < n - 1; i++, v += n * 2) {
        for (int j = 0; j < n; j++) {
            for (int k = 0; k < 2; k++) {
                const t3Vector& p = pos[(i + k) * n + j];
                Vertex& out = v[j * 2 + k];
                _mm_storeu_ps(&out.x, port::gfx::transform(clip, p.x, p.y, p.z));
                out.s = (p.x - sq.centreX) / sq.half * 0.5f + 0.5f;
                out.t = (p.y - sq.centreY) / sq.half * 0.5f + 0.5f;
                out.r = out.g = out.b = 128.0f;
                out.a = 255.0f;
            }
        }
    }
    graphics->PopDrawState();
    port::gfx::overlay_next = false;
    port::gfx::keep_alpha_next = false;
    port::gfx::draw_tag = 0;
}


// A patch's reflection pass, as cPS2BezierMan::DrawSpecularPass queued it: a second pass over the grid with the
// reflection texture alone, blended by the patch's mode (2: added, Cs + Cd; 17: added by the frame's alpha,
// Cs * Ad + Cd). Its texture coordinates are the grid's normals (w 1) through the specular matrix, gPatchBaseMatrix
// after a turn that follows the camera's position, so the base matrix maps each normal to 0.5 + 0.5 x and
// 0.5 - 0.5 y. Retail's VU1 program for the pass (draw type 1's image at 0x42E590, entries 0x948 and 0x980) turned the
// normals as they were, whichever side they were on, and drew with a colour of 128: the texture as it is.
void portDrawPatchSpecular(cPS2GraphicsMan* graphics, const t3Vector* pos, const t3Vector* normals, int n,
                           const t4Matrix& specular, int texture, int blend, int mesh)
{
    if (!pos || !normals || n < 2 || texture < 0 || PORT_ENV_ONCE("SSX3AR_NO_REFLECTIONS")) {
        return;
    }
    port::gfx::draw_tag = 3;
    port::gfx::overlay_next = true;
    port::gfx::keep_alpha_next = true;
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
    if (mesh >= 0) specular_mesh(graphics, mesh, specular);
    Vertex* v = mesh >= 0 ? nullptr : queue_grid(graphics, n);
    const port::gfx::ClipMap cm = port::gfx::clip_map(graphics);
    const port::gfx::Rows clip = port::gfx::load_rows(cm.m);
    for (int i = 0; i < n - 1 && mesh < 0; i++, v += n * 2) {
        for (int j = 0; j < n; j++) {
            for (int k = 0; k < 2; k++) {
                int index = (i + k) * n + j;
                const t3Vector& p = pos[index];
                const t3Vector& nr = normals[index];
                Vertex& out = v[j * 2 + k];
                _mm_storeu_ps(&out.x, port::gfx::transform(clip, p.x, p.y, p.z));
                t4Vector st4 = specular * t4Vector(nr.x, nr.y, nr.z, 1.0f);
                out.s = st4.x;
                out.t = st4.y;
                out.r = out.g = out.b = 128.0f;
                out.a = 128.0f;
            }
        }
    }
    graphics->PopDrawState();
    port::gfx::overlay_next = false;
    port::gfx::keep_alpha_next = false;
    port::gfx::draw_tag = 0;
}
