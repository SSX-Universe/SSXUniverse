// World and front-end models, natively: cPS2GraphicsMan::RenderModel.
//
// A model (tModelRecord) is a hierarchy of meshes; each mesh has draw contexts (one per material), and each context
// a DMA chain of ref-tag pairs that cPS2ChunkResolve turned into addresses. On the PS2 each pair fed one batch to a
// VU1 microprogram (not in the decomp), which transformed, lit and kicked it to the GS as triangle strips. Per
// batch (checked against the disc's world stream, data/worlds/*.ssb):
//
//   first block (the model's packet data)
//     UNPACK V4-32, 2 qwords   a GIF tag (textured triangle strips) with the vertex count, then
//                              {strips, 0, vertices, 0}
//     UNPACK V2-8              one {length, 0} per strip
//     UNPACK V2-16 (masked)    per vertex: s, t (4.12 fixed point)
//     UNPACK V3-16 (masked)    per vertex: the position, as a fraction of the model's vertex scale (/32767)
//   second block
//     UNPACK V3-16 (masked)    per vertex: the normal (lit models, whose chains are the model's own)
//  or UNPACK V4-5              per vertex: the prelit RGBA5551 colour (the instance's own chains)
//   further blocks            UNPACK V3-16: a prelit batch's normals, from the model, for its reflection pass
//   MSCAL                      cPS2ChunkResolve wrote it into the last qword
//
// Natively each chain becomes a mesh that stays on the graphics card (make_mesh), which a draw only gives its matrix, light
// and reflection (draw_mesh): far into the distance a course is thousands of models. What a mesh can't do (a texture
// matrix, light in only part of a chain, a rider's shadow over it) goes the way of the CPU:
//
// Each chain is decoded once into vertex and strip arrays (cached by its address, checked against its
// first bytes in case the memory is reused), and each draw transforms the vertices on the CPU with the mesh
// matrix RenderModel built, maps them through the clip matrix and queues triangle strips with the draw state
// retail set. Lit models (instance flag 0x4000) are lit by the instance's irradiance (getInstanceLights) at the
// vertex normals; reflective materials get a second pass with the reflection map. Colours and coordinates follow the
// PS2's program (draw type 3's image at 0x435BD0: 0x8B8 lights, 0xCE8 makes the reflection's coordinates, 0x2710 is
// the second pass, which reuses the first one's colours). The deferred texture buckets aren't used (their
// draw states are set directly).
#include "../core/sys_alloc.h"
#include "common.h"
#include "render/ps2graphicsman.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <unordered_map>
#include <vector>

#include "object/instancenode.h"
#include "render/rendertoggles.h"
#include "world/chunkresolve.h"

class cIrradiance;
cIrradiance* getInstanceLights(tInstanceRecord* instance); // render/irradiance (no header declares it)

#include "chain_check.h"
#include "../core/log.h"
#include "graphics_man_internal.h"
#include "port_game.h"
#include "weather.h"

using port::gfx::Vertex;

namespace {

struct ModelVertex {
    int16_t pos[3];
    int16_t st[2];
    int16_t normal[3];
    uint16_t colour; // RGBA5551
};

struct ModelBatch {
    port::sys_vector<ModelVertex> vertices;
    port::sys_vector<int> strips;
    bool lit = false;      // lit by its normals
    bool normals = false;  // normals given (a prelit batch's are for the reflection pass only)
    bool coloured = false; // colours given
};

struct DecodedChain {
    port::ChainCheck check; // what it was read from
    unsigned lastFrame = ~0u;
    unsigned world = 0;
    port::sys_vector<ModelBatch> batches;

    // The chain on the graphics card.
    enum { kUnknown, kPrelit, kLit, kNoMesh };
    int kind = kUnknown;
    port::gfx::HostMesh mesh;
    port::gfx::HostMesh shiny; // the batches with normals alone, where others have none
    bool allShiny = false;     // every batch has normals: mesh is for the reflection too
    bool anyShiny = false;
};

port::ChainCache<DecodedChain> g_chains(true);

template <typename T>
T rd(const unsigned char* p)
{
    T v;
    memcpy(&v, p, sizeof(T));
    return v;
}

int unpack_size(int vn, int vl)
{
    static const int bytes[4] = {4, 2, 1, 2};
    if (vl == 3) return 2;
    return bytes[vl] * (vn + 1);
}

struct Decoder {
    DecodedChain* out;
    ModelBatch cur;
    bool started = false;
    int positions = 0; // V3-16 unpacks seen in this batch: the first is the position, the second the normal
    int lateNormals = 0;     // normal blocks seen after the last batch
    bool oneBuffer = false;  // the shared packet that flushes the first pass was seen: only the last batch is meant

    void finish()
    {
        if (started && !cur.vertices.empty()) {
            out->batches.push_back(std::move(cur));
        }
        cur = ModelBatch();
        started = false;
        positions = 0;
    }

    // Normals sent after their batch ran (cPS2ChunkResolve::resolveInstanceChain): the VU held the last batch, or the
    // last two in its two buffers, and the blocks come in the batches' order.
    void late_normals(int num, const unsigned char* d)
    {
        const int held = oneBuffer ? 1 : 2;
        int index = (int)out->batches.size() - held + lateNormals++;
        if (index < 0 || index >= (int)out->batches.size()) return;
        ModelBatch& batch = out->batches[index];
        if (batch.normals || num < (int)batch.vertices.size()) return;
        for (size_t i = 0; i < batch.vertices.size(); i++) {
            for (int k = 0; k < 3; k++) batch.vertices[i].normal[k] = rd<int16_t>(d + i * 6 + k * 2);
        }
        batch.normals = true;
    }

    void unpack(int vn, int vl, int num, const unsigned char* d)
    {
        if (vn == 3 && vl == 0 && num >= 2) { // the batch header
            finish();
            started = true;
            lateNormals = 0;
            oneBuffer = false;
            int vertices = (int)(rd<uint32_t>(d + 24));
            if (vertices < 0 || vertices > 256) vertices = 0;
            cur.vertices.resize(vertices);
            cur.strips.reserve(32);
            return;
        }
        if (!started) {
            if (vn == 2 && vl == 1) late_normals(num, d);
            return;
        }
        int n = num < (int)cur.vertices.size() ? num : (int)cur.vertices.size();
        if (vn == 1 && vl == 2) { // V2-8: strip lengths
            for (int i = 0; i < num; i++) cur.strips.push_back(d[i * 2]);
        } else if (vn == 1 && vl == 1) { // V2-16: s, t
            for (int i = 0; i < n; i++) {
                cur.vertices[i].st[0] = rd<int16_t>(d + i * 4);
                cur.vertices[i].st[1] = rd<int16_t>(d + i * 4 + 2);
            }
        } else if (vn == 2 && vl == 1) { // V3-16: position, then normal
            for (int i = 0; i < n; i++) {
                int16_t* dst = positions == 0 ? cur.vertices[i].pos : cur.vertices[i].normal;
                for (int k = 0; k < 3; k++) dst[k] = rd<int16_t>(d + i * 6 + k * 2);
            }
            if (positions == 1) cur.lit = cur.normals = true;
            positions++;
        } else if (vn == 3 && vl == 3) { // V4-5: colours
            for (int i = 0; i < n; i++) cur.vertices[i].colour = rd<uint16_t>(d + i * 2);
            cur.coloured = true;
        }
    }

    void codes(const unsigned char* p, const unsigned char* end)
    {
        while (p + 4 <= end) {
            uint32_t code = rd<uint32_t>(p);
            p += 4;
            int cmd = (code >> 24) & 0x7F;
            int num = (code >> 16) & 0xFF;
            int imm = code & 0xFFFF;
            if (cmd >= 0x60) {
                int vn = (cmd >> 2) & 3, vl = cmd & 3;
                int n = num ? num : 256;
                int size = (unpack_size(vn, vl) * n + 3) & ~3;
                if (p + size > end) return;
                unpack(vn, vl, n, p);
                p += size;
            } else if (cmd == 0x30 || cmd == 0x31) {
                p += 16;
            } else if (cmd == 0x20) {
                p += 4;
            } else if (cmd == 0x50 || cmd == 0x51) {
                p += (imm ? imm : 65536) * 16;
            } else if (cmd == 0x4A) {
                p += (num ? num : 256) * 8;
            } else if (cmd == 0x14 || cmd == 0x15 || cmd == 0x17) {
                if (!started && lateNormals == 0) oneBuffer = true;
                finish();
            }
        }
    }
};

// Decodes the chain at chain: ref/refs tags (their addresses resolved to absolute 32-bit ones), cnt and next tags,
// ending at ret, refe or end.
DecodedChain* decode_chain(const unsigned char* chain)
{
    bool decoded;
    DecodedChain& dc = g_chains.get(chain, decoded);
    if (decoded) return &dc;
    PORT_PROFILE("model decode");
    Decoder dec;
    dec.out = &dc;
    const auto read = [&](const unsigned char* from, int quads) {
        dc.check.add(from, (size_t)quads * 16);
        dec.codes(from, from + quads * 16);
    };
    const unsigned char* p = chain;
    for (int guard = 0; guard < 4096; guard++) {
        uint32_t lo = rd<uint32_t>(p);
        uint32_t hi = rd<uint32_t>(p + 4);
        int qwc = (int)(lo & 0xFFFF);
        int id = (int)((lo >> 28) & 7);
        // The tag's address is a 4-byte reference (ps2/ptr32.h); references into the module's image (the shared
        // packets in its static data) have bit 31 set, so it isn't the PS2's scratchpad flag here.
        const unsigned char* addr = ps2_ptr_cast<const unsigned char*>(hi);
        dc.check.add(p, 16);
        dec.codes(p + 8, p + 16);
        if (id == 3 || id == 4) { // ref, refs
            if (addr != 0) read(addr, qwc);
            p += 16;
        } else if (id == 1) { // cnt
            read(p + 16, qwc);
            p += 16 + qwc * 16;
        } else if (id == 2) { // next
            read(p + 16, qwc);
            p = addr;
        } else if (id == 0) { // refe
            if (addr != 0) read(addr, qwc);
            break;
        } else { // ret, end, call
            if (id == 7) read(p + 16, qwc);
            break;
        }
    }
    dec.finish();
    return &dc;
}

// Fills a draw_chain draw's vertices (port::gfx::VertexJob, on any thread).
void fill_chain(const port::gfx::VertexJob& job, Vertex* v)
{
    const DecodedChain& chain = *static_cast<const DecodedChain*>(job.chain);
    const float unit = 1.0f / 32767.0f;
    const port::gfx::Rows clip = port::gfx::load_rows(job.clip);
    const port::gfx::Rows turn = port::gfx::load_rows(job.turn);
    const port::gfx::Rows reflect = port::gfx::load_rows(job.uv); // the reflection pass's, in place of a UV matrix
    const float alpha = job.alpha;
    for (const ModelBatch& batch : chain.batches) {
        if (job.reflect && !batch.normals) continue;
        int first = 0;
        for (int len : batch.strips) {
            if (len < 3 || first + len > (int)batch.vertices.size()) {
                first += len;
                continue;
            }
            for (int i = 0; i < len; i++) {
                const ModelVertex& mv = batch.vertices[first + i];
                _mm_storeu_ps(&v[i].x, port::gfx::transform(clip, mv.pos[0] * unit, mv.pos[1] * unit, mv.pos[2] * unit));
                if (job.reflect) {
                    float n[4];
                    _mm_storeu_ps(n, port::gfx::rotate(reflect, mv.normal[0] * unit, mv.normal[1] * unit, mv.normal[2] * unit));
                    v[i].s = 0.5f + 0.5f * n[0];
                    v[i].t = 0.5f - 0.5f * n[1];
                } else {
                    v[i].s = mv.st[0] * (1.0f / 4096.0f);
                    v[i].t = mv.st[1] * (1.0f / 4096.0f);
                }
                if (job.hasUv && !job.reflect) {
                    // The UV scroll modifier's texture matrix (row vectors: (s, t, 0, 1) times it).
                    const float s = v[i].s, t = v[i].t;
                    v[i].s = s * job.uv[0][0] + t * job.uv[1][0] + job.uv[3][0];
                    v[i].t = s * job.uv[0][1] + t * job.uv[1][1] + job.uv[3][1];
                }
                float a = 128.0f;
                if (batch.coloured) {
                    // V4-5 unpacks to 8-bit components (5 bits shifted up 3); the alpha bit to 0x80.
                    v[i].r = (float)((mv.colour & 0x1F) << 3);
                    v[i].g = (float)(((mv.colour >> 5) & 0x1F) << 3);
                    v[i].b = (float)(((mv.colour >> 10) & 0x1F) << 3);
                    a = (mv.colour & 0x8000) ? 128.0f : 0.0f;
                } else if (batch.lit) {
                    const __m128 n = port::gfx::rotate(turn, mv.normal[0] * unit, mv.normal[1] * unit, mv.normal[2] * unit);
                    if (job.hasIrradiance) {
                        _mm_storeu_ps(&v[i].r, port::gfx::colour_lanes(port::gfx::irradiance_lanes(job.irradiance, n), 128.0f));
                    } else {
                        float d[4];
                        _mm_storeu_ps(d, n);
                        v[i].r = v[i].g = v[i].b = port::gfx::stand_in_light(d[0], d[1], d[2]);
                    }
                } else {
                    v[i].r = v[i].g = v[i].b = 128.0f;
                }
                v[i].a = a * alpha;
            }
            v += len;
            first += len;
        }
    }
}

// The chain's batches (or only those with normals) as a mesh.
void make_mesh(const DecodedChain& chain, bool shinyOnly, port::gfx::HostMesh& mesh)
{
    static port::sys_vector<SsxGfxMeshVertex> vertices;
    static port::sys_vector<uint32_t> indices;
    vertices.clear();
    indices.clear();
    const float unit = 1.0f / 32767.0f;
    for (const ModelBatch& batch : chain.batches) {
        if (shinyOnly && !batch.normals) continue;
        uint32_t first = (uint32_t)vertices.size();
        for (const ModelVertex& mv : batch.vertices) {
            SsxGfxMeshVertex o = {};
            o.x = mv.pos[0] * unit;
            o.y = mv.pos[1] * unit;
            o.z = mv.pos[2] * unit;
            o.nx = mv.normal[0] * unit;
            o.ny = mv.normal[1] * unit;
            o.nz = mv.normal[2] * unit;
            o.index = (float)vertices.size();
            o.u = mv.st[0] * (1.0f / 4096.0f);
            o.v = mv.st[1] * (1.0f / 4096.0f);
            // As in fill_chain, in the host's terms.
            int rgb = 128 | 128 << 8 | 128 << 16;
            float a = 128.0f;
            if (batch.coloured) {
                rgb = (mv.colour & 0x1F) << 3 | ((mv.colour >> 5) & 0x1F) << 11 | ((mv.colour >> 10) & 0x1F) << 19;
                a = (mv.colour & 0x8000) ? 128.0f : 0.0f;
            }
            o.u1 = (float)rgb;
            o.v1 = a * (1.0f / 255.0f);
            vertices.push_back(o);
        }
        const uint32_t end = (uint32_t)vertices.size();
        for (int len : batch.strips) {
            if (len >= 3 && first + len <= end) {
                for (int k = 0; k + 2 < len; k++) {
                    indices.push_back(first + k);
                    indices.push_back(first + k + 1);
                    indices.push_back(first + k + 2);
                }
            }
            first += len;
        }
    }
    if (indices.empty()) return;
    mesh.make(vertices.data(), (int)vertices.size(), indices.data(), (int)indices.size());
}

// What a model's draws have in common: where these are in the frame's rows, once one of them needed them.
struct Placed {
    uint32_t bones = SSX_GFX_NO_ROWS, light = SSX_GFX_NO_ROWS, sphere = SSX_GFX_NO_ROWS;
};

// Queues a chain as draw_chain does, from the graphics card; false when it can't be. view takes the world to the
// reflection's view, for that pass.
bool draw_mesh(cPS2GraphicsMan* gm, DecodedChain& chain, Placed& placed, const t4Matrix& matrix, const t4Matrix& world, float alpha,
               const float (*irradiance)[4], const t4Matrix* view)
{
    if (chain.kind == DecodedChain::kUnknown) {
        bool lit = false, prelit = false;
        chain.allShiny = true;
        for (const ModelBatch& batch : chain.batches) {
            (batch.lit && !batch.coloured ? lit : prelit) = true;
            chain.allShiny &= batch.normals;
            chain.anyShiny |= batch.normals;
        }
        chain.kind = lit && prelit ? DecodedChain::kNoMesh : lit ? DecodedChain::kLit : DecodedChain::kPrelit;
    }
    const bool lit = chain.kind == DecodedChain::kLit;
    if (chain.kind == DecodedChain::kNoMesh || (lit && !irradiance)) return false;
    if (view && !chain.anyShiny) return true; // nothing to draw
    const bool shinyOnly = view && !chain.allShiny;
    port::gfx::HostMesh& mesh = shinyOnly ? chain.shiny : chain.mesh;
    if (!mesh.there()) {
        make_mesh(chain, shinyOnly, mesh);
        if (!mesh.there()) return true; // no triangles
    }
    if (placed.bones == SSX_GFX_NO_ROWS) {
        // The very sums draw_chain does, so that what meets on the screen still does.
        const port::gfx::ClipMap cm = port::gfx::clip_map(gm);
        const port::gfx::Rows clip = port::gfx::multiply(port::gfx::load_rows(matrix.Matrix.M), port::gfx::load_rows(cm.m));
        float toClip[4][4];
        for (int i = 0; i < 4; i++) _mm_storeu_ps(toClip[i], clip.r[i]);
        port::gfx::bone_rows(port::gfx::add_rows(port::gfx::kBoneRows, &placed.bones), toClip, world.Matrix.M);
    }
    SsxGfxSkin skin = {};
    skin.mesh = mesh.id;
    skin.bones = placed.bones;
    skin.bone_count = 1;
    skin.light = skin.sphere = skin.morphs = SSX_GFX_NO_ROWS;
    skin.colour[0] = skin.colour[1] = skin.colour[2] = 1.0f;
    if (lit) {
        if (placed.light == SSX_GFX_NO_ROWS) {
            // 128 for a light of 1, 255 at most (colour_lanes); the alpha isn't lit.
            float(*rows)[4] = reinterpret_cast<float(*)[4]>(port::gfx::add_rows(10, &placed.light));
            for (int i = 0; i < 10; i++) {
                for (int k = 0; k < 3; k++) rows[i][k] = irradiance[i][k] * (128.0f / 255.0f);
                rows[i][3] = i == 0 ? 1.0f : 0.0f;
            }
        }
        skin.light = placed.light;
        skin.colour[3] = alpha * (128.0f / 255.0f);
    } else {
        skin.vertex_colours = 1;
        skin.colour[3] = alpha;
    }
    if (view) {
        if (placed.sphere == SSX_GFX_NO_ROWS) {
            float(*rows)[4] = reinterpret_cast<float(*)[4]>(port::gfx::add_rows(2, &placed.sphere));
            for (int k = 0; k < 3; k++) {
                rows[0][k] = 0.5f * view->Matrix.M[k][0];
                rows[1][k] = -0.5f * view->Matrix.M[k][1];
            }
            rows[0][3] = rows[1][3] = 0.5f;
        }
        skin.sphere = placed.sphere;
    }
    port::gfx::draw_tag = 2;
    port::gfx::queue_skin(gm, true, skin);
    return true;
}

// Queues a decoded chain through matrix (the mesh matrix with the vertex scale) and world (for the normals).
// With reflect set, it queues the reflection pass instead: the batches with normals, with the
// sphere-map coordinates of the view-space normal (retail's reflectTex, reflect times gModelViewMatrix:
// u = 0.5 + 0.5 x, v = 0.5 - 0.5 y) and the first pass's colours.
void draw_chain(cPS2GraphicsMan* gm, const DecodedChain& chain, const t4Matrix& matrix, const t4Matrix& world,
                float alpha, const float (*irradiance)[4], const t4Matrix* reflect = 0, const t4Matrix* uvMatrix = 0)
{
    port::gfx::draw_tag = 2;
    // The whole chain is one draw of many strips (retail's packets were cut to the VU's memory, a few strips each).
    static port::sys_vector<int> lengths;
    lengths.clear();
    int total = 0;
    for (const ModelBatch& batch : chain.batches) {
        if (reflect && !batch.normals) continue;
        int first = 0;
        for (int len : batch.strips) {
            if (len >= 3 && first + len <= (int)batch.vertices.size()) {
                lengths.push_back(len);
                total += len;
            }
            first += len;
        }
    }
    if (total == 0) return;
    port::gfx::queue_strips(gm, true, total, lengths.data(), (int)lengths.size());
    const port::gfx::ClipMap cm = port::gfx::clip_map(gm);
    const port::gfx::Rows clip = port::gfx::multiply(port::gfx::load_rows(matrix.Matrix.M), port::gfx::load_rows(cm.m));
    port::gfx::VertexJob job;
    job.run = &fill_chain;
    job.chain = &chain;
    for (int i = 0; i < 4; i++) _mm_storeu_ps(job.clip[i], clip.r[i]);
    memcpy(job.turn, world.Matrix.M, sizeof(job.turn));
    job.alpha = alpha;
    job.reflect = reflect != 0;
    job.hasUv = uvMatrix != 0;
    if (reflect || uvMatrix) memcpy(job.uv, (reflect ? reflect : uvMatrix)->Matrix.M, sizeof(job.uv));
    job.hasIrradiance = irradiance != 0;
    if (irradiance) memcpy(job.irradiance, irradiance, sizeof(job.irradiance));
    port::gfx::add_vertex_job(job);
}

// ---- riders' shadows on models ----------------------------------------------------------------------------------
//
// The PS2 drew them on the snow only (portDrawPatchProjTex): on a box, a rail or a roof a rider had none. This is the
// same pass over the model's triangles that lie in a shadow's square.

constexpr float kShadowReach = 3000.0f; // as far below the rider as the game's own clip matrix lets them reach
constexpr float kShadowOver = 25.0f;    // a rail or a board pressed into the snow is a little above the lowest point

struct ModelShadow {
    int texture;
    port::gfx::ShadowSquare square;
};

// The current view's shadows (cGame::render has the riders add theirs before it draws the models).
const port::sys_vector<ModelShadow>& model_shadows(const cPS2GraphicsMan* gm)
{
    static port::sys_vector<ModelShadow> shadows;
    static unsigned frame = ~0u, view = ~0u;
    static int count = -1;
    if (frame != port::gfx::frame_count() || view != (unsigned)gm->mViewIndex || count != (int)gm->mNumShdw) {
        frame = port::gfx::frame_count();
        view = (unsigned)gm->mViewIndex;
        count = (int)gm->mNumShdw;
        shadows.clear();
        if (count > 0 && port::option_on("prop_shadows", true) && !PORT_ENV_ONCE("SSX3AR_NO_SHADOWS")) {
            for (int i = 0; i < count; i++) {
                ModelShadow s;
                s.texture = gm->mShdwRend[i].mShdwTexID;
                if (s.texture >= 0 && port::gfx::get_shadow_square(s.texture, s.square)) shadows.push_back(s);
            }
        }
    }
    return shadows;
}

bool shadow_touches(const port::gfx::ShadowSquare& sq, const float* least, const float* most)
{
    return most[0] >= sq.centreX - sq.half && least[0] <= sq.centreX + sq.half && most[1] >= sq.centreY - sq.half &&
           least[1] <= sq.centreY + sq.half && most[2] >= sq.low - kShadowReach && least[2] <= sq.low + kShadowOver;
}

// Sets places of a chain on fire (the weather): some of its own corners, always the same ones.
void burn_chain(const DecodedChain& chain, const t4Matrix& matrix, const tInstanceRecord* instance, int context)
{
    const float unit = 1.0f / 32767.0f;
    const float dx = instance->m_fvMax.x - instance->m_fvMin.x, dy = instance->m_fvMax.y - instance->m_fvMin.y,
                dz = instance->m_fvMax.z - instance->m_fvMin.z;
    const float across = sqrtf(dx * dx + dy * dy + dz * dz);
    size_t corners = 0;
    for (const ModelBatch& batch : chain.batches) corners += batch.vertices.size();
    if (corners == 0) return;
    const size_t wanted = (size_t)fminf(fmaxf(across / 170.0f, 1.0f), 14.0f);
    const float size = fminf(fmaxf(across * 0.13f, 28.0f), 130.0f);
    const size_t step = corners / wanted + 1;
    const port::gfx::Rows world = port::gfx::load_rows(matrix.Matrix.M);
    const uint32_t seed = (uint32_t)(int)(instance->m_fvMin.x * 7.0f) ^ ((uint32_t)(int)(instance->m_fvMin.y * 13.0f) << 8) ^ (uint32_t)context * 977u;
    size_t next = seed % step;
    size_t first = 0;
    for (const ModelBatch& batch : chain.batches) {
        for (; next < first + batch.vertices.size(); next += step) {
            const ModelVertex& v = batch.vertices[next - first];
            float at[4];
            _mm_storeu_ps(at, port::gfx::transform(world, v.pos[0] * unit, v.pos[1] * unit, v.pos[2] * unit));
            port::weather::burn(at, size, seed + (uint32_t)next);
        }
        first += batch.vertices.size();
    }
}

// The shadow over a chain that has just been drawn through matrix.
void draw_shadow_on(cPS2GraphicsMan* gm, const DecodedChain& chain, const t4Matrix& matrix, const ModelShadow& shadow)
{
    const float unit = 1.0f / 32767.0f;
    const port::gfx::ShadowSquare& sq = shadow.square;
    const port::gfx::Rows world = port::gfx::load_rows(matrix.Matrix.M);
    const port::gfx::ClipMap cm = port::gfx::clip_map(gm);
    const port::gfx::Rows clip = port::gfx::multiply(world, port::gfx::load_rows(cm.m)); // as draw_chain, to the bit
    struct Corner {
        const ModelVertex* v;
        float at[4];
        float alpha;
    };
    static port::sys_vector<Corner> corners;
    static port::sys_vector<Corner> strip;
    corners.clear();
    for (const ModelBatch& batch : chain.batches) {
        int first = 0;
        for (int len : batch.strips) {
            if (len < 3 || first + len > (int)batch.vertices.size()) {
                first += len;
                continue;
            }
            strip.resize(len);
            for (int i = 0; i < len; i++) {
                Corner& c = strip[i];
                c.v = &batch.vertices[first + i];
                _mm_storeu_ps(c.at, port::gfx::transform(world, c.v->pos[0] * unit, c.v->pos[1] * unit, c.v->pos[2] * unit));
                // Nothing above the rider's feet is in their shadow.
                const float over = c.at[2] - sq.low;
                c.alpha = over <= kShadowOver ? 1.0f : over >= 2.0f * kShadowOver ? 0.0f : 2.0f - over / kShadowOver;
            }
            first += len;
            for (int i = 0; i + 2 < len; i++) {
                const Corner *a = &strip[i], *b = &strip[i + 1], *c = &strip[i + 2];
                float least[3], most[3];
                for (int k = 0; k < 3; k++) {
                    least[k] = fminf(a->at[k], fminf(b->at[k], c->at[k]));
                    most[k] = fmaxf(a->at[k], fmaxf(b->at[k], c->at[k]));
                }
                if (!shadow_touches(sq, least, most)) continue;
                // Straight down, a wall gets only streaks.
                const float e[3] = {b->at[0] - a->at[0], b->at[1] - a->at[1], b->at[2] - a->at[2]};
                const float f[3] = {c->at[0] - a->at[0], c->at[1] - a->at[1], c->at[2] - a->at[2]};
                const float n[3] = {e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]};
                const float length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (length <= 0.0f) continue;
                const float steep = (fabsf(n[2]) / length - 0.1f) / 0.25f;
                if (steep <= 0.0f) continue;
                for (const Corner* p : {a, b, c}) {
                    corners.push_back(*p);
                    corners.back().alpha *= steep < 1.0f ? steep : 1.0f;
                }
            }
        }
    }
    if (corners.empty()) return;
    port::gfx::draw_tag = 4;
    port::gfx::overlay_next = true;
    port::gfx::keep_alpha_next = true;
    gm->PushDrawState();
    // As portDrawPatchProjTex, which says why.
    sDrawState* st = gm->m_pCurrentDrawState;
    st->m_textureState.m_texid[0] = shadow.texture;
    st->m_textureState.m_texid[1] = -1;
    st->clampMode(3, 0);
    st->blendMode(9);
    st->depthMaskMode(1);
    st->depthTestMode(1);
    st->alphaTestMode(0);
    st->alphaSortMode(0);
    st->alphaSortRef(0);
    Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangles, true, (int)corners.size());
    for (const Corner& c : corners) {
        _mm_storeu_ps(&v->x, port::gfx::transform(clip, c.v->pos[0] * unit, c.v->pos[1] * unit, c.v->pos[2] * unit));
        v->z -= v->w * 1.0e-6f; // some strips' triangles go the other way round, which may round their depth differently
        v->s = (c.at[0] - sq.centreX) / sq.half * 0.5f + 0.5f;
        v->t = (c.at[1] - sq.centreY) / sq.half * 0.5f + 0.5f;
        v->r = v->g = v->b = 128.0f * c.alpha;
        v->a = 255.0f;
        v++;
    }
    gm->PopDrawState();
    port::gfx::overlay_next = false;
    port::gfx::keep_alpha_next = false;
    port::gfx::draw_tag = 0;
}

} // namespace

// Retail's RenderModel with the packets replaced by native draws: the same clipping, mesh matrices and per-context
// draw state; each context's chain is decoded and drawn through its mesh matrix. A context with alpha < 1 is drawn
// twice, as retail: into the depth buffer only, then blended. Retail's second draw ignored the texture's own alpha, which
// made faint boxes of cut-out textures; here it counts.
void cPS2GraphicsMan::RenderModel(const tInstanceRecord* instance, const tMaterialBlockRecord* materials,
                                  const t4Matrix& transform, float alpha, const t4Matrix* animMats,
                                  const t4Matrix* animMats2, int flags)
{
    // Draw flag 2: animMats2 is a texture matrix (a UV scroll modifier's, cMoveNode::renderModel).
    const t4Matrix* uvMatrix = (flags & 2) ? animMats2 : 0;
    if (cRenderToggles::m_DisableMeshes != 0 || alpha == 0.0f) {
        return;
    }
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    if (!(flags & 0x400)) {
        int clip = ClipBoundBox(t4Vector(instance->m_fvMin, 1.0f), t4Vector(instance->m_fvMax, 1.0f), CurrentNetMatrix);
        if (clip == 1) {
            return;
        }
        if (clip == 2) {
            clip = ClipBoundBox(t4Vector(instance->m_fvMin, 1.0f), t4Vector(instance->m_fvMax, 1.0f), GuardBandMatrix);
        }
        if (clip != 0) {
            flags |= 0x20;
        }
    }
    int lit = 0;
    const float (*irradiance)[4] = 0;
    if (instance->m_iFlags & 0x4000) {
        lit = 1;
        // As retail: the instance's lights, which WriteModelHeader uploaded for the VU1 program.
        irradiance = reinterpret_cast<const float (*)[4]>(getInstanceLights(const_cast<tInstanceRecord*>(instance)));
    }
    const tModelRecord* model = instance->m_Model.m_pModel;
    if (model == 0) {
        return;
    }
    int packetData = lit ? model->m_iPacketData : instance->m_iPacketData;
    const tMaterialID* materialIds = materials->m_Materials;
    const tMeshHeirarchyRecord* hierarchy =
        ps2_ptr_cast<const tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    int numMeshes = model->m_iNumMeshes;
    if (numMeshes <= 0 || numMeshes > 64) {
        return;
    }

    m_pCurrentDrawState->Unknown0[0] = (m_pCurrentDrawState->Unknown0[0] & ~0x3C0) | 0xC0;
    m_pCurrentDrawState->clearUnknownC();
    t4Vector scaleV(model->m_fvVertexScale.x * instance->m_fScale, model->m_fvVertexScale.y * instance->m_fScale,
                    model->m_fvVertexScale.z * instance->m_fScale, 1.0f);
    t4Matrix xform = transform;
    if (instance->m_sRenderFlags & 1) {
        DeformMeshMatrix(xform);
    }
    t4Matrix world = xform;
    t4Matrix matrix;
    port::sys_vector<t4Matrix> boneMats;
    const t4Matrix* bones = animMats;
    if (animMats == 0) {
        matrix = world.scale(scaleV);
        if (numMeshes >= 2 || hierarchy->m_MeshMatrix.m_pMatrix != &t4Matrix::Identity) {
            float s = instance->m_fScale;
            t4Vector scale(s, s, s, 1.0f);
            boneMats.resize(numMeshes);
            const tMeshHeirarchyRecord* hier = hierarchy;
            for (int i = 0; i < numMeshes; i++, hier++) {
                if (hier->m_iParentID >= 0 && hier->m_iParentID < i) {
                    boneMats[i] = animscalemult(boneMats[hier->m_iParentID], *hier->m_MeshMatrix.m_pMatrix, scale);
                } else {
                    boneMats[i] = *hier->m_MeshMatrix.m_pMatrix;
                    t4Vector offset = boneMats[i].getOffset();
                    offset.x *= scale.x;
                    offset.y *= scale.y;
                    offset.z *= scale.z;
                    boneMats[i].setOffset(offset);
                }
            }
            bones = boneMats.data();
        }
    }
    // Reflections, as retail: only models with flag 2, through the view turned to face the model's centre.
    bool reflective = (model->m_iFlags & 2) != 0 && !PORT_ENV_ONCE("SSX3AR_NO_REFLECTIONS");
    t4Matrix view;
    t4Matrix reflect;
    if (reflective) {
        view = GetView();
        t4Vector toModel = t4Vector(0.0f, 0.0f, 0.0f, 1.0f) -
                           view * ((t4Vector(instance->m_fvMin, 1.0f) + t4Vector(instance->m_fvMax, 1.0f)) * 0.5f);
        t4Vector ta = !t4Vector(0.0f, toModel.y, toModel.z, 0.0f);
        t4Vector tb = !t4Vector(toModel.x, 0.0f, toModel.z, 0.0f);
        t4Matrix turn(tb.z, ta.y * tb.x, ta.z * tb.x, 0.0f, 0.0f, ta.z, -ta.y, 0.0f, -tb.x, ta.y * tb.z, ta.z * tb.z, 0.0f,
                      0.0f, 0.0f, 0.0f, 1.0f);
        view = view * turn;
        reflect = world * view;
        reflect.setOffset(t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
    }
    if (model->m_iFlags & 8) {
        PushDrawState();
        m_pCurrentDrawState->setDrawLayer(7);
        m_pCurrentDrawState->depthMaskMode(1);
    }
    // Not the sky, nor whole hillsides far away.
    const bool burns = port::weather::burning() && alpha >= 1.0f && !(model->m_iFlags & 8) && !(flags & 0x5000) &&
                       instance->m_fvMax.x - instance->m_fvMin.x < 15000.0f;
    static port::sys_vector<ModelShadow> shadows; // those over this model
    shadows.clear();
    if (alpha >= 1.0f && !(model->m_iFlags & 8)) {
        for (const ModelShadow& s : model_shadows(this)) {
            if (shadow_touches(s.square, &instance->m_fvMin.x, &instance->m_fvMax.x)) shadows.push_back(s);
        }
    }
    const tMeshHeirarchyRecord* hier = hierarchy;
    Placed placed;
    for (int i = 0; i < numMeshes; i++, hier++) {
        const tMeshRecord* mesh = hier->m_Mesh.m_pMesh;
        if (mesh == 0 || mesh->m_iNumContexts <= 0) {
            continue;
        }
        if (bones != 0) {
            world = bones[i] * xform;
            matrix = world.scale(scaleV);
            placed.bones = SSX_GFX_NO_ROWS;
            if (reflective) {
                reflect = world * view;
                reflect.setOffset(t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
            }
        }
        if (numMeshes >= 2 && (flags & 0x1020) == 0x1020) {
            t4Matrix clip = world * CurrentNetMatrix;
            if (ClipBoundBox(t4Vector(mesh->m_fvMin, 1.0f), t4Vector(mesh->m_fvMax, 1.0f), clip) == 1) {
                continue;
            }
        }
        for (int j = 0; j < mesh->m_iNumContexts; j++) {
            const tMeshContextRecord* context = mesh->m_pContexts[j].m_pContext;
            const tMaterialRecord* material = materialIds[context->m_sMaterialIndex].m_pMaterial;
            if (material == 0) {
                continue;
            }
            int matFlags = material->Unknown0C;
            if (context->m_sFlags & 8) {
                matFlags |= 0x40000; // as retail: the context is alpha blended and depth sorted
            }
            SetTexture(material->m_sTexture, 0);
            SetTexture(material->Unknown02[0], 1);
            if (cRenderToggles::m_DisableMeshReflection != 0) {
                matFlags &= ~0x600000;
            }
            switch (matFlags & 0x180000) {
            case 0x100000: m_pCurrentDrawState->textureClampMode(1); break;
            case 0x80000: m_pCurrentDrawState->textureClampMode(2); break;
            case 0x180000: m_pCurrentDrawState->textureClampMode(3); break;
            default: m_pCurrentDrawState->textureClampMode(0); break;
            }
            sDrawState* st = m_pCurrentDrawState;
            bool blended = false;
            if (model->m_iFlags & 8) {
                blended = true;
            } else {
                switch (matFlags & 0x660000) {
                case 0:
                case 0x200000:
                case 0x600000:
                    break;
                case 0x20000:
                    st->blendMode(5);
                    st->alphaSortMode(1);
                    st->alphaSortRef(0);
                    st->depthTestMode(1);
                    st->alphaTestMode(3);
                    st->alphaTestRef(0x5C);
                    break;
                default:
                    blended = true;
                    break;
                }
            }
            if (blended) {
                st->blendMode((model->m_iFlags & 8) ? 7 : 5); // retail: 7 for the whole-model flag 8
                st->alphaSortMode(2);
                st->alphaSortRef(port::gfx::sort_key(this, *reinterpret_cast<const t4Vector*>(matrix.Matrix.M[3])));
                st->depthTestMode(1);
                st->alphaTestMode(3);
                st->alphaTestRef(0x14);
            } else if ((matFlags & 0x660000) != 0x20000) {
                st->blendMode(1);
                st->alphaSortMode(0);
                st->alphaSortRef(0);
                st->depthTestMode(1);
                st->alphaTestMode((matFlags & 0x660000) == 0x200000 ? 3 : 0);
                st->alphaTestRef(0x14);
            }
            st->blendMode(3, 1);
            const unsigned char* chain =
                ps2_ptr_cast<const unsigned char*>(context->m_iPacketData + packetData);
            DecodedChain* dc = decode_chain(chain);
            // From the graphics card where that can be. All passes over a mesh have to go the same way, for their depths to
            // be the same, and a rider's shadow is one of them.
            const auto draw = [&](float opacity, bool reflection) {
                if (!uvMatrix && shadows.empty() &&
                    draw_mesh(this, *dc, placed, matrix, world, opacity, irradiance, reflection ? &view : 0)) {
                    return;
                }
                draw_chain(this, *dc, matrix, world, opacity, irradiance, reflection ? &reflect : 0, reflection ? 0 : uvMatrix);
            };
            const bool fading = alpha < 1.0f;
            if (fading) {
                PushDrawState();
                sDrawState* fs = m_pCurrentDrawState;
                fs->alphaSortMode(2);
                fs->alphaSortRef(port::gfx::sort_key(this, *reinterpret_cast<const t4Vector*>(matrix.Matrix.M[3])));
                fs->blendMode(3); // only the depth
                draw(1.0f, false);
                fs->depthTestMode(1);
                fs->alphaTestMode(0);
                fs->blendMode((model->m_iFlags & 8) ? 7 : 5);
            }
            draw(alpha, false);
            if (fading) PopDrawState();
            // The reflection pass: retail's VU1 program drew the reflective materials (0x200000, 0x600000) a second
            // time with texture 1 in the second context's blend (2: added; 0x11: added by the destination alpha).
            int reflectKind = matFlags & 0x600000;
            int reflectTex = m_pCurrentDrawState->m_textureState.m_texid[1];
            if (reflective && reflectTex >= 0 && (reflectKind == 0x200000 || reflectKind == 0x600000)) {
                PushDrawState();
                sDrawState* rs = m_pCurrentDrawState;
                rs->m_textureState.m_texid[0] = reflectTex;
                rs->m_textureState.m_texid[1] = -1;
                rs->blendMode(reflectKind == 0x600000 ? 0x11 : 2);
                rs->depthMaskMode(1);
                rs->alphaTestMode(0);
                draw(alpha, true);
                PopDrawState();
            }
            if (burns) burn_chain(*dc, matrix, instance, j);
            // Not on what is cut out or seen through, whose holes would get it too.
            if (!blended && (matFlags & 0x660000) != 0x20000) {
                for (const ModelShadow& s : shadows) draw_shadow_on(this, *dc, matrix, s);
            }
        }
    }
    if (model->m_iFlags & 8) {
        PopDrawState();
    }
}

// The world got a model or an instance, or is about to lose one (cPS2ChunkResolve).
void portWorldModelChanged() { port::world_models++; }
