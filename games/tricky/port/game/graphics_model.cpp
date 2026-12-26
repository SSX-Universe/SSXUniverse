// Models, natively: what cPS2GraphicsMan::RenderModel drew through VU1 program 5 (graphics_man.cpp calls
// draw_model_context for each of a mesh's contexts). After SSX 3's port/game/graphics_model.cpp.
//
// A context's data (tMeshQuadContext::Data) is part of the model file, laid out as VIF codes for VU1 memory: one or
// more batches, each
//
//   UNPACK V4-32, 2 qwords   a GIF tag (textured, blended, Gouraud triangle strips: ST, RGBAQ, XYZ2) whose NLOOP is the
//                            vertex count, then {strips, 0, vertices, 0}
//   UNPACK V2-8              one {length * 3, 0} per strip (3 qwords of VU1 memory a vertex)
//   UNPACK V2-16 (masked)    per vertex: s, t (4.12 fixed point; the row fills in q = 1)
//   UNPACK V3-16 (masked)    per vertex: the normal (/32767), into the vertex's colour slot, which the program lit
//   UNPACK V3-16 (masked)    per vertex: the position, as a fraction of the model's scale (/32767)
//
// Each vertex has three qwords of VU1 memory in the GIF tag's order (ST, RGBAQ, XYZ2), so what a V3-16 block holds is
// told by its address against the texture coordinates': one on is the normal, two on the position.
// with STCYCL, STMOD, STROW and STMASK codes between, and a code that started the program at the end. Natively each
// context is read once (cached by its address, checked against its first words in case the memory is reused) into a mesh
// that stays with the host, and each draw sends only the matrix: the mesh matrix RenderModel built, the view and
// projection and the screen's scale and offset (cPS2GraphicsMan::ProjectToScreen's map). The graphics card moves the
// vertices and does the program's lighting from the normals with the light rig RenderModel was given
// (graphics_light.h). It is most of what a course is made of: worked out here, vertex by vertex, it took half of the time
// a frame took. Only a model partly at the camera or past the far end is still (box_seen), where the GS did other than a
// graphics card does.
#include "graphics_model.h"

#include <math.h>
#include <string.h>

#include <unordered_map>
#include <vector>

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "math/vector2.h"
#include "render/ps2drawstate.h"

#include "../core/log.h"
#include "../core/sys_alloc.h"
#include "graphics_light.h"
#include "graphics_mesh.h"
#include "graphics_record.h"

namespace port {
namespace gfx {
namespace {

struct ModelVertex {
    int16_t pos[3];
    int16_t st[2];
    int16_t normal[3];
};

struct Batch {
    std::vector<ModelVertex> vertices;
    std::vector<int> strips; // vertex counts
};

struct Context {
    uint32_t check[4]; // the data's first words, to see that the memory still holds the same context
    std::vector<Batch> batches;
    t4Vector middle;         // of its vertices, as fractions of the model's scale
    float low[3], high[3];   // the box around them
    HostMesh mesh;
    unsigned lastFrame = 0;
};

// Never taken down: at the end its meshes would be handed to a recorder that may be gone already.
std::unordered_map<const void*, Context>& g_contexts = *new std::unordered_map<const void*, Context>;

// Now and then, lets go of what hasn't been drawn for a while: a course left behind.
void sweep_contexts()
{
    const unsigned kEvery = 600; // frames
    static unsigned swept = 0;
    const unsigned frame = frame_count();
    if (frame - swept < kEvery) return;
    swept = frame;
    for (auto it = g_contexts.begin(); it != g_contexts.end();) {
        it = frame - it->second.lastFrame > kEvery * 6 ? g_contexts.erase(it) : std::next(it);
    }
}

// The context's batches' strips as triangles, for the host.
void make_mesh(Context& c)
{
    static sys_vector<SsxGfxMeshVertex> vertices;
    static sys_vector<uint32_t> indices;
    vertices.clear();
    indices.clear();
    for (const Batch& batch : c.batches) {
        uint32_t first = (uint32_t)vertices.size();
        for (const ModelVertex& v : batch.vertices) {
            SsxGfxMeshVertex o = {};
            o.x = v.pos[0] * (1.0f / 32767.0f);
            o.y = v.pos[1] * (1.0f / 32767.0f);
            o.z = v.pos[2] * (1.0f / 32767.0f);
            o.nx = v.normal[0];
            o.ny = v.normal[1];
            o.nz = v.normal[2];
            o.index = (float)vertices.size();
            o.u = v.st[0] * (1.0f / 4096.0f);
            o.v = v.st[1] * (1.0f / 4096.0f);
            vertices.push_back(o);
        }
        for (int length : batch.strips) {
            for (int i = 2; i < length; i++) { // every other triangle turned round
                const uint32_t a = first + i - 2, b = first + i - 1;
                indices.push_back(i & 1 ? b : a);
                indices.push_back(i & 1 ? a : b);
                indices.push_back(first + i);
            }
            first += length;
        }
    }
    c.mesh.id = add_mesh(vertices.data(), (int)vertices.size(), indices.data(), (int)indices.size());
}

// Reads count vectors of n 16-bit fields from p into the field at offset of each vertex.
template <int N>
void read16(const uint32_t* p, int count, std::vector<ModelVertex>& vertices, int16_t (ModelVertex::*field)[N])
{
    if ((int)vertices.size() < count) vertices.resize(count);
    const int16_t* s = reinterpret_cast<const int16_t*>(p);
    for (int i = 0; i < count; i++) {
        for (int k = 0; k < N; k++) (vertices[i].*field)[k] = s[i * N + k];
    }
}

// Reads the VIF codes of one block of a context's data, tag and all, into batch (the last one of out, or none yet).
bool decode_block(const uint32_t* w, Context& out, uint32_t& stAddress)
{
    const uint32_t qwc = w[0] & 0xFFFF;
    const size_t words = 4 + (size_t)qwc * 4;
    Batch* batch = out.batches.empty() ? nullptr : &out.batches.back();
    size_t k = 2; // after the DMA tag
    while (k < words) {
        const uint32_t code = w[k++];
        const int cmd = (code >> 24) & 0x7F;
        const uint32_t num = (code >> 16) & 0xFF;
        if (cmd >= 0x60) { // UNPACK
            const int vn = (cmd >> 2) & 3, vl = cmd & 3;
            const uint32_t count = num ? num : 256;
            const size_t size = ((size_t)count * (vn + 1) * (32 >> vl) + 31) / 32;
            if (k + size > words) return false;
            const uint32_t* data = w + k;
            const int format = cmd & 0x0F; // vn and vl
            if (format == 0x0C && count == 2) { // V4-32: the GIF tag and the batch's counts
                out.batches.emplace_back();
                batch = &out.batches.back();
                batch->vertices.resize(data[0] & 0x7FFF);
            } else if (batch && format == 0x06) { // V2-8: the strips
                const uint8_t* b = reinterpret_cast<const uint8_t*>(data);
                for (uint32_t i = 0; i < count; i++) batch->strips.push_back(b[i * 2] / 3);
            } else if (batch && format == 0x05) { // V2-16: s and t
                read16<2>(data, (int)count, batch->vertices, &ModelVertex::st);
                stAddress = code & 0x3FF;
            } else if (batch && format == 0x09) { // V3-16: the normals or the positions, by where they go
                const uint32_t slot = (code & 0x3FF) - stAddress;
                if (slot == 1) read16<3>(data, (int)count, batch->vertices, &ModelVertex::normal);
                else if (slot == 2) read16<3>(data, (int)count, batch->vertices, &ModelVertex::pos);
            }
            k += size;
        } else if (cmd == 0x30 || cmd == 0x31) { // STROW, STCOL
            k += 4;
        } else if (cmd == 0x20) { // STMASK
            k += 1;
        } else if (cmd == 0x4A) { // MPG
            k += (size_t)(num ? num : 256) * 2;
        } else if (cmd == 0x50 || cmd == 0x51) { // DIRECT: not in model data
            return false;
        }
        // Everything else is the one word.
    }
    return true;
}

// Reads a context's batches; false when the data isn't laid out as above. Most contexts are one block (FlattenChain in
// render/dmautil.cpp), but a model whose texture scrolls keeps several (PackChainCntBlocks), with a reference between
// them to the scroll, which RenderModel gives us (draw_model_context's uvOffset).
bool decode(const uint32_t* w, Context& out)
{
    uint32_t stAddress = 0; // where the batch's texture coordinates went in VU1 memory
    for (bool last = false; !last;) {
        const int id = (w[0] >> 28) & 7; // the DMA tag's
        const uint32_t qwc = w[0] & 0xFFFF;
        if (id == 3) { // REF: the scroll's quadword
            w += 4;
            continue;
        }
        if (id != 1 && id != 6) return false; // CNT, RET
        if (!decode_block(w, out, stAddress)) return false;
        last = id == 6;
        w += 4 + (size_t)qwc * 4;
    }
    for (const Batch& b : out.batches) {
        int total = 0;
        for (int n : b.strips) total += n;
        if (total > (int)b.vertices.size()) return false;
    }
    return !out.batches.empty();
}

Context* context_of(const char* data)
{
    sweep_contexts();
    const uint32_t* w = reinterpret_cast<const uint32_t*>(data);
    auto it = g_contexts.find(data);
    if (it != g_contexts.end() && memcmp(it->second.check, w, sizeof it->second.check) == 0) {
        it->second.lastFrame = frame_count();
        return &it->second;
    }
    Context c;
    memcpy(c.check, w, sizeof c.check);
    if (!decode(w, c)) {
        static int noted;
        if (noted++ < 8) PORT_LOGW("graphics: a model context (%08X %08X) isn't laid out as expected", w[0], w[2]);
        c.batches.clear();
    }
    float* low = c.low;
    float* high = c.high;
    for (int a = 0; a < 3; a++) low[a] = 1.0f, high[a] = -1.0f;
    for (const Batch& b : c.batches) {
        for (const ModelVertex& v : b.vertices) {
            for (int a = 0; a < 3; a++) {
                low[a] = fminf(low[a], v.pos[a] * (1.0f / 32767.0f));
                high[a] = fmaxf(high[a], v.pos[a] * (1.0f / 32767.0f));
            }
        }
    }
    c.middle = t4Vector((low[0] + high[0]) * 0.5f, (low[1] + high[1]) * 0.5f, (low[2] + high[2]) * 0.5f, 1.0f);
    c.lastFrame = frame_count();
    return &(g_contexts[data] = std::move(c));
}

// One vertex as the program made it: ProjectToScreen's map before the divide (pixels around 2048, here in 16ths, and
// z-buffer units) and the lighting at the normal turned into the world (graphics_light.h); without a rig, the
// brightest it gave.
HomogeneousVertex lit_corner(const ModelVertex& v, const t4Matrix& toClip, const t4Vector& screenScale,
                             const t4Vector& screenOffset, float du, float dv, const t4Matrix& toWorld,
                             const LightRig* rig)
{
    const t4Vector p(v.pos[0] * (1.0f / 32767.0f), v.pos[1] * (1.0f / 32767.0f), v.pos[2] * (1.0f / 32767.0f), 1.0f);
    const t4Vector c = toClip * p;
    HomogeneousVertex o = {};
    o.x = 16.0f * (c.x() * screenScale.x() + c.w() * screenOffset.x());
    o.y = 16.0f * (c.y() * screenScale.y() + c.w() * screenOffset.y());
    o.z = c.z() * screenScale.z() + c.w() * screenOffset.z();
    o.w = c.w();
    o.u = v.st[0] * (1.0f / 4096.0f) + du;
    o.v = v.st[1] * (1.0f / 4096.0f) + dv;
    if (rig) {
        float n[3];
        for (int a = 0; a < 3; a++) {
            n[a] = v.normal[0] * (&toWorld.Rows[0].Vector.X)[a] + v.normal[1] * (&toWorld.Rows[1].Vector.X)[a] +
                   v.normal[2] * (&toWorld.Rows[2].Vector.X)[a];
        }
        const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len > 0.0f) {
            for (int a = 0; a < 3; a++) n[a] /= len;
        }
        light_colour(*rig, n, o.rgba);
    } else {
        o.rgba[0] = o.rgba[1] = o.rgba[2] = 0xFF;
    }
    o.rgba[3] = 0x80;
    return o;
}

bool g_extend_title = false;

bool whole_texture(const std::vector<HomogeneousVertex>& corners)
{
    for (const HomogeneousVertex& c : corners) {
        if ((fabsf(c.u) > 0.01f && fabsf(c.u - 1.0f) > 0.01f) || (fabsf(c.v) > 0.01f && fabsf(c.v - 1.0f) > 0.01f)) return false;
    }
    return true;
}

// extend_title_picture for one strip: nothing unless it is a square with a whole texture on it that covers a good part
// of the screen and ends short of the frame's side. The new square lies in the old one's plane, so it stays with it as
// the doors open and the camera moves.
void extend_strip(const tPS2DrawState& state, const std::vector<HomogeneousVertex>& corners)
{
    int width, height;
    current_size(&width, &height);
    if (!whole_texture(corners)) return;
    int index[2][2] = {{-1, -1}, {-1, -1}}; // the corners, by u and v
    for (int i = 0; i < 4; i++) {
        const HomogeneousVertex& c = corners[i];
        if (c.w <= 0.0f) return;
        index[c.u > 0.5f][c.v > 0.5f] = i;
    }
    for (int u = 0; u < 2; u++) {
        if (index[u][0] < 0 || index[u][1] < 0) return;
    }
    const auto x = [&](int i) { return corners[i].x / corners[i].w / 16.0f - 2048.0f; };
    const auto middle = [&](int u) { return (x(index[u][0]) + x(index[u][1])) * 0.5f; };
    const float span = middle(1) - middle(0);
    if (fabsf(span) < 256.0f) return;
    const int outer = fabsf(middle(0)) > fabsf(middle(1)) ? 0 : 1;
    const float side = middle(outer) < 0.0f ? -1.0f : 1.0f;
    const float reach = fminf(fabsf(x(index[outer][0])), fabsf(x(index[outer][1])));
    const float gap = (float)width * 0.5f + 4.0f - reach;
    if (gap <= 0.0f || reach < 256.0f || side * middle(outer) < 0.0f) return;
    const float t = gap / fabsf(span) * 1.25f; // a little more, as the square may recede
    const float du = t < 0.15f ? t : 0.15f;    // no more of the picture than has no rider on it
    std::vector<HomogeneousVertex> beside(4);
    for (int v = 0; v < 2; v++) {
        const HomogeneousVertex& edge = corners[index[outer][v]];
        const HomogeneousVertex& inner = corners[index[1 - outer][v]];
        HomogeneousVertex far = edge;
        far.x += (edge.x - inner.x) * t;
        far.y += (edge.y - inner.y) * t;
        far.z += (edge.z - inner.z) * t;
        far.w += (edge.w - inner.w) * t;
        if (far.w <= 0.0f) return;
        far.u = edge.u + (inner.u - edge.u) * du;
        beside[v * 2] = edge;
        beside[v * 2 + 1] = far;
    }
    strip(state, beside.data(), 4, true);
}

} // namespace

void extend_title_picture(bool on)
{
    g_extend_title = on;
}

void draw_grid_strip(const short* positions, const short* normals, const short* uvs, int count, const t4Matrix& toClip,
                     const t4Vector& screenScale, const t4Vector& screenOffset, const tPS2DrawState& state,
                     const t4Matrix& toWorld, const t4Matrix* lights)
{
    const LightRig rig = lights ? light_rig(lights[0], lights[1]) : LightRig();
    std::vector<HomogeneousVertex> corners(count);
    for (int i = 0; i < count; i++) {
        ModelVertex v;
        for (int k = 0; k < 3; k++) {
            v.pos[k] = positions[i * 3 + k];
            v.normal[k] = normals[i * 3 + k];
        }
        for (int k = 0; k < 2; k++) v.st[k] = uvs[i * 2 + k];
        corners[i] = lit_corner(v, toClip, screenScale, screenOffset, 0.0f, 0.0f, toWorld, lights ? &rig : nullptr);
    }
    set_model_distance(count > 0 ? fmaxf(toClip.getOffset().w(), 0.0f) : -1.0f);
    strip(state, corners.data(), count, state.Texture0 >= 0);
    set_model_distance(-1.0f);
}

// The context as the host's mesh, through clip.
static void mesh_context(Context& context, const float clip[4][4], const tPS2DrawState& state, bool textured, float du,
                         float dv, const t4Matrix& toWorld, const t4Matrix* lights)
{
    if (context.mesh.id < 0) make_mesh(context);
    SsxGfxSkin skin = {};
    skin.mesh = context.mesh.id;
    skin.light = skin.sphere = skin.morphs = SSX_GFX_NO_ROWS;
    skin.uv_offset[0] = du;
    skin.uv_offset[1] = dv;
    skin.colour[0] = skin.colour[1] = skin.colour[2] = 1.0f; // without a rig, the brightest the program gave
    skin.colour[3] = 128.0f / 255.0f;
    if (lights) {
        // Most models that follow each other are lit the same.
        static t4Matrix last[2];
        static uint32_t lamps = 0, count = 0;
        static unsigned frame = ~0u;
        if (frame != frame_count() || memcmp(last, lights, sizeof(last)) != 0) {
            frame = frame_count();
            memcpy(last, lights, sizeof(last));
            float rows[7][4];
            count = (uint32_t)lamp_rows(light_rig(lights[0], lights[1]), rows);
            memcpy(add_rows(7, &lamps), rows, sizeof(rows));
        }
        skin.lamps = lamps;
        skin.lamp_count = count;
    }
    float turn[4][4];
    load(toWorld, turn);
    skin.bone_count = 1;
    bone_rows(clip, turn, add_rows(kBoneRows, &skin.bones));
    skin_draw(state, textured, skin);
}

void draw_model_context(const char* data, const t4Matrix& toClip, const t4Vector& screenScale,
                        const t4Vector& screenOffset, const tPS2DrawState& state, bool textured, const t2Vector* uvOffset,
                        const t4Matrix& toWorld, const t4Matrix* lights)
{
    if (!data) return;
    Context* context = context_of(data);
    const float du = uvOffset ? uvOffset->Vector.X : 0.0f, dv = uvOffset ? uvOffset->Vector.Y : 0.0f;
    set_model_distance(fmaxf((toClip * context->middle).w(), 0.0f));
    float net[4][4], screen[4][4], clip[4][4];
    load(toClip, net);
    screen_map(screenScale, screenOffset, screen);
    multiply(net, screen, clip);
    const Seen seen = box_seen(context->low, context->high, clip);
    if (seen == Seen::kNot || (seen == Seen::kIn && !g_extend_title)) {
        if (seen == Seen::kIn) mesh_context(*context, clip, state, textured, du, dv, toWorld, lights);
        set_model_distance(-1.0f);
        return;
    }
    const LightRig rig = lights ? light_rig(lights[0], lights[1]) : LightRig();
    std::vector<HomogeneousVertex> corners;
    for (const Batch& batch : context->batches) {
        int first = 0;
        for (int length : batch.strips) {
            corners.resize(length);
            for (int i = 0; i < length; i++) {
                corners[i] = lit_corner(batch.vertices[first + i], toClip, screenScale, screenOffset, du, dv, toWorld,
                                        lights ? &rig : nullptr);
            }
            if (g_extend_title && textured && length == 4) {
                // Clamped, or a line of the picture's other side shows where the two meet.
                tPS2DrawState clamped = state;
                if (whole_texture(corners)) clamped.TextureClamp0 = 1;
                strip(clamped, corners.data(), length, textured);
                extend_strip(clamped, corners);
                first += length;
                continue;
            }
            strip(state, corners.data(), length, textured);
            first += length;
        }
    }
    set_model_distance(-1.0f);
}

} // namespace gfx
} // namespace port
