// Riders, natively: what animation/boardertextures and boardermodel drew through the character VU1 programs.
//
// A model in an .MPF file is a list of materials, and each has its triangles as packets for the PS2's vertex unit, a
// batch at a time. They are turned into plain meshes here once, when the model is loaded, and the game's draws are of
// those; nothing of the packets is looked at again. The layout is from SSX-Library
// (FileHandlers/Models/SSXOG/SSXMPFModelHandler.cs). Two kinds:
//
//   rigid    a batch follows one bone: strips, then s and t (4.12 fixed point), normals (1.15) and positions
//   blended  a pool of positions and normals, each in one bone's space; then points made of three, two or one of the
//            pool's positions with weights (1.15); then strips of corners: a point, a normal of the pool, s and t
//
// A shadow's meshes have no normals, s or t. The host moves both kinds by the bones (host/shaders/game_skin.hlsl).
#include "graphics_char.h"

#include <string.h>

#include <mutex>
#include <unordered_map>
#include <vector>

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"

#include "../core/log.h"
#include "../core/sys_alloc.h"
#include "graphics_light.h"
#include "graphics_mesh.h"
#include "graphics_record.h"

namespace port {
namespace gfx {
namespace {

const int kParts = 3; // the most bones a point is shared between

struct RiderMesh {
    int pool = 0;
    bool blended = false;
    // Until the host has it.
    sys_vector<SsxGfxMeshVertex> vertices;
    sys_vector<uint32_t> indices;
    sys_vector<float> parts; // SsxGfxSkin::blended's rows
    HostMesh mesh;
};

// Never taken down: at the end its meshes would be handed to a recorder that may be gone already.
struct Store {
    std::mutex lock;
    std::unordered_map<int, RiderMesh> meshes;
    std::vector<HostMesh> gone; // for the drawing thread to let go of
    int next = 1;
};
Store& store()
{
    static Store& s = *new Store;
    return s;
}

// Reads the file's data in order; past its end it gives zeros and says so.
class Reader {
public:
    Reader(const char* data, int size, int at) : mData(data), mSize(size), mAt(at) {}
    template <typename T>
    T get()
    {
        T v = {};
        if (mAt < 0 || mAt + (int)sizeof(T) > mSize) mFailed = true;
        else memcpy(&v, mData + mAt, sizeof(T));
        mAt += (int)sizeof(T);
        return v;
    }
    void skip(int bytes) { mAt += bytes; }
    void align() { mAt = (mAt + 15) & ~15; }
    void fail() { mFailed = true; }
    bool failed() const { return mFailed; }
    // The next packet's DMA tag, without going past it: its kind.
    int next_kind()
    {
        const int at = mAt;
        const uint32_t tag = get<uint32_t>();
        mAt = at;
        return (tag >> 28) & 7;
    }

private:
    const char* mData;
    int mSize;
    int mAt;
    bool mFailed = false;
};

const int kHeader = 48;   // before each array: a tag, codes for the unpacking and the like
const int kLastPacket = 6; // the kind of the tag after the last batch

// A bone's number from where its matrix was put for the program.
int bone_of(uint32_t address)
{
    const int bone = ((int)address - 14) / 4;
    return bone < 0 ? 0 : bone;
}

float fixed(int16_t v, float one) { return v / one; }

// The strips' triangles, of vertices that begin at first.
void add_strip(RiderMesh& m, uint32_t first, int length)
{
    for (int i = 2; i < length; i++) {
        const uint32_t a = first + i - 2, b = first + i - 1; // every other triangle turned round
        m.indices.push_back(i & 1 ? b : a);
        m.indices.push_back(i & 1 ? a : b);
        m.indices.push_back(first + i);
    }
}

void read_rigid(Reader& r, RiderMesh& m, bool shadow, float scale)
{
    while (!r.failed() && r.next_kind() != kLastPacket) {
        r.skip(kHeader);
        const int strips = r.get<int32_t>();
        const int bone = bone_of(r.get<uint32_t>());
        r.get<uint32_t>(); // where its normals' matrix is
        const int count = r.get<int32_t>();
        if (strips < 0 || strips > 1024 || count < 0 || count > 1024) return r.fail();
        const uint32_t first = (uint32_t)m.vertices.size();
        int total = 0;
        for (int i = 0; i < strips; i++) {
            const int length = r.get<int32_t>();
            r.skip(12);
            if (length < 0 || total + length > count) return r.fail();
            add_strip(m, first + total, length);
            total += length;
        }
        r.skip(16);
        m.vertices.resize(first + count);
        SsxGfxMeshVertex* v = m.vertices.data() + first;
        for (int i = 0; i < count; i++) {
            v[i] = {};
            v[i].bone = (float)bone;
            v[i].index = (float)(first + i);
        }
        if (!shadow) {
            r.skip(kHeader);
            for (int i = 0; i < count; i++) {
                v[i].u = fixed(r.get<int16_t>(), 4096.0f);
                v[i].v = fixed(r.get<int16_t>(), 4096.0f);
            }
            r.align();
            r.skip(kHeader);
            for (int i = 0; i < count; i++) {
                v[i].nx = fixed(r.get<int16_t>(), 32768.0f);
                v[i].ny = fixed(r.get<int16_t>(), 32768.0f);
                v[i].nz = fixed(r.get<int16_t>(), 32768.0f);
            }
            r.align();
        }
        if (count) {
            r.skip(kHeader);
            for (int i = 0; i < count; i++) {
                v[i].x = r.get<float>() * scale;
                v[i].y = r.get<float>() * scale;
                v[i].z = r.get<float>() * scale;
            }
            r.align();
        }
        r.skip(16);
    }
}

void read_blended(Reader& r, RiderMesh& m, bool shadow, float scale)
{
    struct PoolEntry {
        float v[3];
        int bone;
    };
    struct Point {
        float parts[kParts][4]; // a place in a bone's space, and the bone with half its weight added
        float place[3];
    };
    // An array's header ends in its code, which has how many are in it.
    const auto count_in = [&r](int header) {
        r.skip(header - 2);
        const int n = r.get<uint8_t>();
        r.skip(1);
        return n ? n : 256;
    };
    static thread_local std::vector<PoolEntry> pool;
    static thread_local std::vector<Point> points;
    static thread_local std::vector<int> lengths;
    while (!r.failed() && r.next_kind() != kLastPacket) {
        r.skip(kHeader);
        const int bones = r.get<int32_t>();
        const int strips = r.get<int32_t>();
        r.skip(8); // how many corners and normals
        if (bones < 0 || bones > 64 || strips < 0 || strips > 1024) return r.fail();
        pool.clear();
        for (int b = 0; b < bones; b++) {
            const int bone = bone_of(r.get<uint32_t>());
            const int positions = r.get<int32_t>(), normals = r.get<int32_t>();
            r.skip(4);
            if (positions < 0 || positions > 256 || normals < 0 || normals > 256) return r.fail();
            pool.resize(pool.size() + positions, {{0, 0, 0}, bone});
            for (int i = (int)pool.size() - positions; i < (int)pool.size(); i++) pool[i].v[0] = scale;
            pool.resize(pool.size() + normals, {{1.0f, 0, 0}, bone});
        }
        const int inPool = count_in(kHeader);
        if (inPool < (int)pool.size()) return r.fail();
        pool.resize(inPool, {{1.0f, 0, 0}, 0});
        for (PoolEntry& e : pool) {
            const float by = e.v[0];
            for (float& c : e.v) c = r.get<float>() * by;
        }
        r.align();

        count_in(kHeader);
        int shared[3]; // the points of three, two and one
        for (int& n : shared) n = r.get<uint16_t>();
        points.clear();
        for (int kind = 0; kind < 3; kind++) {
            const int of = 3 - kind;
            for (int i = 0; i < shared[kind] && !r.failed(); i++) {
                int from[kParts];
                float weight[kParts] = {1.0f, 0.0f, 0.0f};
                for (int& f : from) f = r.get<uint16_t>();
                if (of > 1) {
                    for (float& w : weight) w = r.get<uint16_t>() / 32768.0f;
                }
                Point p = {};
                for (int k = 0; k < of; k++) {
                    if (from[k] >= (int)pool.size()) return r.fail();
                    const PoolEntry& e = pool[from[k]];
                    memcpy(p.parts[k], e.v, sizeof(e.v));
                    p.parts[k][3] = (float)e.bone + (weight[k] < 1.0f ? weight[k] : 1.0f) * 0.5f;
                    if (k == 0) memcpy(p.place, e.v, sizeof(e.v));
                }
                points.push_back(p);
            }
        }
        r.align();

        lengths.resize(count_in(16));
        for (int& n : lengths) n = r.get<int16_t>();
        r.align();
        if (strips > (int)lengths.size()) return r.fail();

        const int corners = shadow ? count_in(kHeader) : count_in(kHeader) / 2;
        const uint32_t first = (uint32_t)m.vertices.size();
        for (int i = 0; i < corners && !r.failed(); i++) {
            const int point = r.get<uint16_t>(), normal = r.get<uint16_t>();
            if (point >= (int)points.size()) return r.fail();
            SsxGfxMeshVertex v = {};
            v.x = points[point].place[0];
            v.y = points[point].place[1];
            v.z = points[point].place[2];
            v.index = (float)m.vertices.size();
            if (!shadow) {
                v.u = fixed(r.get<int16_t>(), 4096.0f);
                v.v = fixed(r.get<int16_t>(), 4096.0f);
                if (normal >= (int)pool.size()) return r.fail();
                v.nx = pool[normal].v[0];
                v.ny = pool[normal].v[1];
                v.nz = pool[normal].v[2];
                v.bone = (float)pool[normal].bone;
            }
            m.vertices.push_back(v);
            m.parts.insert(m.parts.end(), &points[point].parts[0][0], &points[point].parts[0][0] + kParts * 4);
        }
        int at = 0;
        for (int i = 0; i < strips; i++) {
            if (lengths[i] < 0 || at + lengths[i] > corners) return r.fail();
            add_strip(m, first + at, lengths[i]);
            at += lengths[i];
        }
        r.align();
        r.skip(16);
    }
}

// The bones, light and colour the parts are drawn with now.
struct Rider {
    uint32_t bones = 0, boneCount = 0;
    uint32_t lamps = 0, lampCount = 0;
    float distance = 0.0f; // the first bone's
    float colour[4] = {1.0f, 1.0f, 1.0f, 128.0f / 255.0f};
};
Rider g_rider;

} // namespace

int make_rider_mesh(int pool, const char* data, int size, int offset, bool blended, bool shadow, float scale)
{
    RiderMesh m;
    m.pool = pool;
    m.blended = blended;
    Reader r(data, size, offset);
    (blended ? read_blended : read_rigid)(r, m, shadow, scale);
    if (r.failed()) {
        PORT_LOGW("graphics: a rider's model isn't laid out as expected (%s%s, at %d of %d)",
                  blended ? "blended" : "rigid", shadow ? " shadow" : "", offset, size);
        return 0;
    }
    if (m.indices.empty()) return 0;
    Store& s = store();
    std::lock_guard<std::mutex> hold(s.lock);
    const int id = s.next++;
    s.meshes.emplace(id, std::move(m));
    return id;
}

void free_rider_meshes(int pool)
{
    Store& s = store();
    std::lock_guard<std::mutex> hold(s.lock);
    for (auto it = s.meshes.begin(); it != s.meshes.end();) {
        if (it->second.pool != pool) {
            ++it;
            continue;
        }
        if (it->second.mesh.id >= 0) s.gone.push_back(std::move(it->second.mesh));
        it = s.meshes.erase(it);
    }
}

void set_rider_bones(const t4Matrix* bones, int count, const RiderView& view)
{
    float net[4][4], netScreen[4][4];
    load(*view.net, net);
    screen_map(net, *view.screenScale, *view.screenOffset, netScreen);
    g_rider = Rider();
    g_rider.boneCount = (uint32_t)count;
    float* rows = add_rows(count * kBoneRows, &g_rider.bones);
    for (int b = 0; b < count; b++, rows += kBoneRows * 4) {
        float bone[4][4], toClip[4][4];
        load(bones[b], bone);
        multiply(bone, netScreen, toClip);
        bone_rows(toClip, bone, rows);
        if (b == 0) g_rider.distance = toClip[3][3];
    }
    if (view.lights) {
        float lamps[7][4];
        g_rider.lampCount = (uint32_t)lamp_rows(model_light_rig(view.lights[0], view.lights[1]), lamps);
        memcpy(add_rows(7, &g_rider.lamps), lamps, sizeof(lamps));
        // The ambient colour's last part is the alpha.
        g_rider.colour[3] = fminf(fmaxf(view.lights[1].Rows[3].Vector.W, 0.0f), 255.0f) / 255.0f;
    }
}

void set_rider_colour(const float argb[4])
{
    for (int c = 0; c < 4; c++) g_rider.colour[c] = (int)(argb[(c + 1) & 3] * 128.0f) / 255.0f;
}

void draw_rider_mesh(int mesh, const tPS2DrawState& state, bool textured)
{
    if (!mesh || !g_rider.boneCount) return;
    Store& s = store();
    std::lock_guard<std::mutex> hold(s.lock);
    s.gone.clear();
    const auto it = s.meshes.find(mesh);
    if (it == s.meshes.end()) return;
    RiderMesh& m = it->second;
    if (m.mesh.id < 0) {
        m.mesh.id = add_mesh(m.vertices.data(), (int)m.vertices.size(), m.indices.data(), (int)m.indices.size(),
                             m.blended ? m.parts.data() : nullptr, m.blended ? kParts : 0);
        m.vertices = {};
        m.indices = {};
        m.parts = {};
        if (m.mesh.id < 0) return;
    }
    SsxGfxSkin skin = {};
    skin.mesh = m.mesh.id;
    skin.bones = g_rider.bones;
    skin.bone_count = g_rider.boneCount;
    skin.light = skin.sphere = skin.morphs = SSX_GFX_NO_ROWS;
    skin.lamps = g_rider.lamps;
    skin.lamp_count = g_rider.lampCount;
    skin.blended = m.blended;
    memcpy(skin.colour, g_rider.colour, sizeof(skin.colour));
    skin_draw(state, textured, skin, nullptr, false, g_rider.distance);
}

} // namespace gfx
} // namespace port
