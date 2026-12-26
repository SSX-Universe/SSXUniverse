// Character models (riders), natively: cPS2GraphicsMan::DrawCharModel.
//
// On the PS2 a character model part is a list of materials; each material has tracks, each track a key whose
// Unknown0 points at a DMA chain in the model's data. The chain carries VIF UNPACKs into VU1 memory, one batch at a
// time, then MSCAL runs the character microprogram (not in the decomp), which skins, lights and projects the batch
// and kicks it to the GS as triangle strips. Per batch the chain holds (checked against the disc's MDLPS2.BIG):
//
//   UNPACK V4-32 at 0      a GIF tag (textured triangle strips: ST, RGBAQ, XYZ2) with the vertex count, then a
//                          qword {strips, matrix base, normal-matrix base, vertices}, then one qword per strip with
//                          its length
//   UNPACK V4-16 at 1+     per vertex: s, t (4.12 fixed point), the VU address of its matrix (0x11 + 4 * slot, where
//                          the track's matrices were uploaded; not the header's matrix base, which varies by batch)
//                          and of its normal matrix
//   UNPACK V3-16 (masked)  per vertex: the normal (1.15 fixed point)
//   UNPACK V3-32 (masked)  per vertex: the position (w = 1 from the row register)
//   MSCAL                  the batch is complete
//
// Before each track DrawCharModel uploaded the track's matrices to the matrix base: matrix slot k is
// BlendedMatrixBuffer[block.Ids[k]] (the blended bone matrices GenerateBlendedMatrices made), block being the model header's
// tMpfMatrixBlock for that track.
//
// Natively the chain is decoded once into a mesh that stays with the host (cached by its address, checked each frame
// in case the memory is reused: chain_check.h), its morph targets with it. Each draw sends that mesh's matrices, mapped
// through the clip matrix as the VU1 programs did, with the draw state retail set, and the graphics card does the
// vertices (host/shaders/game_skin.hlsl).
// The vertex colours are the character's irradiance (SetIrradiance, which retail uploaded for the VU1 program) at the
// skinned normal and the vertex alpha its fourth channel, as the VU1 program (read from the retail executable) did,
// and each strip is drawn again with the character's specular map in the second context's blend.
#include "common.h"
#include "render/ps2graphicsman.h"

#include <math.h>
#include <string.h>

#include <unordered_map>
#include <vector>

#include "animation/mdfarchive.h"
#include "render/mdfblendedmatrix.h"
#include "render/rendertoggles.h"
#include "render/bxps2tex.h"

#include "chain_check.h"
#include "../core/log.h"
#include "graphics_man_internal.h"

using port::gfx::Vertex;

namespace {

struct CharVertex {
    float pos[3];
    float normal[3];
    float s, t;
    int slot; // the track's matrix slot
};

struct CharBatch {
    port::sys_vector<CharVertex> vertices;
    port::sys_vector<int> strips; // lengths, in order
};

// A mesh the host holds (add_mesh), let go of with this.
struct HostMesh {
    int id = -1;
    HostMesh() = default;
    HostMesh(HostMesh&& other) noexcept : id(other.id) { other.id = -1; }
    HostMesh& operator=(HostMesh&& other) noexcept
    {
        const int mine = id;
        id = other.id;
        other.id = mine;
        return *this;
    }
    ~HostMesh()
    {
        if (id >= 0) port::gfx::remove_mesh(id);
    }
};

// Where a vertex is before its bone moves it.
struct BonePoint {
    float pos[3];
    int slot;
};

struct DecodedChain {
    port::ChainCheck check; // what it was read from
    unsigned lastFrame = ~0u;
    port::sys_vector<CharBatch> batches; // what the mesh and the points are made from
    bool ok = false;
    HostMesh mesh;
    int morphs = 0;                       // the mesh's morph targets
    port::sys_vector<BonePoint> points;   // the shadow level's, each once: what its size is worked out from
};

port::ChainCache<DecodedChain> g_chains;

int16_t rd16(const unsigned char* p)
{
    int16_t v;
    memcpy(&v, p, 2);
    return v;
}
uint32_t rd32(const unsigned char* p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}
float rdf(const unsigned char* p)
{
    float v;
    memcpy(&v, p, 4);
    return v;
}

// The bytes each element of an UNPACK format takes (vn, vl as in the VIF code).
int unpack_size(int vn, int vl)
{
    static const int bytes[4] = {4, 2, 1, 2}; // 32, 16, 8, 5:5:5:1 (V4-5 only)
    if (vl == 3) return 2;
    return bytes[vl] * (vn + 1);
}

// Where DrawCharModel's per-track packet unpacks the track's matrices (UNPACK V4-32 at 0x11).
const int kMatrixUploadBase = 0x11;

struct Decoder {
    DecodedChain* out;
    CharBatch cur;
    int matrixBase = 0x11;
    int expected = 0;
    bool started = false;

    void finish()
    {
        if (started && !cur.vertices.empty()) {
            out->batches.push_back(std::move(cur));
        }
        cur = CharBatch();
        started = false;
    }

    void unpack(int vn, int vl, int addr, int num, const unsigned char* d)
    {
        if (vn == 3 && vl == 0 && addr == 0) { // the batch header
            finish();
            started = true;
            int strips = (int)rd32(d + 16);
            matrixBase = (int)rd32(d + 20);
            expected = (int)rd32(d + 28);
            for (int i = 0; i < strips && 2 + i < num; i++) {
                cur.strips.push_back((int)rd32(d + 32 + i * 16));
            }
            cur.vertices.resize(expected > 0 ? expected : 0);
            return;
        }
        if (!started) return;
        int n = num < (int)cur.vertices.size() ? num : (int)cur.vertices.size();
        if (vn == 3 && vl == 1) { // V4-16: s, t, matrix address, normal-matrix address
            for (int i = 0; i < n; i++) {
                const unsigned char* e = d + i * 8;
                cur.vertices[i].s = rd16(e) * (1.0f / 4096.0f);
                cur.vertices[i].t = rd16(e + 2) * (1.0f / 4096.0f);
                // The address is absolute: DrawCharModel uploads the track's matrices at VU address 0x11 whatever the
                // batch header's matrix base (0x11, 0x15, 0x19, 0x51... on the disc) says.
                int slot = (rd16(e + 4) - kMatrixUploadBase) / 4;
                cur.vertices[i].slot = slot < 0 ? 0 : slot;
            }
        } else if (vn == 2 && vl == 1) { // V3-16: the normal
            for (int i = 0; i < n; i++) {
                const unsigned char* e = d + i * 6;
                for (int k = 0; k < 3; k++) cur.vertices[i].normal[k] = rd16(e + k * 2) * (1.0f / 32768.0f);
            }
        } else if (vn == 2 && vl == 0) { // V3-32: the position
            for (int i = 0; i < n; i++) {
                const unsigned char* e = d + i * 12;
                for (int k = 0; k < 3; k++) cur.vertices[i].pos[k] = rdf(e + k * 4);
            }
        } else if (vn == 3 && vl == 0) { // V4-32 after the header: the shadow level's vertices
            // The shadow level of detail (cAnimModel::rendershadow draws level 3) carries only what a flat silhouette
            // needs: per vertex the position and, in w, the VU address of its matrix, as in the V4-16 unpack.
            for (int i = 0; i < n; i++) {
                const unsigned char* e = d + i * 16;
                for (int k = 0; k < 3; k++) cur.vertices[i].pos[k] = rdf(e + k * 4);
                int slot = ((int)rd32(e + 12) - kMatrixUploadBase) / 4;
                cur.vertices[i].slot = slot < 0 ? 0 : slot;
            }
        }
    }

    // VIF codes in [p, end).
    void codes(const unsigned char* p, const unsigned char* end)
    {
        while (p + 4 <= end) {
            uint32_t code = rd32(p);
            p += 4;
            int cmd = (code >> 24) & 0x7F;
            int num = (code >> 16) & 0xFF;
            int imm = code & 0xFFFF;
            if (cmd >= 0x60) {
                int vn = (cmd >> 2) & 3, vl = cmd & 3;
                int n = num ? num : 256;
                int size = (unpack_size(vn, vl) * n + 3) & ~3;
                unpack(vn, vl, imm & 0x3FF, n, p);
                p += size;
            } else if (cmd == 0x30 || cmd == 0x31) { // STROW, STCOL
                p += 16;
            } else if (cmd == 0x20) { // STMASK
                p += 4;
            } else if (cmd == 0x50 || cmd == 0x51) { // DIRECT, DIRECTHL
                p += (imm ? imm : 65536) * 16;
            } else if (cmd == 0x4A) { // MPG
                p += (num ? num : 256) * 8;
            } else if (cmd == 0x14 || cmd == 0x15 || cmd == 0x17) { // MSCAL, MSCALF, MSCNT
                finish();
            }
        }
    }
};

void read_chain(const unsigned char* chain, DecodedChain& dc)
{
    Decoder dec;
    dec.out = &dc;
    const auto read = [&](const unsigned char* from, int quads) {
        dc.check.add(from, (size_t)quads * 16);
        dec.codes(from, from + quads * 16);
    };
    const unsigned char* p = chain;
    port::sys_vector<const unsigned char*> stack;
    for (int guard = 0; guard < 4096; guard++) {
        uint64_t tag;
        memcpy(&tag, p, 8);
        int qwc = (int)(tag & 0xFFFF);
        int id = (int)((tag >> 28) & 7);
        dc.check.add(p, 16);
        dec.codes(p + 8, p + 16); // the tag's two VIF codes
        const unsigned char* body = p + 16;
        if (id == 1) { // cnt
            read(body, qwc);
            p = body + qwc * 16;
        } else if (id == 7) { // end
            read(body, qwc);
            break;
        } else if (id == 6) { // ret
            read(body, qwc);
            if (stack.empty()) break;
            p = stack.back();
            stack.pop_back();
        } else {
            // ref/refs/next/call/refe would hold an address; the character chains seen so far only use cnt, ret and
            // end.
            static bool logged = false;
            if (!logged) {
                logged = true;
                PORT_LOGW("renderer: a character model chain uses DMA tag id %d, which the port doesn't follow yet", id);
            }
            break;
        }
    }
    dec.finish();
    dc.ok = !dc.batches.empty();
}

// A morph target's block for one key chain, as the character VU1 program read it (its routine at 0x258, from the
// retail executable): a RET DMA tag whose qword count gives the block's size, then an unpack (V4-8, V4-16 or V4-32)
// of a count and that many deltas (x, y, z and, in w, the vertex's qword offset from the first vertex's position: three qwords a
// vertex). The program added delta / 32768 * weight * 12800 to each listed position before skinning; normals stay.
// The mesh holds the deltas times that but the weight.
const unsigned char* next_morph_block(const unsigned char* block)
{
    uint16_t qwc;
    memcpy(&qwc, block, 2);
    return block + (qwc + 1) * 16;
}

// Adds a block's deltas to moves: a mesh's rows for this morph of its n vertices, 4 floats each, rows rows from one vertex's to the next's.
void read_morph_block(const unsigned char* block, float* moves, int rows, int n)
{
    uint16_t qwc;
    memcpy(&qwc, block, 2);
    const unsigned char* end = block + (qwc + 1) * 16;
    // The VIF codes from the tag's two words on, up to the unpack: V4-32, V4-16 or V4-8, signed or not.
    const unsigned char* p = block + 8;
    uint32_t code = 0;
    for (; p + 4 <= end; p += 4) {
        code = rd32(p);
        int c = (code >> 24) & 0x7F;
        if (c >= 0x60) break;
        if (c == 0x14 || c == 0x15 || c == 0x17) {
            return; // a program call before any data: a target with no deltas for this key
        }
    }
    int cmd = (code >> 24) & 0x7F;
    if (p + 4 > end || ((cmd >> 2) & 3) != 3 || (cmd & 3) == 3) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            PORT_LOGW("renderer: a morph target block has VIF code %08x, which the port doesn't read", code);
        }
        return;
    }
    p += 4;
    const int bytes = 4 >> (cmd & 3); // per component: 32, 16 or 8 bits
    const bool unsignedData = (code & 0x4000) != 0;
    auto component = [&](const unsigned char* e, int c) -> int {
        if (bytes == 4) return (int)rd32(e + c * 4);
        if (bytes == 2) return unsignedData ? (int)(uint16_t)rd16(e + c * 2) : (int)rd16(e + c * 2);
        return unsignedData ? (int)e[c] : (int)(signed char)e[c];
    };
    const int stride = bytes * 4;
    int num = (code >> 16) & 0xFF;
    num = num ? num : 256;
    int count = component(p, 0);
    if (count > num - 1) count = num - 1;
    const float scale = 12800.0f / 32768.0f;
    for (int i = 0; i < count; i++) {
        const unsigned char* e = p + (i + 1) * stride;
        if (e + stride > end) break;
        int v = (component(e, 3) & 255) / 3;
        if (v >= n) continue;
        for (int c = 0; c < 3; c++) moves[v * rows * 4 + c] += component(e, c) * scale;
    }
}

// The chain's mesh: its batches' strips as triangles, one batch after another. The morph targets only go with a chain of
// one batch, whose vertices are what they number; targets is the first of morphs blocks, or null.
void make_mesh(DecodedChain& dc, const unsigned char* targets, int morphs)
{
    static port::sys_vector<SsxGfxMeshVertex> vertices;
    static port::sys_vector<uint32_t> indices;
    static port::sys_vector<float> moves;
    vertices.clear();
    indices.clear();
    moves.clear();
    for (const CharBatch& batch : dc.batches) {
        const uint32_t base = (uint32_t)vertices.size();
        for (const CharVertex& cv : batch.vertices) {
            vertices.push_back({cv.pos[0], cv.pos[1], cv.pos[2], (float)cv.slot, cv.normal[0], cv.normal[1], cv.normal[2],
                                (float)vertices.size(), cv.s, cv.t});
        }
        int first = 0;
        for (int len : batch.strips) {
            if (len >= 3 && first + len <= (int)batch.vertices.size()) {
                for (int k = 0; k + 2 < len; k++) {
                    for (int c = 0; c < 3; c++) indices.push_back(base + first + k + c);
                }
            }
            first += len;
        }
    }
    dc.ok = !indices.empty();
    if (!dc.ok) return;
    if (targets && morphs > 0 && dc.batches.size() == 1) {
        dc.morphs = morphs;
        moves.resize(vertices.size() * morphs * 4, 0.0f);
        for (int j = 0; j < morphs; j++, targets = next_morph_block(targets)) {
            dc.check.add(targets, (size_t)(next_morph_block(targets) - targets));
            read_morph_block(targets, &moves[j * 4], morphs, (int)vertices.size());
        }
    }
    dc.mesh.id = port::gfx::add_mesh(vertices.data(), (int)vertices.size(), indices.data(), (int)indices.size(),
                                     moves.data(), dc.morphs);
}

const DecodedChain* decode_chain(const unsigned char* chain, const unsigned char* targets = 0, int morphs = 0)
{
    bool decoded;
    DecodedChain& dc = g_chains.get(chain, decoded);
    if (decoded) return &dc;
    read_chain(chain, dc);
    if (dc.ok) make_mesh(dc, targets, morphs);
    return &dc;
}

// The same for a chain of the shadow level, which needs its points here too.
const DecodedChain* decode_shadow_chain(const unsigned char* chain)
{
    const DecodedChain* found = decode_chain(chain);
    if (!found->ok || !found->points.empty()) return found;
    DecodedChain& dc = const_cast<DecodedChain&>(*found);
    for (const CharBatch& batch : dc.batches) {
        int first = 0;
        for (int len : batch.strips) {
            const bool drawn = len >= 3 && first + len <= (int)batch.vertices.size();
            for (int k = 0; drawn && k < len; k++) {
                const CharVertex& cv = batch.vertices[first + k];
                BonePoint p = {{cv.pos[0], cv.pos[1], cv.pos[2]}, cv.slot};
                bool known = false;
                for (const BonePoint& q : dc.points) known = known || memcmp(&p, &q, sizeof(p)) == 0;
                if (!known) dc.points.push_back(p);
            }
            first += len;
        }
    }
    return found;
}

// Sets a width-bit field at shift in one draw-state word (retail's DrawCharModel_field).
inline void set_field(int& word, int shift, int width, int value)
{
    int mask = ((1 << width) - 1) << shift;
    word = (word & ~mask) | ((value << shift) & mask);
}

// The character VU1 program's lighting (draw type 6's image, the routine at 0x398, read from the retail executable):
// D_1150 scales the ten irradiance rows by 255 when InitCharMatrices uploads them, and each vertex's colour, alpha
// included, is that irradiance at the skinned normal clamped to 0..255 (MAX with 0, MINI with I = 255, FTOI0). The
// alpha is the irradiance's fourth channel: under HIGHLIGHT2 it is added to the colour, a sheen from the game's own
// lighting rather than a separate specular term.
// Queues one decoded chain with the track's matrices; light is where the irradiance is in the frame's rows, weights the
// morphs' weights. Returns what it queued, for the reflection pass: the same strips and the same lit colours at the
// sphere-map coordinates of the view-space normal. The program's reflection routine (0xB58) rewrites only each vertex's s
// and t, to 0.5 + (E * N * n).xy with E the rows of the view times the bias (0.5, -0.5) draw type 6 uploads at 915..917,
// and N the bone's rotation.
SsxGfxSkin draw_chain(cPS2GraphicsMan* gm, const DecodedChain& chain, const t4Matrix* matrices, const tMpfMatrixBlock& block,
                      const port::gfx::Rows& clip, uint32_t light, uint32_t weights, float alpha)
{
    SsxGfxSkin skin = {};
    skin.mesh = chain.mesh.id;
    skin.light = light;
    skin.sphere = SSX_GFX_NO_ROWS;
    skin.morphs = weights;
    skin.colour[0] = skin.colour[1] = skin.colour[2] = 1.0f;
    skin.colour[3] = alpha / 128.0f;
    skin.bone_count = block.Count > 0 ? (uint32_t)block.Count : 1;
    float* rows = port::gfx::add_rows((int)skin.bone_count * port::gfx::kBoneRows, &skin.bones);
    for (uint32_t i = 0; i < skin.bone_count; i++, rows += port::gfx::kBoneRows * 4) {
        // The batch's bones: to world (for the normals) and on to clip space.
        const float(*bone)[4] = matrices[block.Ids[i]].Matrix.M;
        const port::gfx::Rows toClip = port::gfx::multiply(port::gfx::load_rows(bone), clip);
        float m[4][4];
        for (int r = 0; r < 4; r++) _mm_storeu_ps(m[r], toClip.r[r]);
        port::gfx::bone_rows(rows, m, bone);
    }
    port::gfx::queue_skin(gm, true, skin);
    return skin;
}

} // namespace

int port::gfx::sort_key(cPS2GraphicsMan* gm, const t4Vector& v)
{
    if (gm->NetMatrixValid == 0) {
        gm->ComputeNetMatrix();
    }
    t4Vector c = gm->CurrentNetMatrix * v;
    float w = c.w * gm->SortZScale.w;
    if (w < 0.0f) w = 0.0f;
    if (w > gm->SortZScale.x) w = gm->SortZScale.x;
    return (int)w;
}

float port::gfx::stand_in_highlight(float nx, float ny, float nz)
{
    static const float key[3] = {0.35f, 0.80f, 0.48f};
    float len = sqrtf(nx * nx + ny * ny + nz * nz);
    float d = len > 0.0f ? (nx * key[0] + ny * key[1] + nz * key[2]) / len : 0.0f;
    if (d <= 0.0f) return 0.0f;
    float d2 = d * d, d4 = d2 * d2;
    return 24.0f * d4 * d4; // a small, tight highlight in raw GS units (128 = 1.0)
}

float port::gfx::stand_in_light(float nx, float ny, float nz)
{
    static const float key[3] = {0.35f, 0.80f, 0.48f}; // roughly from above and in front
    float len = sqrtf(nx * nx + ny * ny + nz * nz);
    float d = len > 0.0f ? (nx * key[0] + ny * key[1] + nz * key[2]) / len : 0.0f;
    if (d < 0.0f) d = 0.0f;
    // The game's character and level textures are stored at half their colour, and the GS modulate is
    // texture x colour / 128, so retail's lighting ran to twice 128 (the prelit world colours reach 248): this
    // stand-in does the same, 1.0 lit at 256 (clamped to the 255 a GS colour holds).
    float l = 0.62f + 0.48f * d;
    float c = 256.0f * l;
    return c > 255.0f ? 255.0f : c;
}

// Retail's DrawCharModel with the packets replaced by native draws: the same draw-state settings per material (the
// specular and alpha settings, the depth-sort reference for alpha materials), each track's key chain drawn with the
// track's matrices: plain materials (flag 1) their first key, morphed ones (0x100) every key with the morph targets
// whose weights are set (make_mesh), others nothing.
void cPS2GraphicsMan::DrawCharModel(const tMdfModelHeader* header, const char* data, float scale, bool flag,
                                    int unknown)
{
    (void)scale;
    (void)unknown;
    if (cRenderToggles::m_DisablePlayerStrips != 0) {
        return;
    }
    port::gfx::draw_tag = 1;
    PushDrawState();
    // InitCharMatrices: its packet (the irradiance and a microprogram call) has no native counterpart; it also set
    // the draw state's program bits.
    m_pCurrentDrawState->Unknown0[0] = (m_pCurrentDrawState->Unknown0[0] & ~0x3C0) | 0x180;
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    const tMdfMaterial* material = reinterpret_cast<const tMdfMaterial*>(header->mOffsetMaterialGroups + data);
    int refIndex = 0;
    const t4Matrix* matrices = BlendedMatrixBuffer;
    SetTexture(GetCharSpecID(material->EnvMap), 1);
    m_pCurrentDrawState->clampMode(3, 1);
    int sortRef = port::gfx::sort_key(this, *reinterpret_cast<const t4Vector*>(matrices->Matrix.M[3])) + 0x10;
    if (sortRef > 0x400) sortRef = 0x400;
    int specular = cRenderToggles::m_DisableCharacterSpecular == 0 ? 0x11 : 3;
    sDrawState* st = m_pCurrentDrawState;
    if (flag) {
        set_field(st->Unknown0[0], 20, 8, 0);
        set_field(st->Unknown0[1], 2, 5, 7);
        set_field(st->Unknown0[1], 7, 5, specular);
        set_field(st->Unknown0[1], 0, 2, 2);
        set_field(st->Unknown8, 10, 19, sortRef);
        set_field(st->Unknown0[1], 23, 2, 1);
        set_field(st->Unknown0[1], 20, 2, 0);
        set_field(st->Unknown0[1], 12, 8, 20);
    }
    // As retail: the morph targets are applied only when one weight is above 0.01; then the first target always
    // (with weight 0 when its weight is negative) and the others above 0.01.
    const float* weights = header->mpMorphWeights;
    const int numWeights = header->mNumMorphTargs;
    bool weighted = false;
    for (int j = 0; j < numWeights; j++) {
        if (weights[j] > 0.01f) {
            weighted = true;
            break;
        }
    }
    // What all of the model's chains share this frame.
    const port::gfx::ClipMap clipMap = port::gfx::clip_map(this);
    const port::gfx::Rows clip = port::gfx::load_rows(clipMap.m);
    uint32_t light, sphere, weightRows = SSX_GFX_NO_ROWS;
    memcpy(port::gfx::add_rows(10, &light), &mIrradiance, 10 * 4 * sizeof(float));
    {
        t4Matrix viewTurn = GetView();
        viewTurn.setOffset(t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
        const t4Vector x = viewTurn * t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
        const t4Vector y = viewTurn * t4Vector(0.0f, 1.0f, 0.0f, 0.0f);
        const t4Vector z = viewTurn * t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
        const float rows[8] = {0.5f * x.x, 0.5f * y.x, 0.5f * z.x, 0.5f, -0.5f * x.y, -0.5f * y.y, -0.5f * z.y, 0.5f};
        memcpy(port::gfx::add_rows(2, &sphere), rows, sizeof(rows));
    }
    if (weighted && !PORT_ENV_ONCE("SSX3AR_NO_MORPHS")) {
        const int count = (numWeights + 3) / 4 * 4;
        float* rows = port::gfx::add_rows(count / 4, &weightRows);
        for (int j = 0; j < count; j++) {
            const float w = j < numWeights ? weights[j] : 0.0f;
            rows[j] = w > 0.01f || (j == 0 && w > 0.0f) ? w : 0.0f;
        }
    }
    for (int i = 0; i < header->mNumMaterialGroups; i++, material++) {
        SetTextureFunction(material->TextureId, 3);
        SetTexture(material->TextureId, 0);
        st = m_pCurrentDrawState;
        float alpha = 128.0f;
        if (!flag) {
            if (material->Flags & 0x8000) {
                set_field(st->Unknown0[1], 2, 5, 5);
                set_field(st->Unknown0[0], 20, 8, (unsigned char)material->Alpha);
                set_field(st->Unknown0[1], 7, 5, 0xC);
                set_field(st->Unknown0[1], 0, 2, 2);
                set_field(st->Unknown8, 10, 19, sortRef);
                set_field(st->Unknown0[1], 23, 2, 1);
                set_field(st->Unknown0[1], 20, 2, 3);
                set_field(st->Unknown0[1], 12, 8, 92);
            } else {
                set_field(st->Unknown0[1], 2, 5, 1);
                set_field(st->Unknown0[0], 20, 8, 0);
                set_field(st->Unknown0[1], 7, 5, specular);
                set_field(st->Unknown0[1], 0, 2, 0);
                set_field(st->Unknown8, 10, 19, 0);
                set_field(st->Unknown0[1], 23, 2, 1);
                set_field(st->Unknown0[1], 20, 2, 0);
                set_field(st->Unknown0[1], 12, 8, 20);
            }
        }
        const tMdfTrack* tracks = material->Tracks;
        for (int t = 0; t < material->NumTracks; t++) {
            const tMdfTrack& track = tracks[t];
            const tMpfMatrixBlock& block = header->mpWeightRefs[refIndex + t];
            if (track.NumKeys <= 0) continue;
            // As retail: a plain material (flag 1) calls its track's first key chain; a morphed one (0x100) calls
            // every key chain of the track, with the morph targets when any weight is set (retail sent the keys in
            // pairs with their target blocks); a material with neither flag isn't drawn here.
            int keys = (material->Flags & 1) ? 1 : (material->Flags & 0x100) ? track.NumKeys : 0;
            for (int k = 0; k < keys; k++) {
                const unsigned char* chain =
                    ps2_ptr_cast<const unsigned char*>(track.Keys[k].Unknown0);
                const bool morphs = (material->Flags & 1) == 0;
                const DecodedChain* dc =
                    decode_chain(chain, morphs ? ps2_ptr_cast<const unsigned char*>(track.Keys[k].Unknown4) : 0, numWeights);
                if (dc->ok) {
                    SsxGfxSkin skin = draw_chain(this, *dc, matrices, block, clip, light,
                                                 dc->morphs > 0 ? weightRows : SSX_GFX_NO_ROWS, alpha);
                    // The reflection pass: the character VU1 program drew each strip again in the second context,
                    // with texture 1 (the character's specular map, GetCharSpecID) at reflection coordinates and the
                    // second context's blend (0x11: added by the frame's alpha, which the first pass wrote from the
                    // texture's alpha under HIGHLIGHT2; 0xC for see-through materials; 3, nothing, with the
                    // specular toggle off).
                    int blend2 = (m_pCurrentDrawState->Unknown0[1] >> 7) & 0x1F;
                    int specTex = m_pCurrentDrawState->m_textureState.m_texid[1];
                    if (blend2 != 3 && specTex >= 0 && !PORT_ENV_ONCE("SSX3AR_NO_CHAR_SPECULAR")) {
                        PushDrawState();
                        sDrawState* rs = m_pCurrentDrawState;
                        rs->m_textureState.m_texid[0] = specTex;
                        rs->m_textureState.m_texid[1] = -1;
                        rs->clampMode(3, 0);
                        rs->blendMode(blend2);
                        rs->depthMaskMode(1);
                        // Over the strips just drawn, at their depth (as the course's passes).
                        rs->depthTestMode(1);
                        rs->alphaTestMode(0);
                        port::gfx::overlay_next = true;
                        skin.sphere = sphere;
                        port::gfx::queue_skin(this, true, skin);
                        port::gfx::overlay_next = false;
                        PopDrawState();
                    }
                }
            }
        }
        refIndex += material->NumTracks;
    }
    port::gfx::draw_tag = 0;
    PopDrawState();
    m_pCurrentDrawState->clearUnknown0Bits6();
    m_pCurrentDrawState->clearUnknownC();
}

// Retail stored the shadow texture projection (cPlayerShadow's mTUVProjMat, scale and offset) in a packet for the
// VU1 shadow program. Natively the shadow is placed by DrawCharShadowModel itself (graphics_man_internal.h's
// ShadowSquare): the matrices as the decomp builds them don't map the rider into the texture (their product order
// differs from what the VU expected; bxshadow's CalculateShadowProjection isn't a full match upstream).
void cPS2GraphicsMan::SetShadowCharMatrices(const t4Matrix& matrix, const t4Vector& v1, const t4Vector& v2)
{
    (void)matrix;
    (void)v1;
    (void)v2;
    m_pCurrentDrawState->Unknown0[0] = (m_pCurrentDrawState->Unknown0[0] & ~0x3C0) | 0x1C0;
    m_pCurrentDrawState->UnknownC = m_pCurrentDrawState->UnknownC & 0xC0000000;
}

// The character drawn flat in shade into the locked shadow texture, as retail: an untextured state with the shade
// as the colour, each plain material's (flag 1) tracks skinned with their matrices. Natively the texture covers a
// square of the ground seen straight down (retail's light, sLightDir = (0, 0, -1)) around the skinned vertices with
// retail's 70 unit margin; the square is recorded for the texture so the ground pass can map into it.
// cAnimModel::rendershadow draws a rider's parts one call each, so the parts are kept until the texture is done
// (finish_shadow, from RestoreFrameLock): a square placed by one part alone can leave others hanging over its edge,
// where the ground pass then smears them.
namespace {
struct ShadowPart {
    const DecodedChain* chain;
    size_t firstBone;
    int bones;
    float shade[4];
};
port::sys_vector<ShadowPart> g_shadowParts;
port::sys_vector<t4Matrix> g_shadowBones;
} // namespace

void cPS2GraphicsMan::DrawCharShadowModel(const tMdfModelHeader* header, const char* data, const tARGB& shade)
{
    m_pCurrentDrawState->clampMode(3, 1);
    m_pCurrentDrawState->blendMode(1);
    m_pCurrentDrawState->m_textureState.m_texid[0] = -1;
    m_pCurrentDrawState->m_textureState.m_texid[1] = -1;
    const t4Matrix* matrices = BlendedMatrixBuffer;
    float rgba[4] = {shade.R * 128.0f, shade.G * 128.0f, shade.B * 128.0f, shade.A * 128.0f};
    const tMdfMaterial* material = reinterpret_cast<const tMdfMaterial*>(header->mOffsetMaterialGroups + data);
    int refIndex = 0;
    for (int i = 0; i < header->mNumMaterialGroups; i++, material++) {
        if (material->Flags & 1) {
            for (int t = 0; t < material->NumTracks; t++) {
                const tMdfTrack& track = material->Tracks[t];
                const tMpfMatrixBlock& block = header->mpWeightRefs[refIndex + t];
                if (track.NumKeys <= 0) continue;
                const DecodedChain* dc = decode_shadow_chain(
                    ps2_ptr_cast<const unsigned char*>(track.Keys[0].Unknown0));
                if (!dc->ok) continue;
                const int bones = block.Count > 0 ? block.Count : 1;
                g_shadowParts.push_back({dc, g_shadowBones.size(), bones, {rgba[0], rgba[1], rgba[2], rgba[3]}});
                for (int b = 0; b < bones; b++) g_shadowBones.push_back(matrices[block.Ids[b]]);
            }
        }
        refIndex += material->NumTracks;
    }
}

void port::gfx::finish_shadow(cPS2GraphicsMan* gm)
{
    if (g_shadowParts.empty()) return;
    __m128 low = _mm_set1_ps(1e30f), high = _mm_set1_ps(-1e30f);
    for (const ShadowPart& part : g_shadowParts) {
        for (const BonePoint& p : part.chain->points) {
            const t4Matrix& bone = g_shadowBones[part.firstBone + (p.slot < part.bones ? p.slot : 0)];
            const __m128 at = port::gfx::transform(port::gfx::load_rows(bone.Matrix.M), p.pos[0], p.pos[1], p.pos[2]);
            low = _mm_min_ps(low, at);
            high = _mm_max_ps(high, at);
        }
    }
    float lo[4], hi[4];
    _mm_storeu_ps(lo, low);
    _mm_storeu_ps(hi, high);
    const float spanX = hi[0] - lo[0], spanY = hi[1] - lo[1];
    port::gfx::ShadowSquare square;
    square.centreX = (lo[0] + hi[0]) * 0.5f;
    square.centreY = (lo[1] + hi[1]) * 0.5f;
    square.half = (spanX > spanY ? spanX : spanY) * 0.5f + 70.0f;
    square.low = lo[2];
    port::gfx::set_shadow_square(port::gfx::current_target(), square);
    // Straight down onto the square, all at one depth.
    const float scale = 1.0f / square.half;
    for (const ShadowPart& part : g_shadowParts) {
        SsxGfxSkin skin = {};
        skin.mesh = part.chain->mesh.id;
        skin.light = skin.sphere = skin.morphs = SSX_GFX_NO_ROWS;
        for (int c = 0; c < 4; c++) skin.colour[c] = part.shade[c] / 255.0f;
        skin.bone_count = (uint32_t)part.bones;
        float* rows = port::gfx::add_rows(part.bones * port::gfx::kBoneRows, &skin.bones);
        for (int b = 0; b < part.bones; b++, rows += port::gfx::kBoneRows * 4) {
            const float(*bone)[4] = g_shadowBones[part.firstBone + b].Matrix.M;
            float m[4][4] = {};
            for (int r = 0; r < 4; r++) {
                m[r][0] = bone[r][0] * scale;
                m[r][1] = bone[r][1] * scale;
            }
            m[3][0] = (bone[3][0] - square.centreX) * scale;
            m[3][1] = (bone[3][1] - square.centreY) * scale;
            m[3][3] = 1.0f;
            port::gfx::bone_rows(rows, m, bone);
        }
        port::gfx::queue_skin(gm, false, skin);
    }
    g_shadowParts.clear();
    g_shadowBones.clear();
}
