// The course's surface, natively: cPS2BezierMan::DrawPatches.
//
// The course is made of bicubic patches. On the PS2 DrawPatches sent each visible patch's record to VU1 (a DMA
// reference to its first 0x15 quadwords) and a patch program evaluated it into a grid of 4, 6 or 8 points a side, as
// its level of detail chose, lit it with its light map and kicked the strips to the GS. The record (as SSX-Library's
// Tricky level reader has it, third_party/SSX-Library: FileHandlers/LevelFiles/Tricky/BDHandler.cs and
// Internal/Utilities/BezierUtil.cs, TrickyLightmapConverter.cs):
//
//   0x00  its part of the light map page: x, y, width, height (0..1)
//   0x10  four texture coordinates, a quadword each (u, v): at (0, 0), (0, 1), (1, 0) and (1, 1) in (u, v)
//   0x50  sixteen points, a quadword each: the surface in power form, last first (the record's point 15 - (r * 4 + c)
//         is the coefficient of v^r u^c; BezierUtil's "processed" points, which it turns back into control points)
//
// Natively each patch is evaluated the same way here, its texture coordinates spread bilinearly from the corners and the
// light map's across its part of the page. That is done once for a patch and its levels of detail: the grid is a mesh that
// stays with the host, and the graphics card moves its points through the net matrix and the screen's map, as models'
// (graphics_model.cpp). Only a patch partly at the camera or past the far end is drawn as strips from here (box_seen),
// for what the GS did there. The light map works as on the PS2 (TrickyLightmapConverter.cs): the texture less the light map's colour, times its alpha.
#include "graphics_patch.h"

#include <string.h>

#include <unordered_map>

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "intersect/patchrecord.h"
#include "main/courseresolve_common.h"
#include "object/objunknown346488.h"
#include "render/lightrecord.h"
#include "render/ps2drawstate.h"

#include "graphics_mesh.h"
#include "graphics_record.h"

namespace port {
namespace gfx {

namespace {

// What snow turned away from the sun keeps of its light, with a bump map: bluer. From the constant in the snow's shader in the
// Xbox version (EA-004), which mixes the light the same way.
constexpr float kShade[3] = {0x99 / 255.0f, 0x99 / 255.0f, 0xB2 / 255.0f};

// A mixed patch's grid (n x n, its finest level) fitted to its neighbours, as SSX 3's port does it
// (portStitchPatchEdges): lod[e] is the grid size the patches across edge e draw, the edges being corners 0-1, 2-3, 0-2
// and 1-3 (each edge's level comes from its own two corners' distances in cGameRender, so both patches on it choose the
// same). Retail gave the VU1 program those sizes (writeLods) to work the edge out where the neighbour has its points.
// So on an edge coarser than n each point moves onto the neighbour's point nearest to it, with its coordinates; every
// one of the neighbour's is used, so the two edges are the same line. A patch edge is a cubic in the evenly spaced grid
// parameter, so the neighbour's points come from four of this edge's own.
void stitch_edges(const tPatchRecord* patch, const unsigned char* lod, int n, float (*pos)[3], float (*tex)[2],
                  float (*light)[2])
{
    if (n < 4) return;
    // Which grid corner each of the record's corners is: the nearest.
    const int gridCorner[4] = {0, n - 1, (n - 1) * n, n * n - 1};
    int at[4];
    for (int c = 0; c < 4; c++) {
        float best = 1e30f;
        at[c] = gridCorner[c];
        for (int g = 0; g < 4; g++) {
            float d = 0.0f;
            for (int a = 0; a < 3; a++) {
                const float e = pos[gridCorner[g]][a] - patch->Corners[c][a];
                d += e * e;
            }
            if (d < best) {
                best = d;
                at[c] = gridCorner[g];
            }
        }
    }
    static const int kEdges[4][2] = {{0, 1}, {2, 3}, {0, 2}, {1, 3}};
    for (int e = 0; e < 4; e++) {
        const int coarse = lod[e];
        if (coarse < 2 || coarse >= n) continue;
        const int start = at[kEdges[e][0]], end = at[kEdges[e][1]];
        if (start == end || (end - start) % (n - 1) != 0) continue;
        const int step = (end - start) / (n - 1);
        if (step != 1 && step != -1 && step != n && step != -n) continue;
        const float m = (float)(n - 1);
        const int pick[4] = {0, (n - 1) / 3, (2 * (n - 1) + 2) / 3, n - 1};
        float tk[4], pk[4][3];
        for (int k = 0; k < 4; k++) {
            tk[k] = pick[k] / m;
            for (int a = 0; a < 3; a++) pk[k][a] = pos[start + step * pick[k]][a];
        }
        float t0[2], t1[2], l0[2], l1[2];
        for (int a = 0; a < 2; a++) {
            t0[a] = tex[start][a];
            t1[a] = tex[end][a];
            l0[a] = light[start][a];
            l1[a] = light[end][a];
        }
        // The end points stay as they are (shared exactly by every neighbour).
        for (int i = 1; i < n - 1; i++) {
            const int idx = start + step * i;
            const int k = (2 * i * (coarse - 1) + (n - 1)) / (2 * (n - 1)); // the nearest of the neighbour's points
            const float t = (float)k / (float)(coarse - 1);
            if (k == 0 || k == coarse - 1) {
                for (int a = 0; a < 3; a++) pos[idx][a] = pk[k == 0 ? 0 : 3][a];
            } else {
                for (int a = 0; a < 3; a++) { // the cubic through the four (Lagrange)
                    float r = 0.0f;
                    for (int q = 0; q < 4; q++) {
                        float w = 1.0f;
                        for (int j = 0; j < 4; j++) {
                            if (j != q) w *= (t - tk[j]) / (tk[q] - tk[j]);
                        }
                        r += pk[q][a] * w;
                    }
                    pos[idx][a] = r;
                }
            }
            for (int a = 0; a < 2; a++) {
                tex[idx][a] = t0[a] + (t1[a] - t0[a]) * t;
                light[idx][a] = l0[a] + (l1[a] - l0[a]) * t;
            }
        }
    }
}

// The patch's grid of n x n points in the world, with its texture and light map coordinates; the light map's page is
// pageW x pageH texels, or 0 for none.
void make_grid(const void* record, int n, const unsigned char* lod, int pageW, int pageH, float (*pos)[3], float (*tex)[2],
               float (*light)[2])
{
    float rec[0x15][4];
    memcpy(rec, record, sizeof(rec));
    const float* map = rec[0];
    const float* uv[4] = {rec[1], rec[2], rec[3], rec[4]}; // (0,0), (0,1), (1,0), (1,1) in (u, v)
    const float (*point)[4] = &rec[5];
    // The light map's height: the record's fourth word, or its width where that is left at 0 (the PS2's clamp used the
    // width for both).
    float mapW = map[2], mapH = map[3] > 0.0f ? map[3] : map[2];
    float mapX = map[0], mapY = map[1];
    // The patch reads only its own part of the light map page: writePatch clamped the GS's sampling to those texels
    // (REGION_CLAMP, [u, u + size - 1]). Here the coordinates stay half a texel inside it, so the filter never takes in
    // a neighbour's part, as the clamp kept it from doing.
    if (pageW > 0 && pageH > 0) {
        const float insetU = 0.5f / (float)pageW, insetV = 0.5f / (float)pageH;
        if (mapW > 2.0f * insetU) {
            mapX += insetU;
            mapW -= 2.0f * insetU;
        }
        if (mapH > 2.0f * insetV) {
            mapY += insetV;
            mapH -= 2.0f * insetV;
        }
    }

    for (int i = 0; i < n; i++) {
        const float v = (float)i / (float)(n - 1);
        const float vp[4] = {1.0f, v, v * v, v * v * v};
        for (int j = 0; j < n; j++) {
            const float u = (float)j / (float)(n - 1);
            const float up[4] = {1.0f, u, u * u, u * u * u};
            float* p = pos[i * n + j];
            p[0] = p[1] = p[2] = 0.0f;
            for (int r = 0; r < 4; r++) {
                for (int c = 0; c < 4; c++) {
                    const float k = vp[r] * up[c];
                    for (int a = 0; a < 3; a++) p[a] += point[15 - (r * 4 + c)][a] * k;
                }
            }
            for (int a = 0; a < 2; a++) {
                const float bottom = uv[0][a] + (uv[2][a] - uv[0][a]) * u; // v = 0
                const float top = uv[1][a] + (uv[3][a] - uv[1][a]) * u;    // v = 1
                tex[i * n + j][a] = bottom + (top - bottom) * v;
            }
            light[i * n + j][0] = mapX + mapW * u;
            light[i * n + j][1] = mapY + mapH * v;
        }
    }
    stitch_edges(static_cast<const tPatchRecord*>(record), lod, n, pos, tex, light);
}

// A patch's grid as the host has it, for one light map page's size and one set of levels of detail.
struct PatchKey {
    const void* record;
    uint32_t detail; // n and the coarser edges' sizes
    uint32_t page;
    bool operator==(const PatchKey& o) const { return record == o.record && detail == o.detail && page == o.page; }
};
struct PatchHash {
    size_t operator()(const PatchKey& k) const
    {
        const uint64_t a = (uint64_t)(uintptr_t)k.record * 0x9E3779B97F4A7C15ull;
        const uint64_t b = (((uint64_t)k.detail << 32) | k.page) * 0xC2B2AE3D27D4EB4Full;
        return (size_t)(a ^ (b >> 7) ^ (a >> 32));
    }
};
struct PatchMesh {
    HostMesh mesh;
    unsigned char from[0x150]; // the record's part the grid is made of, to see that it is still the same
    float low[3], high[3];
    unsigned lastFrame = 0;
};

// Lets go of patches that haven't been drawn for minutes, a course left behind; the ones of the course ridden stay, as
// making them again costs more than their memory.
void sweep_patches(std::unordered_map<PatchKey, PatchMesh, PatchHash>& meshes)
{
    static unsigned swept = 0;
    const unsigned frame = frame_count();
    if (frame - swept < 600) return;
    swept = frame;
    for (auto it = meshes.begin(); it != meshes.end();) {
        it = frame - it->second.lastFrame > 20000 ? meshes.erase(it) : std::next(it);
    }
}

PatchMesh& patch_mesh(const void* record, int n, const unsigned char* lod, int pageW, int pageH)
{
    // Never taken down: at the end its meshes would be handed to a recorder that may be gone already.
    static auto& meshes = *new std::unordered_map<PatchKey, PatchMesh, PatchHash>(4096);
    sweep_patches(meshes);
    PatchKey key = {record, (uint32_t)n, (uint32_t)pageW << 16 | (uint32_t)pageH};
    for (int e = 0; e < 4; e++) key.detail = key.detail << 4 | (lod[e] >= 2 && lod[e] < n ? lod[e] : 0u);
    PatchMesh& m = meshes[key];
    m.lastFrame = frame_count();
    if (m.mesh.id >= 0 && memcmp(m.from, record, sizeof(m.from)) == 0) return m;
    m.mesh = HostMesh();
    memcpy(m.from, record, sizeof(m.from));
    float pos[8 * 8][3], tex[8 * 8][2], light[8 * 8][2];
    make_grid(record, n, lod, pageW, pageH, pos, tex, light);
    SsxGfxMeshVertex vertices[8 * 8];
    for (int k = 0; k < n * n; k++) {
        const float* p = pos[k];
        // It isn't lit by its normal, so its place goes there, for a texture projected onto it (draw_patch_projected).
        vertices[k] = {p[0], p[1], p[2], 0.0f, p[0], p[1], p[2], (float)k, tex[k][0], tex[k][1], light[k][0], light[k][1]};
        for (int a = 0; a < 3; a++) {
            m.low[a] = k && m.low[a] < p[a] ? m.low[a] : p[a];
            m.high[a] = k && m.high[a] > p[a] ? m.high[a] : p[a];
        }
    }
    // The strips' triangles, as below.
    uint32_t indices[7 * 7 * 6];
    int count = 0;
    for (int i = 0; i + 1 < n; i++) {
        for (int j = 0; j + 1 < n; j++) {
            const uint32_t a = (uint32_t)(i * n + j), b = a + n, c = a + 1, d = b + 1;
            const uint32_t two[6] = {a, b, c, c, b, d};
            memcpy(indices + count, two, sizeof(two));
            count += 6;
        }
    }
    m.mesh.id = add_mesh(vertices, n * n, indices, count);
    return m;
}

// Where the course's sun is, for the bump maps of mods: its brightest light from one direction. The light maps were made ahead,
// so nothing else here knows. False if it has none.
bool sun_direction(float out[3])
{
    cCourseRefMan& course = gCourseData.Resolver.RefMan;
    if (!course.Header) return false;
    float best = 0.0f;
    for (int i = 0; i < course.Header->NumLights; i++) {
        const tLightRecord* light = course.getLight(i);
        if (light->m_eLightType != eNEWLight_Directional || (light->m_iFlags & LIGHT_TINTS_OTHERS)) continue;
        const t3Vector &c = light->Colour, &d = light->m_fvDirection;
        const float bright = (c.Vector.X + c.Vector.Y + c.Vector.Z) * light->ColourScale;
        const float length = sqrtf(d.Vector.X * d.Vector.X + d.Vector.Y * d.Vector.Y + d.Vector.Z * d.Vector.Z);
        if (!(bright > best) || !(length > 1e-6f)) continue;
        best = bright;
        out[0] = -d.Vector.X / length; // the record's is the way the light goes
        out[1] = -d.Vector.Y / length;
        out[2] = -d.Vector.Z / length;
    }
    return best > 0.0f;
}

void draw_grid(const void* record, int n, const t4Matrix& net, const t4Vector& screenScale,
               const t4Vector& screenOffset, const tPS2DrawState& state, const t4Matrix* project,
               const tPS2DrawState* sortState, const unsigned char* lod)
{
    if (!record) return;
    if (n < 2) n = 2;
    if (n > 8) n = 8; // the programs' largest grid
    const unsigned char all[4] = {(unsigned char)n, (unsigned char)n, (unsigned char)n, (unsigned char)n};
    if (!lod) lod = all;
    const bool lightmap = state.Texture1 >= 0 && !project;
    int pageW = 0, pageH = 0;
    if (lightmap && !texture_size(state.Texture1, &pageW, &pageH)) pageW = pageH = 0;

    // The net matrix is the same for all the patches of a view, and so is its bone.
    static float clip[4][4];
    static uint32_t bone = 0;
    static unsigned frame = ~0u;
    static uint32_t sunRows = SSX_GFX_NO_ROWS; // SsxGfxDraw::relief, once a patch of this view has a bump map
    float m[4][4], toClip[4][4];
    load(net, m);
    screen_map(m, screenScale, screenOffset, toClip);
    if (frame != frame_count() || memcmp(clip, toClip, sizeof(clip)) != 0) {
        frame = frame_count();
        memcpy(clip, toClip, sizeof(clip));
        const float one[4][4] = {{1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
        bone_rows(clip, one, add_rows(kBoneRows, &bone));
        sunRows = SSX_GFX_NO_ROWS;
    }
    uint32_t relief = SSX_GFX_NO_ROWS;
    if (!project && texture_has_maps(state.Texture0)) {
        float rows[16];
        if (sunRows == SSX_GFX_NO_ROWS && sun_direction(rows + 12) && eye_rows(clip, rows)) {
            for (int i = 0; i < 3; i++) rows[i * 4 + 3] = kShade[i];
            rows[15] = kShade[0];
            memcpy(add_rows(4, &sunRows), rows, sizeof(rows));
        }
        relief = sunRows;
    }
    const PatchMesh& mesh = patch_mesh(record, n, lod, pageW, pageH);
    const Seen seen = box_seen(mesh.low, mesh.high, clip);
    if (seen == Seen::kNot) return;
    if (seen == Seen::kIn) {
        SsxGfxSkin skin = {};
        skin.mesh = mesh.mesh.id;
        skin.bones = bone;
        skin.bone_count = 1;
        skin.light = skin.sphere = skin.morphs = SSX_GFX_NO_ROWS;
        // As the strips' colour below.
        for (float& c : skin.colour) c = 128.0f / 255.0f;
        if (project) {
            float* rows = add_rows(2, &skin.sphere);
            for (int a = 0; a < 2; a++) {
                for (int k = 0; k < 4; k++) rows[a * 4 + k] = (&project->Rows[k].Vector.X)[a];
            }
        }
        skin_draw(state, state.Texture0 >= 0, skin, sortState, lightmap, 0.0f, relief);
        return;
    }

    float pos[8 * 8][3], tex[8 * 8][2], light[8 * 8][2];
    make_grid(record, n, lod, pageW, pageH, pos, tex, light);
    HomogeneousVertex grid[8 * 8];
    for (int k = 0; k < n * n; k++) {
        const float* p = pos[k];
        const t4Vector c = net * t4Vector(p[0], p[1], p[2], 1.0f);
        HomogeneousVertex& o = grid[k];
        o.x = 16.0f * (c.x() * screenScale.x() + c.w() * screenOffset.x());
        o.y = 16.0f * (c.y() * screenScale.y() + c.w() * screenOffset.y());
        o.z = screen_z(c, screenScale, screenOffset);
        o.w = c.w();
        o.u = tex[k][0];
        o.v = tex[k][1];
        o.u1 = light[k][0];
        o.v1 = light[k][1];
        if (project) {
            const t4Matrix& m = *project;
            o.u = m.Rows[0].x() * p[0] + m.Rows[1].x() * p[1] + m.Rows[2].x() * p[2] + m.Rows[3].x();
            o.v = m.Rows[0].y() * p[0] + m.Rows[1].y() * p[1] + m.Rows[2].y() * p[2] + m.Rows[3].y();
        }
        // 1.0 (128): the light-map step already doubles the texture's half range (colour_scale, as the PS2's
        // (texture - light map) * light map alpha does); twice that was much too bright. Alpha 1.0.
        o.rgba[0] = o.rgba[1] = o.rgba[2] = 0x80;
        o.rgba[3] = 0x80;
    }
    HomogeneousVertex row[16];
    for (int i = 0; i + 1 < n; i++) {
        for (int j = 0; j < n; j++) {
            row[j * 2] = grid[i * n + j];
            row[j * 2 + 1] = grid[(i + 1) * n + j];
        }
        strip(state, row, n * 2, state.Texture0 >= 0, lightmap, sortState, relief);
    }
}

} // namespace

void draw_patch(const void* record, int n, const t4Matrix& net, const t4Vector& screenScale,
                const t4Vector& screenOffset, const tPS2DrawState& state, const unsigned char* lod)
{
    draw_grid(record, n, net, screenScale, screenOffset, state, nullptr, nullptr, lod);
}

void draw_patch_projected(const void* record, int n, const t4Matrix& net, const t4Vector& screenScale,
                          const t4Vector& screenOffset, const tPS2DrawState& state, const t4Matrix& project,
                          const unsigned char* lod)
{
    if (state.Texture1 < 0) return;
    // The GS's second context as the pass used it: the texture alone, clamped (the packet's CLAMP_2), its blend, on
    // the patch's own depth without writing it.
    tPS2DrawState s = state;
    s.Texture0 = state.Texture1;
    s.Texture1 = -1;
    s.BlendMode0 = state.BlendMode1;
    s.FixAlpha0 = state.FixAlpha1;
    s.TextureClamp0 = 1;
    s.AlphaTest = 0;
    s.DepthTest = 1;
    s.DepthMask = 1;
    draw_grid(record, n, net, screenScale, screenOffset, s, &project, &state, lod);
}

} // namespace gfx
} // namespace port
