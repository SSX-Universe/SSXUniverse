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
// Natively the chain is decoded once into plain vertex and strip arrays (cached by its address, checked against its
// first bytes in case the memory is reused), and each draw skins the vertices with those matrices on the CPU, maps
// them through the clip matrix as the VU1 programs did and queues triangle strips with the draw state retail set.
// The vertex colours are the character's irradiance (SetIrradiance, which retail uploaded for the VU1 program) at the
// skinned normal; the specular highlight in the vertex alpha is still a stand-in (PORT TODO).
#include "common.h"
#include "render/ps2graphicsman.h"

#include <math.h>
#include <string.h>

#include <unordered_map>
#include <vector>

#include "animation/mdfarchive.h"
#include "render/mdfblendedmatrix.h"
#include "render/rendertoggles.h"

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
    std::vector<CharVertex> vertices;
    std::vector<int> strips; // lengths, in order
};

struct DecodedChain {
    unsigned char head[32]; // the chain's first bytes, to notice reused memory
    std::vector<CharBatch> batches;
    bool ok = false;
};

std::unordered_map<uintptr_t, DecodedChain> g_chains;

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
    uintptr_t key = (uintptr_t)chain;
    auto it = g_chains.find(key);
    if (it != g_chains.end() && memcmp(it->second.head, chain, sizeof(it->second.head)) == 0) {
        return &it->second;
    }
    DecodedChain& dc = g_chains[key];
    dc = DecodedChain();
    memcpy(dc.head, chain, sizeof(dc.head));
    Decoder dec;
    dec.out = &dc;
    const unsigned char* p = chain;
    std::vector<const unsigned char*> stack;
    for (int guard = 0; guard < 4096; guard++) {
        uint64_t tag;
        memcpy(&tag, p, 8);
        int qwc = (int)(tag & 0xFFFF);
        int id = (int)((tag >> 28) & 7);
        dec.codes(p + 8, p + 16); // the tag's two VIF codes
        const unsigned char* body = p + 16;
        if (id == 1) { // cnt
            dec.codes(body, body + qwc * 16);
            p = body + qwc * 16;
        } else if (id == 7) { // end
            dec.codes(body, body + qwc * 16);
            break;
        } else if (id == 6) { // ret
            dec.codes(body, body + qwc * 16);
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

// Queues one decoded chain skinned with the track's matrices.
void draw_chain(cPS2GraphicsMan* gm, const DecodedChain& chain, const t4Matrix* matrices, const tMpfMatrixBlock& block,
                float alpha)
{
    for (const CharBatch& batch : chain.batches) {
        int first = 0;
        for (int len : batch.strips) {
            if (len < 3 || first + len > (int)batch.vertices.size()) {
                first += len;
                continue;
            }
            Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangleStrip, true, len);
            const port::gfx::ClipMap cm = port::gfx::clip_map(gm);
            for (int i = 0; i < len; i++) {
                const CharVertex& cv = batch.vertices[first + i];
                int slot = cv.slot < block.Count ? cv.slot : 0;
                const t4Matrix& m = matrices[block.Ids[slot]];
                t4Vector p = m * t4Vector(cv.pos[0], cv.pos[1], cv.pos[2], 1.0f);
                port::gfx::clip_apply(cm, p, v[i]);
                t4Vector n = m * t4Vector(cv.normal[0], cv.normal[1], cv.normal[2], 0.0f);
                float e[4];
                port::gfx::irradiance_at(reinterpret_cast<const float (*)[4]>(&gm->mIrradiance), n, e);
                v[i].s = cv.s;
                v[i].t = cv.t;
                v[i].r = port::gfx::irradiance_colour(e[0]);
                v[i].g = port::gfx::irradiance_colour(e[1]);
                v[i].b = port::gfx::irradiance_colour(e[2]);
                // The materials use the GS's HIGHLIGHT2 texture function (colour = texture x vertex colour + vertex
                // alpha), so the vertex alpha is an added highlight, not an opacity: retail's VU1 lighting put a
                // specular term there. A stand-in from the same key light; alpha (always 128 now) scales it.
                v[i].a = port::gfx::stand_in_highlight(n.x, n.y, n.z) * (alpha / 128.0f);
            }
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

// Retail's DrawCharModel with the packets replaced by native draws: the same draw-state settings per material (the
// specular and alpha settings, the depth-sort reference for alpha materials), each track's key chain drawn with the
// track's matrices: plain materials (flag 1) their first key, morphed ones (0x100) every key in their base shape
// (the morph targets aren't applied yet, PORT TODO), others nothing.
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
            // every key chain of the track (in pairs with the morph targets when any weight is set; the targets
            // aren't applied natively yet, so the base shape); a material with neither flag isn't drawn here.
            int keys = (material->Flags & 1) ? 1 : (material->Flags & 0x100) ? track.NumKeys : 0;
            for (int k = 0; k < keys; k++) {
                const unsigned char* chain =
                    reinterpret_cast<const unsigned char*>((uintptr_t)(unsigned int)track.Keys[k].Unknown0);
                const DecodedChain* dc = decode_chain(chain);
                if (dc->ok) {
                    draw_chain(this, *dc, matrices, block, alpha);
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
static const float kRiderShadowHalf = 200.0f;

void cPS2GraphicsMan::DrawCharShadowModel(const tMdfModelHeader* header, const char* data, const tARGB& shade)
{
    m_pCurrentDrawState->clampMode(3, 1);
    m_pCurrentDrawState->blendMode(1);
    m_pCurrentDrawState->m_textureState.m_texid[0] = -1;
    m_pCurrentDrawState->m_textureState.m_texid[1] = -1;
    const t4Matrix* matrices = BlendedMatrixBuffer;
    float rgba[4] = {shade.R * 128.0f, shade.G * 128.0f, shade.B * 128.0f, shade.A * 128.0f};
    // The skinned strips first, for their extent.
    struct Strip {
        size_t first;
        int len;
    };
    std::vector<t4Vector> points;
    std::vector<Strip> strips;
    const tMdfMaterial* material = reinterpret_cast<const tMdfMaterial*>(header->mOffsetMaterialGroups + data);
    int refIndex = 0;
    for (int i = 0; i < header->mNumMaterialGroups; i++, material++) {
        if (material->Flags & 1) {
            for (int t = 0; t < material->NumTracks; t++) {
                const tMdfTrack& track = material->Tracks[t];
                const tMpfMatrixBlock& block = header->mpWeightRefs[refIndex + t];
                if (track.NumKeys <= 0) continue;
                const DecodedChain* dc = decode_chain(
                    reinterpret_cast<const unsigned char*>((uintptr_t)(unsigned int)track.Keys[0].Unknown0));
                if (!dc->ok) continue;
                for (const CharBatch& batch : dc->batches) {
                    int first = 0;
                    for (int len : batch.strips) {
                        if (len >= 3 && first + len <= (int)batch.vertices.size()) {
                            strips.push_back({points.size(), len});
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
    if (points.empty()) return;
    float minX = points[0].x, maxX = minX, minY = points[0].y, maxY = minY;
    for (const t4Vector& p : points) {
        minX = p.x < minX ? p.x : minX;
        maxX = p.x > maxX ? p.x : maxX;
        minY = p.y < minY ? p.y : minY;
        maxY = p.y > maxY ? p.y : maxY;
    }
    // cAnimModel::rendershadow draws a rider's parts into the texture one call each, so the square is placed by the
    // first part after the texture is cleared and kept for the others: large enough for the whole rider and board
    // (the parts measure up to about 190 units across) around that part, with retail's 70 unit margin.
    port::gfx::ShadowSquare square;
    if (!port::gfx::get_shadow_square(port::gfx::current_target(), square) || square.fresh) {
        float spanX = maxX - minX, spanY = maxY - minY;
        float half = (spanX > spanY ? spanX : spanY) * 0.5f + 70.0f;
        square.centreX = (minX + maxX) * 0.5f;
        square.centreY = (minY + maxY) * 0.5f;
        square.half = half > kRiderShadowHalf ? half : kRiderShadowHalf;
        square.fresh = false;
        port::gfx::set_shadow_square(port::gfx::current_target(), square);
    }
    for (const Strip& strip : strips) {
        Vertex* v = port::gfx::queue_draw(this, port::gfx::kTriangleStrip, false, strip.len);
        for (int k = 0; k < strip.len; k++) {
            const t4Vector& p = points[strip.first + k];
            v[k].x = (p.x - square.centreX) / square.half;
            v[k].y = (p.y - square.centreY) / square.half;
            v[k].z = 0.0f;
            v[k].w = 1.0f;
            v[k].s = v[k].t = 0.0f;
            v[k].r = rgba[0];
            v[k].g = rgba[1];
            v[k].b = rgba[2];
            v[k].a = rgba[3];
        }
    }
}

