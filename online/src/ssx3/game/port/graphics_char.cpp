// Copied from SSX Universe's SSX 3 port (games/ssx3/port/game/graphics_char.cpp): changed only to run in SSX Online (// ONLINE:).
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
// Natively the chain is decoded once into plain vertex and strip arrays (cached by its address, checked each frame
// in case the memory is reused: chain_check.h), and each draw skins the vertices with those matrices on the CPU, maps
// them through the clip matrix as the VU1 programs did and queues triangle strips with the draw state retail set.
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
#include "port/chain_check.h"
#include "port/log.h"
#include "port/graphics_man_internal.h"

namespace ssx::online::ssx3::game {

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

struct DecodedChain {
    port::ChainCheck check; // what it was read from
    unsigned lastFrame = ~0u;
    unsigned chunks = 0; // ONLINE
    port::sys_vector<CharBatch> batches;
    bool ok = false;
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

const DecodedChain* decode_chain(const unsigned char* chain)
{
    bool decoded;
    DecodedChain& dc = g_chains.get(chain, decoded);
    if (decoded) return &dc;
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
    return &dc;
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
// Queues one decoded chain skinned with the track's matrices. With viewTurn set (the view's rotation), it queues the
// reflection pass instead: the same strips and the same lit colours at the sphere-map coordinates of the view-space
// normal. The program's reflection routine (0xB58) rewrites only each vertex's s and t, to 0.5 + (E * N * n).xy with
// E the rows of the view times the bias (0.5, -0.5) draw type 6 uploads at 915..917, and N the bone's rotation.
void draw_chain(cPS2GraphicsMan* gm, const DecodedChain& chain, const t4Matrix* matrices, const tMpfMatrixBlock& block,
                float alpha, const t4Matrix* viewTurn = 0)
{
    // One draw of many strips, as graphics_model.cpp's.
    static port::sys_vector<int> lengths;
    lengths.clear();
    int total = 0;
    for (const CharBatch& batch : chain.batches) {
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
    Vertex* v = port::gfx::queue_strips(gm, true, total, lengths.data(), (int)lengths.size());
    const port::gfx::ClipMap cm = port::gfx::clip_map(gm);
    const port::gfx::Rows clip = port::gfx::load_rows(cm.m);
    const float alphaScale = alpha / 128.0f;
    for (const CharBatch& batch : chain.batches) {
        // The batch's bones: to world (for the normals) and on to clip space.
        port::gfx::Rows bone[256], boneClip[256];
        const int bones = block.Count < 256 ? block.Count : 256;
        bool ready[256] = {};
        int first = 0;
        for (int len : batch.strips) {
            if (len < 3 || first + len > (int)batch.vertices.size()) {
                first += len;
                continue;
            }
            for (int i = 0; i < len; i++) {
                const CharVertex& cv = batch.vertices[first + i];
                const int slot = cv.slot < bones ? cv.slot : 0;
                if (!ready[slot]) {
                    ready[slot] = true;
                    bone[slot] = port::gfx::load_rows(matrices[block.Ids[slot]].Matrix.M);
                    boneClip[slot] = port::gfx::multiply(bone[slot], cm, clip);
                }
                _mm_storeu_ps(&v[i].x, port::gfx::transform(boneClip[slot], cv.pos[0], cv.pos[1], cv.pos[2]));
                const __m128 normal = port::gfx::rotate(bone[slot], cv.normal[0], cv.normal[1], cv.normal[2]);
                _mm_storeu_ps(&v[i].r, port::gfx::colour_lanes(
                                           port::gfx::irradiance_lanes(reinterpret_cast<const float (*)[4]>(&gm->mIrradiance), normal),
                                           255.0f));
                v[i].a *= alphaScale;
                if (viewTurn) {
                    float nf[4];
                    _mm_storeu_ps(nf, normal);
                    t4Vector vn = *viewTurn * t4Vector(nf[0], nf[1], nf[2], 0.0f);
                    v[i].s = 0.5f + 0.5f * vn.x;
                    v[i].t = 0.5f - 0.5f * vn.y;
                } else {
                    v[i].s = cv.s;
                    v[i].t = cv.t;
                }
            }
            v += len;
            first += len;
        }
    }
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

// A morph target's block for one key chain, as the character VU1 program read it (its routine at 0x258, from the
// retail executable): a RET DMA tag whose qword count gives the block's size, then an unpack (V4-8, V4-16 or V4-32)
// of a count and that many deltas (x, y, z and, in w, the vertex's qword offset from the first vertex's position: three qwords a
// vertex). The program added delta / 32768 * weight * 12800 to each listed position before skinning; normals stay.
const unsigned char* next_morph_block(const unsigned char* block)
{
    uint16_t qwc;
    memcpy(&qwc, block, 2);
    return block + (qwc + 1) * 16;
}

void apply_morph_block(const unsigned char* block, float weight, CharBatch& batch)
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
    const float scale = weight * 12800.0f / 32768.0f;
    const int n = (int)batch.vertices.size();
    for (int i = 0; i < count; i++) {
        const unsigned char* e = p + (i + 1) * stride;
        if (e + stride > end) break;
        int v = (component(e, 3) & 255) / 3;
        if (v >= n) continue;
        for (int c = 0; c < 3; c++) batch.vertices[v].pos[c] += component(e, c) * scale;
    }
}

// Retail's DrawCharModel with the packets replaced by native draws: the same draw-state settings per material (the
// specular and alpha settings, the depth-sort reference for alpha materials), each track's key chain drawn with the
// track's matrices: plain materials (flag 1) their first key, morphed ones (0x100) every key with the morph targets
// whose weights are set (apply_morph_block), others nothing.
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
    static DecodedChain morphed;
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
                const DecodedChain* dc = decode_chain(chain);
                if (dc->ok && weighted && (material->Flags & 1) == 0 && dc->batches.size() == 1 &&
                    !PORT_ENV_ONCE("SSX3AR_NO_MORPHS")) {
                    // Into the same buffers each time (no allocation per key per frame).
                    morphed.batches.resize(1);
                    morphed.batches[0].vertices.assign(dc->batches[0].vertices.begin(), dc->batches[0].vertices.end());
                    morphed.batches[0].strips.assign(dc->batches[0].strips.begin(), dc->batches[0].strips.end());
                    morphed.ok = true;
                    const unsigned char* target = ps2_ptr_cast<const unsigned char*>(track.Keys[k].Unknown4);
                    for (int j = 0; j < numWeights && target; j++, target = next_morph_block(target)) {
                        float w = weights[j];
                        if (j == 0) {
                            w = w < 0.0f ? 0.0f : w;
                        } else if (w <= 0.01f) {
                            continue;
                        }
                        apply_morph_block(target, w, morphed.batches[0]);
                    }
                    dc = &morphed;
                }
                if (dc->ok) {
                    draw_chain(this, *dc, matrices, block, alpha);
                    // The reflection pass: the character VU1 program drew each strip again in the second context,
                    // with texture 1 (the character's specular map, GetCharSpecID) at reflection coordinates and the
                    // second context's blend (0x11: added by the frame's alpha, which the first pass wrote from the
                    // texture's alpha under HIGHLIGHT2; 0xC for see-through materials; 3, nothing, with the
                    // specular toggle off).
                    int blend2 = (m_pCurrentDrawState->Unknown0[1] >> 7) & 0x1F;
                    int specTex = m_pCurrentDrawState->m_textureState.m_texid[1];
                    if (blend2 != 3 && specTex >= 0 && !PORT_ENV_ONCE("SSX3AR_NO_CHAR_SPECULAR")) {
                        t4Matrix viewTurn = GetView();
                        viewTurn.setOffset(t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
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
                        draw_chain(this, *dc, matrices, block, alpha, &viewTurn);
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
struct ShadowStrip {
    size_t first;
    int len;
    float shade[4];
};
port::sys_vector<t4Vector> g_shadowPoints;
port::sys_vector<ShadowStrip> g_shadowStrips;
} // namespace

void cPS2GraphicsMan::DrawCharShadowModel(const tMdfModelHeader* header, const char* data, const tARGB& shade)
{
    m_pCurrentDrawState->clampMode(3, 1);
    m_pCurrentDrawState->blendMode(1);
    m_pCurrentDrawState->m_textureState.m_texid[0] = -1;
    m_pCurrentDrawState->m_textureState.m_texid[1] = -1;
    const t4Matrix* matrices = BlendedMatrixBuffer;
    float rgba[4] = {shade.R * 128.0f, shade.G * 128.0f, shade.B * 128.0f, shade.A * 128.0f};
    port::sys_vector<t4Vector>& points = g_shadowPoints;
    const tMdfMaterial* material = reinterpret_cast<const tMdfMaterial*>(header->mOffsetMaterialGroups + data);
    int refIndex = 0;
    for (int i = 0; i < header->mNumMaterialGroups; i++, material++) {
        if (material->Flags & 1) {
            for (int t = 0; t < material->NumTracks; t++) {
                const tMdfTrack& track = material->Tracks[t];
                const tMpfMatrixBlock& block = header->mpWeightRefs[refIndex + t];
                if (track.NumKeys <= 0) continue;
                const DecodedChain* dc = decode_chain(
                    ps2_ptr_cast<const unsigned char*>(track.Keys[0].Unknown0));
                if (!dc->ok) continue;
                for (const CharBatch& batch : dc->batches) {
                    int first = 0;
                    for (int len : batch.strips) {
                        if (len >= 3 && first + len <= (int)batch.vertices.size()) {
                            g_shadowStrips.push_back({points.size(), len, {rgba[0], rgba[1], rgba[2], rgba[3]}});
                            for (int k = 0; k < len; k++) {
                                const CharVertex& cv = batch.vertices[first + k];
                                int slot = cv.slot < block.Count ? cv.slot : 0;
                                points.push_back(matrices[block.Ids[slot]] *
                                                 t4Vector(cv.pos[0], cv.pos[1], cv.pos[2], 1.0f));
                            }
                        }
                        first += len;
                    }
                }
            }
        }
        refIndex += material->NumTracks;
    }
}

void port::gfx::finish_shadow(cPS2GraphicsMan* gm)
{
    const port::sys_vector<t4Vector>& points = g_shadowPoints;
    if (points.empty()) return;
    float minX = points[0].x, maxX = minX, minY = points[0].y, maxY = minY;
    for (const t4Vector& p : points) {
        minX = p.x < minX ? p.x : minX;
        maxX = p.x > maxX ? p.x : maxX;
        minY = p.y < minY ? p.y : minY;
        maxY = p.y > maxY ? p.y : maxY;
    }
    const float spanX = maxX - minX, spanY = maxY - minY;
    port::gfx::ShadowSquare square;
    square.centreX = (minX + maxX) * 0.5f;
    square.centreY = (minY + maxY) * 0.5f;
    square.half = (spanX > spanY ? spanX : spanY) * 0.5f + 70.0f;
    port::gfx::set_shadow_square(port::gfx::current_target(), square);
    for (const ShadowStrip& strip : g_shadowStrips) {
        Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangleStrip, false, strip.len);
        for (int k = 0; k < strip.len; k++) {
            const t4Vector& p = points[strip.first + k];
            v[k].x = (p.x - square.centreX) / square.half;
            v[k].y = (p.y - square.centreY) / square.half;
            v[k].z = 0.5f;
            v[k].w = 1.0f;
            v[k].s = v[k].t = 0.0f;
            v[k].r = strip.shade[0];
            v[k].g = strip.shade[1];
            v[k].b = strip.shade[2];
            v[k].a = strip.shade[3];
        }
    }
    g_shadowPoints.clear();
    g_shadowStrips.clear();
}

} // namespace ssx::online::ssx3::game
