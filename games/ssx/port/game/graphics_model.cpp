// Models, natively: what cGraphicsMan::RenderModel drew through VU1 program 5 (render/graphicsman.cpp calls
// draw_model_context for each mesh). From SSX Tricky's port, whose models are laid out the same.
//
// A mesh's packet (tUVScrollMesh::Packet) is part of the model file, laid out as VIF codes for VU1 memory: one or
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
#include "ssx/host/host_api.h"

#include "../core/log.h"
#include "../core/sys_alloc.h"
#include "graphics_light.h"
#include "graphics_mesh.h"
#include "graphics_record.h"

extern float gVu0ClipWiden; // the picture's width over the 4:3 screen's (graphics_record.cpp)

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
    const void* nextData = nullptr; // the one drawn after it last: most often again
    Context* next = nullptr;
};

// Never taken down: at the end its meshes would be handed to a recorder that may be gone already.
std::unordered_map<const void*, Context>& g_contexts = *new std::unordered_map<const void*, Context>;

// Now and then, lets go of what hasn't been drawn for a while: a course left behind.
bool sweep_contexts()
{
    const unsigned kEvery = 600; // frames
    static unsigned swept = 0;
    const unsigned frame = frame_count();
    if (frame - swept < kEvery) return false;
    swept = frame;
    for (auto it = g_contexts.begin(); it != g_contexts.end();) {
        it = frame - it->second.lastFrame > kEvery * 6 ? g_contexts.erase(it) : std::next(it);
    }
    return true;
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

bool g_bends = false; // the model being drawn has new points each time: a fence that was hit, a flag

Context* context_of(const char* data)
{
    static Context* before = nullptr;
    if (sweep_contexts()) {
        for (auto& c : g_contexts) c.second.next = nullptr;
        before = nullptr;
    }
    const uint32_t* w = reinterpret_cast<const uint32_t*>(data);
    Context* known = before && before->next && before->nextData == data ? before->next : nullptr;
    if (!known) {
        const auto it = g_contexts.find(data);
        if (it != g_contexts.end()) {
            known = &it->second; // whose place in memory stays
            if (before) {
                before->nextData = data;
                before->next = known;
            }
        }
    }
    if (known && !g_bends && memcmp(known->check, w, sizeof known->check) == 0) {
        known->lastFrame = frame_count();
        return before = known;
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
    Context& kept = g_contexts[data];
    kept = std::move(c);
    return before = &kept;
}

// The alpha a model is drawn with (0x80 for 1.0): the program lit it like the colours, and only the ambient light has any. The
// menus fade things with it, such as the nearer of the two copies of what they stand in front of.
float light_alpha(const t4Matrix* lights)
{
    return lights ? fminf(fmaxf(lights[1].Rows[3].Vector.W, 0.0f), 255.0f) : 128.0f;
}

// One vertex as the program made it: ProjectToScreen's map before the divide (pixels around 2048, here in 16ths, and
// z-buffer units) and the lighting at the normal as it is stored (graphics_light.h), with the alpha given; without a rig,
// the brightest it gave.
HomogeneousVertex lit_corner(const ModelVertex& v, const t4Matrix& toClip, const t4Vector& screenScale,
                             const t4Vector& screenOffset, float du, float dv, const LightRig* rig, float alpha)
{
    const t4Vector p(v.pos[0] * (1.0f / 32767.0f), v.pos[1] * (1.0f / 32767.0f), v.pos[2] * (1.0f / 32767.0f), 1.0f);
    const t4Vector c = toClip * p;
    HomogeneousVertex o = {};
    o.x = 16.0f * (c.x() * screenScale.x() + c.w() * screenOffset.x());
    o.y = 16.0f * (c.y() * screenScale.y() + c.w() * screenOffset.y());
    o.z = screen_z(c, screenScale, screenOffset);
    o.w = c.w();
    o.u = v.st[0] * (1.0f / 4096.0f) + du;
    o.v = v.st[1] * (1.0f / 4096.0f) + dv;
    if (rig) {
        float n[3];
        for (int a = 0; a < 3; a++) n[a] = v.normal[a];
        const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len > 0.0f) {
            for (int a = 0; a < 3; a++) n[a] /= len;
        }
        light_colour(*rig, n, o.rgba);
    } else {
        o.rgba[0] = o.rgba[1] = o.rgba[2] = 0xFF;
    }
    o.rgba[3] = (unsigned char)alpha;
    return o;
}

} // namespace

// The context as the host's mesh, through clip.
static void mesh_context(Context& context, const float clip[4][4], const tPS2DrawState& state, bool textured, float du,
                         float dv, const t4Matrix* lights)
{
    if (context.mesh.id < 0) make_mesh(context);
    SsxGfxSkin skin = {};
    skin.mesh = context.mesh.id;
    skin.light = skin.sphere = skin.morphs = SSX_GFX_NO_ROWS;
    skin.uv_offset[0] = du;
    skin.uv_offset[1] = dv;
    skin.colour[0] = skin.colour[1] = skin.colour[2] = 1.0f; // without a rig, the brightest the program gave
    skin.colour[3] = light_alpha(lights) / 255.0f;
    if (lights) {
        // Most models that follow each other are lit the same.
        static t4Matrix last[2];
        static uint32_t lamps = 0, count = 0;
        static unsigned frame = ~0u;
        if (frame != frame_count() || memcmp(last, lights, sizeof(last)) != 0) {
            frame = frame_count();
            memcpy(last, lights, sizeof(last));
            float rows[7][4];
            count = (uint32_t)lamp_rows(model_light_rig(lights[0], lights[1]), rows);
            memcpy(add_rows(7, &lamps), rows, sizeof(rows));
        }
        skin.lamps = lamps;
        skin.lamp_count = count;
    }
    static const float kAsStored[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}; // the normals
    skin.bone_count = 1;
    bone_rows(clip, kAsStored, add_rows(kBoneRows, &skin.bones));
    skin_draw(state, textured, skin);
}

namespace {

int g_menuObject = 0; // the menu's object being drawn (its instance in the front end's level), or 0

// The four quarters of what the menus stand in front of, which swells and shrinks about the screen's middle.
bool is_menu_backdrop(int instance)
{
    return instance == 0xB00001 || instance == 0xB10001 || instance == 0x640003 || instance == 0x650003;
}

// A picture wider than 4:3 shows more of the front end's level than its makers saw, where its backdrop and its panels
// end. The camera stays, so that the rest of the menu does. The backdrop is drawn larger, about the middle, and a half
// of a panel, which goes from the middle past the screen's side, has its outer end drawn out as far as the picture is
// wider. They are flat and face the camera, so all of it can go in the matrix.
t4Matrix widened_menu(const Context& context, const t4Matrix& toClip)
{
    t4Matrix m = toClip;
    const float wide = gVu0ClipWiden;
    if (is_menu_backdrop(g_menuObject)) {
        for (int i = 0; i < 4; i++) {
            m.Rows[i].x() *= wide;
            m.Rows[i].y() *= wide;
        }
        return m;
    }
    float left = 1e9f, right = -1e9f;
    for (int i = 0; i < 8; i++) {
        const t4Vector p = toClip * t4Vector(i & 1 ? context.high[0] : context.low[0],
                                             i & 2 ? context.high[1] : context.low[1],
                                             i & 4 ? context.high[2] : context.low[2], 1.0f);
        if (!(p.w() > 0.0f)) return m;
        left = fminf(left, p.x() / p.w());
        right = fmaxf(right, p.x() / p.w());
    }
    const bool leftHalf = left <= -1.0f && fabsf(right) < 0.1f, rightHalf = right >= 1.0f && fabsf(left) < 0.1f;
    if (!leftHalf && !rightHalf) return m;
    const float inner = leftHalf ? right : left, outer = leftHalf ? left : right;
    const float a = (outer * wide - inner) / (outer - inner), b = inner * (1.0f - a);
    for (int i = 0; i < 4; i++) m.Rows[i].x() = a * m.Rows[i].x() + b * m.Rows[i].w();
    return m;
}

} // namespace

// The menus' models of the controller's buttons, or -1: the four at the bottom, and the message boxes' two.
static int menu_button(int instance)
{
    switch (instance) {
    case 0x580003: case 0x610001: return SSX_BUTTON_NORTH;
    case 0x590003: case 0x690001: return SSX_BUTTON_SOUTH;
    case 0x5A0003: return SSX_BUTTON_EAST;
    case 0x5B0003: return SSX_BUTTON_WEST;
    default: return -1;
    }
}

static bool g_buttonDrawn = false; // the object's button is on the screen: a model can have more than one mesh

void set_menu_object(int instance)
{
    g_menuObject = instance;
    g_buttonDrawn = false;
}

// The player's own picture of a button over where its model would be.
static void draw_menu_button(const Context& context, const t4Matrix& toClip, const t4Vector& screenScale,
                             const t4Vector& screenOffset, const tPS2DrawState& state, int button, const t4Matrix* lights)
{
    if (g_buttonDrawn) return;
    float left = 1e9f, right = -1e9f, top = 1e9f, bottom = -1e9f;
    for (int i = 0; i < 8; i++) {
        const t4Vector c = toClip * t4Vector(i & 1 ? context.high[0] : context.low[0],
                                             i & 2 ? context.high[1] : context.low[1],
                                             i & 4 ? context.high[2] : context.low[2], 1.0f);
        if (!(c.w() > 0.0f)) return;
        const float x = c.x() / c.w() * screenScale.x() + screenOffset.x();
        const float y = c.y() / c.w() * screenScale.y() + screenOffset.y();
        left = fminf(left, x);
        right = fmaxf(right, x);
        top = fminf(top, y);
        bottom = fmaxf(bottom, y);
    }
    const t4Vector middle = toClip * context.middle;
    const float alpha = fminf(light_alpha(lights), 128.0f);
    HomogeneousVertex corners[4] = {};
    for (int i = 0; i < 4; i++) {
        HomogeneousVertex& o = corners[i];
        o.x = 16.0f * (i & 1 ? right : left);
        o.y = 16.0f * (i & 2 ? bottom : top);
        o.z = screen_z(middle, screenScale, screenOffset) / middle.w();
        o.w = 1.0f;
        o.u = i & 1 ? 1.0f : 0.0f;
        o.v = i & 2 ? 1.0f : 0.0f;
        o.rgba[0] = o.rgba[1] = o.rgba[2] = 0x80;
        o.rgba[3] = (unsigned char)alpha;
    }
    draw_button(state, button, corners);
    g_buttonDrawn = true;
}

void set_model_bends(bool bends) { g_bends = bends; }

void draw_model_context(const char* data, const t4Matrix& modelToClip, const t4Vector& screenScale,
                        const t4Vector& screenOffset, const tPS2DrawState& state, bool textured, const t2Vector* uvOffset,
                        const t4Matrix* lights)
{
    if (!data) return;
    Context* context = context_of(data);
    const t4Matrix toClip = g_menuObject && gVu0ClipWiden > 1.0f ? widened_menu(*context, modelToClip) : modelToClip;
    const float du = uvOffset ? uvOffset->Vector.X : 0.0f, dv = uvOffset ? uvOffset->Vector.Y : 0.0f;
    set_model_distance(fmaxf((toClip * context->middle).w(), 0.0f));
    const int button = g_menuObject ? menu_button(g_menuObject) : -1;
    if (button >= 0 && has_button(button)) {
        draw_menu_button(*context, toClip, screenScale, screenOffset, state, button, lights);
        set_model_distance(-1.0f);
        return;
    }
    float net[4][4], clip[4][4];
    load(toClip, net);
    screen_map(net, screenScale, screenOffset, clip);
    const Seen seen = box_seen(context->low, context->high, clip);
    if (seen == Seen::kNot || (seen == Seen::kIn && !g_bends)) { // a mesh made for one picture isn't worth it
        if (seen == Seen::kIn) mesh_context(*context, clip, state, textured, du, dv, lights);
        set_model_distance(-1.0f);
        return;
    }
    const LightRig rig = lights ? model_light_rig(lights[0], lights[1]) : LightRig();
    const float alpha = light_alpha(lights);
    std::vector<HomogeneousVertex> corners;
    for (const Batch& batch : context->batches) {
        int first = 0;
        for (int length : batch.strips) {
            corners.resize(length);
            for (int i = 0; i < length; i++) {
                corners[i] = lit_corner(batch.vertices[first + i], toClip, screenScale, screenOffset, du, dv,
                                        lights ? &rig : nullptr, alpha);
            }
            strip(state, corners.data(), length, textured);
            first += length;
        }
    }
    set_model_distance(-1.0f);
}

} // namespace gfx
} // namespace port
