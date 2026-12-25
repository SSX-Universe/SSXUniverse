// Riders, natively: cPS2GraphicsMan::DrawCharModel. After SSX 3's port/game/graphics_char.cpp, whose chains Tricky's
// match (checked against the disc's riders).
//
// A rider's part is a list of materials, each with tracks, each track with keys whose Packet points at a DMA chain in
// the model's data. The chain carries VIF UNPACKs into VU1 memory, one batch at a time, and the character program
// skins, lights and projects each batch and kicks it to the GS as triangle strips. Per batch:
//
//   UNPACK V4-32 at 0      a GIF tag (textured triangle strips: ST, RGBAQ, XYZ2) with the vertex count, then a qword
//                          {strips, matrix base, normal-matrix base, vertices}, then one qword per strip with its length
//   UNPACK V4-16           per vertex: s, t (4.12 fixed point), the VU address of its matrix and of its normal matrix
//   UNPACK V3-16 (masked)  per vertex: the normal (1.15 fixed point)
//   UNPACK V3-32 (masked)  per vertex: the position (scaled when the model was loaded, scaleTrackVertices)
//   MSCAL                  the batch is complete
//
// Before each track DrawCharModel uploaded the track's matrices (sendMatrices: UNPACK V4-32 at VU address 0x0E, four
// qwords each, the program making the normal matrices from them at 0x72, three each), so a vertex's matrix slot is
// (address - 0x0E) / 4, whatever its batch header's matrix base says (garbage in some batches).
//
// Natively a chain is decoded once into a mesh that stays with the host (cached by its address, checked each frame in
// case the memory is reused: chain_check.h). Each draw sends the track's bones mapped through the net matrix and the
// screen's scale and offset into clip space, and the graphics card skins the vertices (host/shaders/game_skin.hlsl).
//
// The program's lighting from InitCharMatrices' light rig is worked out by the graphics card at each skinned normal, as
// the closest quadratic of the rig the host's light rows hold (graphics_light.h).
//
// The rest from the program itself (disassembled from the player's executable, addresses in its microcode):
// - 0x358, the faces: a morph target holds a small move (1.15 fixed point) for each of the batch's vertices, which goes
//   on its position times the target's weight and DrawCharModel's scale, before the bones.
// - 0x1288, the shine: the batch's strips again in the GS's second context, with the environment texture (texture 1) at
//   s, t = the first two parts of the turned normal by the view's matrix transposed (WriteVu1ProgramSetup turns it so).
//   Nothing is added to them: the texture is clamped, so only normals to one side reflect any of it.
#include "graphics_char.h"

#include <string.h>

#include <utility>

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "render/ps2drawstate.h"

#include "../core/log.h"
#include "../core/sys_alloc.h"
#include "chain_check.h"
#include "graphics_light.h"
#include "graphics_record.h"

namespace port {
namespace gfx {
namespace {

struct CharVertex {
    float pos[3];
    float normal[3];
    float s, t;
    int slot; // the track's matrix slot
};

struct CharBatch {
    sys_vector<CharVertex> vertices;
    sys_vector<int> strips; // lengths, in order
};

// A mesh the host holds (add_mesh), let go of with this.
struct HostMesh {
    int id = -1;
    HostMesh() = default;
    HostMesh(HostMesh&& other) noexcept : id(other.id) { other.id = -1; }
    HostMesh& operator=(HostMesh&& other) noexcept
    {
        std::swap(id, other.id);
        return *this;
    }
    ~HostMesh()
    {
        if (id >= 0) remove_mesh(id);
    }
};

struct DecodedChain {
    int morphs = 0;    // the mesh's morph targets
    bool shine = false; // the chain runs the program's second pass
    ChainCheck check; // what it was read from
    unsigned lastFrame = ~0u;
    sys_vector<CharBatch> batches;
    bool ok = false;
    HostMesh mesh;
};

ChainCache<DecodedChain> g_chains;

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

// Where sendMatrices unpacks the track's matrices (UNPACK V4-32 at 0x0E).
const int kMatrixUploadBase = 0x0E;

// Where a chain starts the second pass: the jump at 0x30 of the microcode, to 0x1288.
const int kShineProgram = 0x30;
// Where a morph target's moves are unpacked in the batch's buffer.
const int kMorphUploadBase = 182;

struct Decoder {
    DecodedChain* out;
    CharBatch cur;
    bool started = false;

    void finish()
    {
        if (started && !cur.vertices.empty()) out->batches.push_back(std::move(cur));
        cur = CharBatch();
        started = false;
    }

    void unpack(int vn, int vl, int addr, int num, const unsigned char* d)
    {
        if (vn == 3 && vl == 0 && addr == 0) { // the batch header
            finish();
            started = true;
            const int strips = (int)rd32(d + 16);
            const int expected = (int)rd32(d + 28);
            for (int i = 0; i < strips && 2 + i < num; i++) cur.strips.push_back((int)rd32(d + 32 + i * 16));
            cur.vertices.resize(expected > 0 && expected < 4096 ? expected : 0);
            return;
        }
        if (!started) return;
        const int n = num < (int)cur.vertices.size() ? num : (int)cur.vertices.size();
        if (vn == 3 && vl == 1) { // V4-16: s, t, matrix address, normal-matrix address
            for (int i = 0; i < n; i++) {
                const unsigned char* e = d + i * 8;
                cur.vertices[i].s = rd16(e) * (1.0f / 4096.0f);
                cur.vertices[i].t = rd16(e + 2) * (1.0f / 4096.0f);
                const int slot = (rd16(e + 4) - kMatrixUploadBase) / 4;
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
        } else if (vn == 3 && vl == 0) { // V4-32 after the header: the shadow model's vertices
            // The shadow model (DrawCharShadowModel) carries only what a flat silhouette needs: per vertex the position
            // and, in w, the VU address of its matrix, as in the V4-16 unpack (SSX 3's shadow level is the same).
            for (int i = 0; i < n; i++) {
                const unsigned char* e = d + i * 16;
                for (int k = 0; k < 3; k++) cur.vertices[i].pos[k] = rdf(e + k * 4);
                const int slot = ((int)rd32(e + 12) - kMatrixUploadBase) / 4;
                cur.vertices[i].slot = slot < 0 ? 0 : slot;
            }
        }
    }

    // VIF codes in [p, end).
    void codes(const unsigned char* p, const unsigned char* end)
    {
        while (p + 4 <= end) {
            const uint32_t code = rd32(p);
            p += 4;
            const int cmd = (code >> 24) & 0x7F;
            const int num = (code >> 16) & 0xFF;
            const int imm = code & 0xFFFF;
            if (cmd >= 0x60) {
                const int vn = (cmd >> 2) & 3, vl = cmd & 3;
                const int n = num ? num : 256;
                const int size = (unpack_size(vn, vl) * n + 3) & ~3;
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
                if (cmd != 0x17 && imm * 8 == kShineProgram) out->shine = true;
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
    for (int guard = 0; guard < 4096; guard++) {
        uint64_t tag;
        memcpy(&tag, p, 8);
        const int qwc = (int)(tag & 0xFFFF);
        const int id = (int)((tag >> 28) & 7);
        dc.check.add(p, 16);
        dec.codes(p + 8, p + 16); // the tag's two VIF codes
        const unsigned char* body = p + 16;
        if (id == 1) { // cnt
            read(body, qwc);
            p = body + qwc * 16;
        } else if (id == 7 || id == 6) { // end, ret
            read(body, qwc);
            break;
        } else {
            static bool logged = false;
            if (!logged) {
                logged = true;
                PORT_LOGW("graphics: a rider's chain uses DMA tag id %d, which the port doesn't follow yet", id);
            }
            break;
        }
    }
    dec.finish();
    dc.ok = !dc.batches.empty();
}

// Adds a morph target's moves to moves: the mesh's rows of 4 floats, `rows` of them from one vertex's to the next's.
void read_morph_target(const unsigned char* target, int size, float* moves, int rows, int vertices)
{
    const unsigned char* const end = target + size;
    for (const unsigned char* p = target + 8; p + 4 <= end; p += 4) { // from the tag's VIF codes on
        const uint32_t code = rd32(p);
        const int cmd = (code >> 24) & 0x7F;
        if (cmd < 0x60 || (int)(code & 0x3FF) != kMorphUploadBase) continue;
        const int vn = (cmd >> 2) & 3, vl = cmd & 3;
        if (vn < 2 || vl == 3) break;
        const int stride = unpack_size(vn, vl);
        const int num = (code >> 16) & 0xFF ? (code >> 16) & 0xFF : 256;
        const unsigned char* e = p + 4;
        for (int i = 0; i < num && i < vertices && e + stride <= end; i++, e += stride) {
            for (int c = 0; c < 3; c++) {
                const int v = vl == 0 ? (int)rd32(e + c * 4) : vl == 1 ? rd16(e + c * 2) : (signed char)e[c];
                moves[i * rows * 4 + c] = v * (1.0f / 32768.0f);
            }
        }
        return;
    }
    static bool logged = false;
    if (!logged) {
        logged = true;
        PORT_LOGW("graphics: a morph target has no moves that the port can read");
    }
}

// The chain's mesh: its batches' strips as triangles, one batch after another. Morph targets number the vertices of one
// batch, so they only go with a chain of one.
void make_mesh(DecodedChain& dc, const CharMorphs* morphs)
{
    static sys_vector<SsxGfxMeshVertex> vertices;
    static sys_vector<uint32_t> indices;
    vertices.clear();
    indices.clear();
    for (const CharBatch& batch : dc.batches) {
        const uint32_t base = (uint32_t)vertices.size();
        for (const CharVertex& cv : batch.vertices) {
            vertices.push_back({cv.pos[0], cv.pos[1], cv.pos[2], (float)cv.slot, cv.normal[0], cv.normal[1],
                                cv.normal[2], (float)vertices.size(), cv.s, cv.t});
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
    if (dc.ok) {
        static sys_vector<float> moves;
        moves.clear();
        if (morphs && morphs->count > 0 && morphs->size > 0 && dc.batches.size() == 1) {
            dc.morphs = morphs->count;
            moves.resize(vertices.size() * dc.morphs * 4, 0.0f);
            for (int j = 0; j < dc.morphs; j++) {
                const unsigned char* target = morphs->targets + j * morphs->size;
                dc.check.add(target, (size_t)morphs->size);
                read_morph_target(target, morphs->size, &moves[j * 4], dc.morphs, (int)vertices.size());
            }
        }
        dc.mesh.id = add_mesh(vertices.data(), (int)vertices.size(), indices.data(), (int)indices.size(), moves.data(),
                              dc.morphs);
        dc.ok = dc.mesh.id >= 0;
    }
}

const DecodedChain* decode_chain(const unsigned char* chain, const CharMorphs* morphs)
{
    bool decoded;
    DecodedChain& dc = g_chains.get(chain, decoded);
    if (decoded) return &dc;
    read_chain(chain, dc);
    if (dc.ok) make_mesh(dc, morphs);
    return &dc;
}

// The map from what the net matrix gives (c) to the host's clip space, as the character program and the GS did it: x
// and y to GS pixels by the screen's scale and offset, then around the window centre (2048, 2048) to the frame, and z
// on the GS's 24-bit scale, larger nearer, turned round (graphics_record.cpp's strip does the same to each corner).
void screen_map(const CharView& v, float m[4][4])
{
    memset(m, 0, sizeof(float) * 16);
    // Where the draws go now, not the view's own size: the frame is the screen widened to the display's shape.
    (void)v.width;
    (void)v.height;
    int tw, th;
    current_size(&tw, &th);
    const float w = (float)tw, h = (float)th;
    const float baseX = 2048.0f - w / 2.0f, baseY = 2048.0f - h / 2.0f;
    const t4Vector& ss = *v.screenScale;
    const t4Vector& so = *v.screenOffset;
    m[0][0] = ss.x() * 2.0f / w;
    m[3][0] = (so.x() - baseX) * 2.0f / w - 1.0f;
    m[1][1] = -ss.y() * 2.0f / h;
    m[3][1] = 1.0f - (so.y() - baseY) * 2.0f / h;
    m[2][2] = -ss.z() / 16777216.0f;
    m[3][2] = 1.0f - so.z() / 16777216.0f;
    m[3][3] = 1.0f;
}

void load(const t4Matrix& a, float m[4][4])
{
    for (int r = 0; r < 4; r++) {
        m[r][0] = a.Rows[r].Vector.X;
        m[r][1] = a.Rows[r].Vector.Y;
        m[r][2] = a.Rows[r].Vector.Z;
        m[r][3] = a.Rows[r].Vector.W;
    }
}

// out = a then b, row vectors.
void multiply(const float a[4][4], const float b[4][4], float out[4][4])
{
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + a[r][3] * b[3][c];
        }
    }
}

const int kBoneRows = 7; // SsxGfxSkin::bones

} // namespace

void draw_char_chain(const unsigned char* chain, const t4Matrix* const* bones, int boneCount, const CharView& view,
                     const tPS2DrawState& state, bool textured, const CharMorphs* morphs)
{
    if (!chain || boneCount <= 0) return;
    const DecodedChain* dc = decode_chain(chain, morphs);
    if (!dc->ok) return;
    float net[4][4], screen[4][4], netScreen[4][4];
    load(*view.net, net);
    screen_map(view, screen);
    multiply(net, screen, netScreen);

    SsxGfxSkin skin = {};
    skin.mesh = dc->mesh.id;
    skin.light = SSX_GFX_NO_ROWS;
    if (!view.flatColour && view.lightDirections && view.lightColours) {
        float light[10][4];
        light_rows(light_rig(*view.lightDirections, *view.lightColours), light);
        memcpy(add_rows(10, &skin.light), light, sizeof(light));
    }
    skin.sphere = SSX_GFX_NO_ROWS;
    skin.morphs = SSX_GFX_NO_ROWS;
    if (dc->morphs > 0 && morphs && morphs->weights) {
        const int count = (dc->morphs + 3) / 4 * 4;
        float* rows = add_rows(count / 4, &skin.morphs);
        for (int j = 0; j < count; j++) {
            const float w = j < dc->morphs ? morphs->weights[j] : 0.0f;
            rows[j] = j == 0 || w > 0.01f ? w * morphs->scale : 0.0f; // as DrawCharModel sent them
        }
    }
    // The light, or without one the brightest colour the program gave (twice full, as the draws count 128 as 1.0); alpha
    // full.
    skin.colour[0] = skin.colour[1] = skin.colour[2] = 1.0f;
    skin.colour[3] = 128.0f / 255.0f;
    if (view.flatColour) {
        for (int c = 0; c < 4; c++) skin.colour[c] = view.flatColour[c] / 255.0f;
    }
    skin.bone_count = (uint32_t)boneCount;
    float* rows = add_rows(boneCount * kBoneRows, &skin.bones);
    for (int b = 0; b < boneCount; b++, rows += kBoneRows * 4) {
        float bone[4][4], toClip[4][4];
        load(*bones[b], bone);
        multiply(bone, netScreen, toClip);
        memcpy(rows, toClip, sizeof(toClip));
        for (int r = 0; r < 3; r++) { // the turn of its normals
            rows[16 + r * 4 + 0] = bone[r][0];
            rows[16 + r * 4 + 1] = bone[r][1];
            rows[16 + r * 4 + 2] = bone[r][2];
            rows[16 + r * 4 + 3] = 0.0f;
        }
    }
    skin_draw(state, textured, skin);
    if (!view.reflect || !dc->shine || state.Texture1 < 0 || state.FixAlpha1 == 0) return; // both its blends are by FixAlpha1
    // The GS's second context, over the strips just drawn.
    tPS2DrawState s = state;
    s.Texture0 = state.Texture1;
    s.Texture1 = -1;
    s.TextureClamp0 = state.TextureClamp1;
    s.BlendMode0 = state.BlendMode1;
    s.FixAlpha0 = state.FixAlpha1;
    s.AlphaTest = 0;
    s.DepthTest = 1;
    s.DepthMask = 1;
    float* sphere = add_rows(2, &skin.sphere);
    for (int r = 0; r < 2; r++) {
        const t4Vector& row = view.reflect->Rows[r];
        sphere[r * 4 + 0] = row.x();
        sphere[r * 4 + 1] = row.y();
        sphere[r * 4 + 2] = row.z();
        sphere[r * 4 + 3] = 0.0f;
    }
    skin_draw(s, true, skin, &state);
}

} // namespace gfx
} // namespace port
