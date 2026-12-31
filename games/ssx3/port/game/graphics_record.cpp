// The native renderer's output (see graphics_native.h): the frame's draw queue, its ordering, the GS's pixel
// pipeline as host draw state, the textures, and the flip. Ported from SSX3AR's port/game/graphics_gl.cpp, which
// drew the same queue with OpenGL ES; here the frame is handed to the host as an SsxGfxFrame (host/host_api.h) and
// the host draws it through its RHI on its own thread. The AR eyes, the diagnostics and the GL code are gone.
//
// What stands for what on the GS:
// - the frame buffer (FRAME_1, 512x448 PSMCT32) and z buffer (PSMZ24): the host's frame and its depth. GS depth z
//   (bigger is nearer) is host depth 1 - z / kZMax, so GS ZTST GEQUAL is LESS_EQUAL, GREATER is LESS, ALWAYS is
//   ALWAYS; the flip's clear to z 0 is a clear to the far plane.
// - colours: the game's are raw GS bytes (128 = 1.0 for the texture function and for alpha). They go to the host
//   as bytes / 255 with a colour scale of 255 / 128, and the frame's alpha as alpha / 128 (alpha_scale), so the
//   host's blend factors are the GS's As / 128 and Ad / 128.
// - ALPHA_1 (cGSPacket::setAlpha's modes, (A - B) * C + D): host blend ops and factors (blend_mode below).
// - TEST_1: the alpha test (AFAIL is FB_ONLY: a failing pixel still writes colour, only z is kept, so the test only
//   applies when depth writes are on, and the failing pixels are then drawn again without them: failing_pixels); the
//   depth test as above.
// - SCISSOR_1: the draw's scissor rectangle.
// - locked frame textures (render targets: screen grabs, shadows): host render-target textures, rows top first like
//   every other texture.
#include "common.h"
#include "render/graphicsman.h"
#include "bx/hashname.h"
#include "render/bxps2tex.h"
#include "render/ps2defermanager.h"
#include "vu0micro.h"
#include "ps2/ui.h"

#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include "ps2/simd.h"

#include <algorithm>
#include <math.h>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "ssx/host/host_api.h"

#include "../core/log.h"
#include "../vfs/game_files.h"
#include "../core/sys_alloc.h"
#include "../core/threads.h"
#include "port_game.h"
#include "graphics_native.h"
#include "../core/workers.h"
#include "../../../common/port/button_prompts.h"

// The visibility tests' state (vu0micro.h).
float gVu0ClipWiden = 1.0f;
bool gVu0CullOff = false;
tVu0CullState gVu0Cull;

namespace port {
namespace gfx {
int draw_tag = 0;
bool lightmap_next = false;
bool overlay_next = false;
bool late_next = false;
int dest_alpha_next = 0;
int step_next = 0;
bool keep_alpha_next = false;
Visibility visible_next = {};
namespace {

const int kMaxTextures = 16000;
// The GS's colour and alpha unit (128 = 1.0) in host units (bytes / 255).
const float kGsUnit = 255.0f / 128.0f;

enum OpKind {
    kOpDraw = 0,
    kOpClear = 1,
    kOpGrab = 2,
};

struct Draw {
    int kind;
    int words[4];     // the draw state's first four words (sDrawState::Unknown0[2], Unknown8, UnknownC)
    short texid[2];
    int view;
    int target;       // -1: the frame; else a locked frame texture
    int scissor[4];   // x, y, w, h in target pixels (rows from the top)
    int primitive;
    bool textured;
    int first;
    int count;
    float colour[4];  // kOpClear's colour (raw GS bytes)
    bool lightmap;    // texid[1] is a light map at (s1, t1)
    bool overlay;     // over the last non-overlay draw queued before it (overlay_next)
    bool late;        // after the world (late_next)
    int destAlpha;    // dest_alpha_next
    int step;         // step_next
    bool keepAlpha;   // keep_alpha_next
    Visibility visible; // visible_next
    int firstStrip, stripCount; // in stripLengths, when the draw is several strips (split_strips)
    int skin;         // in skins: a mesh moved by bones instead of vertices (add_skin); -1: none
    int button;       // 1 + the SsxPromptButton whose picture it shows instead of its texture; 0: none (swap_buttons)
};

// What the host holds for a texture manager slot.
struct Texture {
    int width = 0;         // the image the game gave
    int height = 0;
    bool valid = false;
    bool dirty = false;
    bool created = false;  // the host has a texture of hostWidth x hostHeight
    bool target = false;   // a locked frame texture: no pixels, rendered into
    bool mipmapped = false;
    int hostWidth = 0;     // 2^TW x 2^TH
    int hostHeight = 0;
    const std::vector<SsxGfxPictureLayer>* layers = nullptr; // what the mods have over it
};

// What a mesh command points to.
struct MeshData {
    port::sys_vector<SsxGfxMeshVertex> vertices;
    port::sys_vector<uint32_t> indices;
    port::sys_vector<float> morphs;
};

// The frame the host is taking, on a thread of its own: the host turns it into GPU commands while the game goes on.
struct ShownFrame {
    port::sys_vector<SsxGfxTextureCommand> texCommands;
    port::sys_vector<port::sys_vector<uint8_t>> pixels;
    port::raw_vector<SsxGfxVertex> outVertices;
    port::raw_vector<uint32_t> outIndices;
    port::sys_vector<SsxGfxDraw> outDraws;
    port::sys_vector<SsxGfxPass> outPasses;
    port::sys_vector<SsxGfxSkin> outSkins;
    port::raw_vector<float> rows;
    port::sys_vector<SsxGfxMeshCommand> meshCommands;
    port::sys_vector<MeshData> meshData;

    std::mutex lock;
    std::condition_variable changed;
    SsxGfxFrame frame;
    bool busy = false;
    bool running = false;

    // Until the host has taken the last frame.
    void wait()
    {
        std::unique_lock<std::mutex> guard(lock);
        wait_or_leave(changed, guard, [this] { return !busy; });
    }

    // Hands over f, which points into the vectors above.
    void show(const SsxGfxFrame& f)
    {
        std::lock_guard<std::mutex> guard(lock);
        frame = f;
        busy = true;
        if (!running) {
            running = true;
            start_thread([this] {
                std::unique_lock<std::mutex> guard(lock);
                for (;;) {
                    wait_or_leave(changed, guard, [this] { return busy; });
                    guard.unlock();
                    present_frame(frame);
                    guard.lock();
                    busy = false;
                    changed.notify_all();
                }
            }).detach();
        }
        changed.notify_all();
    }
};

struct State {
    ShownFrame shown;
    int screenWidth = 512;   // the game's own frame buffer width (its screen, 4:3 as shown)
    int frameWidth = 512;    // the host frame's: the screen, widened to the display's shape (set_display_aspect)
    int frameHeight = 448;
    int target = -1;
    int targetWidth = 512;
    int targetHeight = 448;

    port::sys_vector<Draw> draws;
    port::sys_vector<Vertex> vertices;
    port::sys_vector<int> stripLengths;
    port::sys_vector<SsxGfxSkin> skins;
    port::sys_vector<FogPass> fogPasses;
    port::sys_vector<TintPass> tintPasses;
    port::sys_vector<GlowPass> glowPasses;
    int glowSize[4] = {0, 0, 0, 0}; // the glow levels' host textures, as created

    // The UI's pictures of a controller's buttons (port_ui_picture), and the player's own choice of them.
    struct ButtonCell {
        int texture;
        int button;
        float left, top, right, bottom;
    };
    std::mutex buttonLock; // guards buttonCells
    port::sys_vector<ButtonCell> buttonCells;
    ButtonPrompts buttons;

    std::mutex texLock;   // guards textures[] bookkeeping and pendingDestroys
    Texture textures[kMaxTextures];
    port::sys_vector<int> pendingDestroys;

    // The frame being built for the host (execute_frame adds to it, flip hands it over and starts the next).
    port::sys_vector<SsxGfxTextureCommand> texCommands;
    port::sys_vector<port::sys_vector<uint8_t>> pixels; // the uploads' pixels, alive until the host has taken the frame
    // Vertices still to convert into outVertices (emit_indices adds them, run_copies does them).
    struct Copy {
        int first;
        uint32_t out;
        int count;
        bool toTexture;
    };
    port::sys_vector<Copy> copies;
    port::sys_vector<VertexJob> jobs; // vertices still to fill (add_vertex_job)
    port::raw_vector<SsxGfxVertex> outVertices;
    port::raw_vector<uint32_t> outIndices;
    port::sys_vector<SsxGfxDraw> outDraws;
    port::sys_vector<SsxGfxPass> outPasses;
    port::sys_vector<SsxGfxSkin> outSkins;
    port::raw_vector<float> rows; // the skins' rows, 4 floats each
    port::sys_vector<SsxGfxMeshCommand> meshCommands;
    port::sys_vector<MeshData> meshData;
    port::sys_vector<int> removedMeshes; // told to the host with the next frame, as this one may still draw them
    port::sys_vector<int> freeMeshes;
    int meshCount = 0;                   // ids given out so far
    unsigned int clearColour = 0;  // the frame's clear at the start of the next frame (the last flip's)
    bool started = false;

    // Room for a busy frame from the start: growing a list of this size in the middle of a race (new memory, and a copy
    // of what it held) took long enough to drop a frame.
    State()
    {
        const size_t kVertices = 400000, kIndices = 1000000, kDraws = 8192;
        warm(vertices, kVertices);
        warm(outVertices, kVertices);
        warm(shown.outVertices, kVertices);
        warm(outIndices, kIndices);
        warm(shown.outIndices, kIndices);
        draws.reserve(kDraws);
        jobs.reserve(kDraws);
        copies.reserve(kDraws);
        stripLengths.reserve(kDraws * 8);
        outDraws.reserve(kDraws);
        shown.outDraws.reserve(kDraws);
    }

    // Reserves the memory and touches it: the system only sets it up once it is first written.
    template <class V>
    static void warm(V& list, size_t count)
    {
        list.resize(count);
        memset((void*)list.data(), 0, count * sizeof(list[0]));
        list.clear();
    }
};

State& S()
{
    static State* s = new State();
    return *s;
}

// --- textures ------------------------------------------------------------------------------------------------

void push_texture_command(const SsxGfxTextureCommand& c)
{
    S().texCommands.push_back(c);
}

// Brings the host's texture for a texture manager slot up to date (decoding the pixels when they changed). Null when
// the slot has no texture.
Texture* ensure_texture(cPS2TexMan* texMan, int id)
{
    State& s = S();
    if (id < 0 || id >= kMaxTextures || !texMan) {
        return nullptr;
    }
    Texture* t = &s.textures[id];
    bool dirty;
    int width, height;
    const std::vector<SsxGfxPictureLayer>* layers;
    {
        std::lock_guard<std::mutex> lock(s.texLock);
        if (!t->valid) {
            return nullptr;
        }
        dirty = t->dirty || !t->created;
        t->dirty = false;
        width = t->width;
        height = t->height;
        layers = t->layers;
    }
    // A free slot of the non-bind range holds the link to the next free slot instead of a record.
    tPS2TexInfo* info = texMan->m_pTexInfo[id].pTexInfo;
    const char* slots = reinterpret_cast<const char*>(texMan->m_pTexInfo);
    const char* at = reinterpret_cast<const char*>(info);
    if (!info || (at >= slots && at < slots + sizeof(texMan->m_pTexInfo))) {
        return nullptr;
    }
    int hostWidth = 1 << info->mTex0.TW;
    int hostHeight = 1 << info->mTex0.TH;
    if (!dirty && t->hostWidth == hostWidth && t->hostHeight == hostHeight) {
        return t;
    }
    PORT_PROFILE("textures");
    port::sys_vector<uint8_t> pixels;
    pixels.assign((size_t)hostWidth * hostHeight * 4, 0);
    bool decoded = decode_texture(info, width, height, pixels.data(), hostWidth, hostHeight);
    bool target = !decoded && !info->mData;
    // The disc's mip levels aren't decoded; the host makes them from the top level (retail sampled its own: without
    // any, distant repeating textures such as fences alias into noise).
    bool mipmapped = decoded && info->mLastLevel > 0;
    bool resize = !t->created || t->hostWidth != hostWidth || t->hostHeight != hostHeight || t->target != target ||
                  t->mipmapped != mipmapped;
    if (resize) {
        SsxGfxTextureCommand c = {};
        c.op = SSX_GFX_TEXTURE_CREATE;
        c.id = id;
        c.width = hostWidth;
        c.height = hostHeight;
        c.mipmaps = mipmapped ? 1 : 0;
        c.render_target = target ? 1 : 0;
        push_texture_command(c);
    }
    if (target) {
        // A locked frame texture: the host's starts out clear; it is drawn into, never uploaded.
    } else {
        if (!decoded) {
            static int warned = 0;
            if (warned++ < 40) {
                char nm[9];
                memcpy(nm, info->mName, 8);
                nm[8] = 0;
                PORT_LOGW("renderer: texture %d (%s, %dx%d, psm %d) has texel format %d, which the port can't decode",
                          id, nm, width, height, (int)info->mTex0.PSM, info->mType);
            }
            std::fill(pixels.begin(), pixels.end(), 0x80);
        }
        SsxGfxTextureCommand c = {};
        c.op = SSX_GFX_TEXTURE_UPLOAD;
        c.id = id;
        c.width = hostWidth;
        c.height = hostHeight;
        s.pixels.push_back(std::move(pixels));
        c.pixels = s.pixels.back().data();
        // The mods' picture that the host shows in place of the game's as soon as it has read it.
        if (const port::ModPicture* mod = decoded ? mod_picture_of(info) : nullptr) {
            port::set_mod_picture(c, *mod, (float)width / hostWidth, (float)height / hostHeight);
        }
        if (decoded && layers) {
            if (!c.picture) {
                port::set_mod_picture(c, port::ModPicture(), (float)width / hostWidth, (float)height / hostHeight);
                c.picture = nullptr;
            }
            c.layers = layers->data();
            c.layer_count = (uint32_t)layers->size();
        }
        push_texture_command(c);
    }
    t->created = true;
    t->target = target;
    t->mipmapped = mipmapped;
    t->hostWidth = hostWidth;
    t->hostHeight = hostHeight;
    return t;
}

// TEX1 and the draw state's clamp mode as host sampling.
void set_sampling(const Texture* t, int clampMode, int mmin, int mmag, uint8_t* wrapU, uint8_t* wrapV,
                  uint8_t* linearMin, uint8_t* linearMag, uint8_t* mipmap)
{
    // TEX1 MMIN 2-5 are the mip-mapped filters (nearest or linear within a level, nearest or linear between them);
    // the trilinear one is used for all of them where the texture has levels.
    bool mip = t->mipmapped && mmin >= 2 && mmin <= 5;
    // CLAMP_1 from the draw state's clamp mode (cGSPacket::setClamp): 3 clamps both, 1 clamps t, 2 clamps s.
    *wrapU = (clampMode == 3 || clampMode == 2) ? SSX_GFX_WRAP_CLAMP : SSX_GFX_WRAP_REPEAT;
    *wrapV = (clampMode == 3 || clampMode == 1) ? SSX_GFX_WRAP_CLAMP : SSX_GFX_WRAP_REPEAT;
    // TEX1: MMAG 1 linear; MMIN 1, 4, 5 sample linearly (only the top level exists without mips).
    *linearMag = mmag ? 1 : 0;
    *linearMin = (mip || mmin == 1 || mmin == 4 || mmin == 5) ? 1 : 0;
    *mipmap = mip ? 1 : 0;
}

// --- draw state ----------------------------------------------------------------------------------------------

// ALPHA_1 for a draw state blend mode (cGSPacket::setAlpha) as host blending.
void blend_mode(int mode, int fix, SsxGfxDraw& d)
{
    uint8_t op = SSX_GFX_BLEND_ADD;
    uint8_t src = SSX_GFX_BLEND_ONE, dst = SSX_GFX_BLEND_ZERO;
    bool rgbFromAlpha = false;
    float fixAlpha = 1.0f;
    switch (mode) {
    case 0: src = SSX_GFX_BLEND_ZERO; dst = SSX_GFX_BLEND_ZERO; break;                              // 0
    case 1: src = SSX_GFX_BLEND_ONE; dst = SSX_GFX_BLEND_ZERO; break;                               // Cs
    case 2: src = SSX_GFX_BLEND_ONE; dst = SSX_GFX_BLEND_ONE; break;                                // Cs + Cd (FIX 0x80)
    case 3: src = SSX_GFX_BLEND_ZERO; dst = SSX_GFX_BLEND_ONE; break;                               // Cd
    case 4: src = SSX_GFX_BLEND_ZERO; dst = SSX_GFX_BLEND_SRC_ALPHA; break;                         // Cd * As
    case 6: src = SSX_GFX_BLEND_ZERO; dst = SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA; break;               // Cd - Cd * As
    case 7: src = SSX_GFX_BLEND_SRC_ALPHA; dst = SSX_GFX_BLEND_ONE; break;                          // Cs * As + Cd
    case 8:                                                                                         // (Cd - Cs) * As
        op = SSX_GFX_BLEND_REVERSE_SUBTRACT;
        src = SSX_GFX_BLEND_SRC_ALPHA;
        dst = SSX_GFX_BLEND_SRC_ALPHA;
        break;
    case 9:                                                                                         // Cd - Cs * As
        op = SSX_GFX_BLEND_REVERSE_SUBTRACT;
        src = SSX_GFX_BLEND_SRC_ALPHA;
        dst = SSX_GFX_BLEND_ONE;
        break;
    case 10:
    case 21: src = SSX_GFX_BLEND_DST_COLOR; dst = SSX_GFX_BLEND_ONE; rgbFromAlpha = true; break;    // Cd * As + Cd
    case 11:
        src = SSX_GFX_BLEND_CONSTANT;
        dst = SSX_GFX_BLEND_ONE_MINUS_CONSTANT;
        fixAlpha = fix / 128.0f;
        break;
    case 12: src = SSX_GFX_BLEND_CONSTANT; dst = SSX_GFX_BLEND_ONE; fixAlpha = fix / 128.0f; break; // Cs * FIX + Cd
    case 13:
    case 14: src = SSX_GFX_BLEND_SRC_ALPHA; dst = SSX_GFX_BLEND_ZERO; break;                        // Cs * As
    case 16: src = SSX_GFX_BLEND_DST_ALPHA; dst = SSX_GFX_BLEND_ZERO; break;                        // Cs * Ad
    case 17: src = SSX_GFX_BLEND_DST_ALPHA; dst = SSX_GFX_BLEND_ONE; break;                         // Cs * Ad + Cd
    case 5:
    default: src = SSX_GFX_BLEND_SRC_ALPHA; dst = SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA; break;         // (Cs - Cd) * As + Cd
    }
    if (mode == 15 || (mode >= 18 && mode != 21)) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            PORT_LOGW("renderer: blend mode %d has no ALPHA setting on the PS2; drawn as mode 5", mode);
        }
    }
    d.blend = 1;
    d.blend_op = op;
    d.blend_src = src;
    d.blend_dst = dst;
    d.alpha_op = SSX_GFX_BLEND_ADD;
    d.alpha_src = SSX_GFX_BLEND_ONE;
    d.alpha_dst = SSX_GFX_BLEND_ZERO;
    d.blend_constant = fixAlpha > 1.0f ? 1.0f : fixAlpha;
    d.rgb_from_alpha = rgbFromAlpha ? 1 : 0;
}

// A queued draw's state as the host's (indices filled in by the caller).
SsxGfxDraw host_draw(cPS2TexMan* texMan, const Draw& q, bool toTexture)
{
    SsxGfxDraw d;
    memset(&d, 0, sizeof(d));
    unsigned int w0 = q.words[0];
    unsigned int w1 = q.words[1];
    memcpy(d.scissor, q.scissor, sizeof(d.scissor));
    if (d.scissor[2] <= 0 || d.scissor[3] <= 0) {
        // An empty scissor draws nothing (a w of 0 would mean "no scissor" to the host).
        d.scissor[2] = d.scissor[3] = 0;
        d.scissor[0] = d.scissor[1] = -1;
    }

    // Depth (texture targets have no z buffer).
    int ztst = (w1 >> 23) & 3;
    bool zmask = ((w1 >> 22) & 1) != 0;
    if (toTexture) {
        d.depth_test = SSX_GFX_COMPARE_ALWAYS;
        d.depth_write = 0;
    } else {
        d.depth_test = ztst == 1 ? SSX_GFX_COMPARE_LESS_EQUAL : ztst == 0 ? SSX_GFX_COMPARE_LESS
                                                                          : SSX_GFX_COMPARE_ALWAYS;
        d.depth_write = zmask ? 0 : 1;
    }

    blend_mode((w1 >> 2) & 0x1F, (w0 >> 12) & 0xFF, d);
    if (!toTexture) {
        d.dest_alpha_test = (uint8_t)q.destAlpha;
        if (q.keepAlpha) {
            d.alpha_src = SSX_GFX_BLEND_ZERO;
            d.alpha_dst = SSX_GFX_BLEND_ONE;
        }
        if (q.visible.w > 0) {
            d.visible_rect[0] = (float)(q.visible.x + screen_margin());
            d.visible_rect[1] = (float)q.visible.y;
            d.visible_rect[2] = (float)q.visible.w;
            d.visible_rect[3] = (float)q.visible.h;
            // Half a z unit of slack: the depth buffer's floats round.
            d.visible_depth = 1.0f - (q.visible.z + 0.5f) / kZMax;
        }
    }

    // AFAIL is FB_ONLY: with depth writes off a failing pixel is drawn anyway, so the test only matters with them on.
    int atst = (w1 >> 20) & 3;
    d.alpha_test = SSX_GFX_COMPARE_ALWAYS;
    if (!toTexture && !zmask) {
        d.alpha_test = atst == 2 ? SSX_GFX_COMPARE_LESS : atst == 3 ? SSX_GFX_COMPARE_GREATER : SSX_GFX_COMPARE_ALWAYS;
    }
    d.alpha_ref = (float)((w1 >> 12) & 0xFF) / 255.0f;
    d.alpha_scale = toTexture ? 1.0f : kGsUnit;
    d.colour_scale = kGsUnit;

    d.texture0 = -1;
    d.texture1 = -1;
    Texture* t = nullptr;
    if (q.button) {
        ButtonPrompts::set(d, q.button - 1);
    } else if (q.textured && q.texid[0] >= 0) {
        t = ensure_texture(texMan, q.texid[0]);
        if (!t) {
            static bool warned = false;
            if (!warned) {
                warned = true;
                PORT_LOGW("renderer: a draw uses texture %d, which is not there", q.texid[0]);
            }
        }
    }
    if (t) {
        tPS2TexInfo* info = texMan->m_pTexInfo[q.texid[0]].pTexInfo;
        d.texture0 = q.texid[0];
        set_sampling(t, (w0 >> 2) & 3, info->mTex1.MMIN, info->mTex1.MMAG, &d.wrap_u, &d.wrap_v, &d.linear_min,
                     &d.linear_mag, &d.mipmap);
        if (t->target) {
            // A texture drawn into (a rider's shadow, a screen grab) is held at the frame's extra resolution by the
            // host and is stretched over the ground or the screen: filtered, it stays smooth instead of blocky.
            d.linear_min = 1;
            d.linear_mag = 1;
        }
        d.combine = (uint8_t)info->mTex0.TFX;
        d.texture_alpha = info->mTex0.TCC ? 1 : 0;
    }
    // The light map (texture 1, always clamped).
    if (q.lightmap && q.texid[1] >= 0) {
        if (Texture* lm = ensure_texture(texMan, q.texid[1])) {
            tPS2TexInfo* lmInfo = texMan->m_pTexInfo[q.texid[1]].pTexInfo;
            uint8_t wu, wv;
            set_sampling(lm, 3, lmInfo->mTex1.MMIN, lmInfo->mTex1.MMAG, &wu, &wv, &d.linear_min1, &d.linear_mag1,
                         &d.mipmap1);
            d.texture1 = q.texid[1];
            d.lightmap = 1;
        }
    }
    return d;
}

// A queued mesh as a host draw of its own; more may be added to it.
SsxGfxDraw skin_draw(cPS2TexMan* texMan, const Draw& q, bool toTexture)
{
    State& s = S();
    SsxGfxDraw d = host_draw(texMan, q, toTexture);
    d.first_skin = (uint32_t)s.outSkins.size();
    d.skin_count = 1;
    s.outSkins.push_back(s.skins[q.skin]);
    return d;
}

// AFAIL FB_ONLY for a draw with an alpha test: the pixels that fail it are drawn too, they only leave the depth as it
// is (the lenses of glasses, whose alpha is under the test's). The host drops them, so they are drawn again by
// themselves, after the others. False when there is nothing to draw again.
bool failing_pixels(const SsxGfxDraw& d, SsxGfxDraw& out)
{
    if (d.alpha_test == SSX_GFX_COMPARE_ALWAYS || (d.index_count == 0 && d.skin_count == 0)) return false;
    // Blended by an alpha of 0 they change nothing.
    if (d.alpha_test == SSX_GFX_COMPARE_GREATER && d.alpha_ref <= 0.0f && d.blend &&
        d.blend_src == SSX_GFX_BLEND_SRC_ALPHA &&
        (d.blend_dst == SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA || d.blend_dst == SSX_GFX_BLEND_ONE)) {
        return false;
    }
    out = d;
    out.alpha_test = d.alpha_test == SSX_GFX_COMPARE_GREATER ? SSX_GFX_COMPARE_LESS_EQUAL : SSX_GFX_COMPARE_GREATER_EQUAL;
    out.depth_write = 0;
    return true;
}

// A game vertex in the host's terms (see host_api.h): depth 0..1, colours 0..1, and for texture targets the rows the
// other way up (the GL renderer drew textures with clip y down so that GL's bottom row was the texture's top).
// The two have their fields in the same order, so they convert four floats at a time.
static_assert(sizeof(Vertex) == sizeof(SsxGfxVertex) && sizeof(Vertex) == 48 &&
                  offsetof(Vertex, r) == offsetof(SsxGfxVertex, r) && offsetof(Vertex, s1) == offsetof(SsxGfxVertex, u1),
              "vertex layouts");
void host_vertices(const Vertex* v, SsxGfxVertex* o, int count, bool toTexture)
{
    const __m128 yScale = _mm_setr_ps(1.0f, toTexture ? -1.0f : 1.0f, 0.5f, 1.0f);
    const __m128 halfW = _mm_setr_ps(0.0f, 0.0f, 0.5f, 0.0f);
    const float byte = 1.0f / 255.0f;
    const __m128 stScale = _mm_setr_ps(1.0f, 1.0f, byte, byte);
    const __m128 baScale = _mm_setr_ps(byte, byte, 1.0f, 1.0f);
    for (int i = 0; i < count; i++) {
        const float* in = &v[i].x;
        float* out = &o[i].x;
        const __m128 p = _mm_loadu_ps(in);
        _mm_storeu_ps(out, _mm_add_ps(_mm_mul_ps(p, yScale), _mm_mul_ps(_mm_shuffle_ps(p, p, _MM_SHUFFLE(3, 3, 3, 3)), halfW)));
        _mm_storeu_ps(out + 4, _mm_mul_ps(_mm_loadu_ps(in + 4), stScale));
        _mm_storeu_ps(out + 8, _mm_mul_ps(_mm_loadu_ps(in + 8), baScale));
    }
}

// Splits work measured in vertices (count(i) for item i of n) into runs of about kChunk and does each run in turn on the
// workers.
template <class Count, class Run>
void parallel_vertices(int n, Count count, Run run)
{
    const int kChunk = 2048;
    static port::sys_vector<int> starts;
    starts.clear();
    int sum = kChunk;
    for (int i = 0; i < n; i++) {
        if (sum >= kChunk) {
            starts.push_back(i);
            sum = 0;
        }
        sum += count(i);
    }
    const int chunks = (int)starts.size();
    const int* at = starts.data();
    port::parallel_for(chunks, [&](int c) {
        const int end = c + 1 < chunks ? at[c + 1] : n;
        for (int i = at[c]; i < end; i++) run(i);
    });
}

void run_jobs()
{
    PORT_PROFILE("vertex jobs");
    State& s = S();
    parallel_vertices((int)s.jobs.size(), [&](int i) { return s.jobs[i].count; },
                      [&](int i) { s.jobs[i].run(s.jobs[i], &s.vertices[s.jobs[i].first]); });
    s.jobs.clear();
}

void run_copies()
{
    PORT_PROFILE("vertex copies");
    State& s = S();
    parallel_vertices((int)s.copies.size(), [&](int i) { return s.copies[i].count; }, [&](int i) {
        const State::Copy& c = s.copies[i];
        host_vertices(&s.vertices[c.first], &s.outVertices[c.out], c.count, c.toTexture);
    });
    s.copies.clear();
}

// Copies a queued draw's vertices out and adds its indices (triangle lists; strips turned into triangles, culling
// is off so their winding doesn't matter; line strips as segment pairs).
void emit_indices(const Draw& q, bool toTexture)
{
    State& s = S();
    uint32_t base = (uint32_t)s.outVertices.size();
    s.outVertices.resize(base + q.count);
    s.copies.push_back({q.first, base, q.count, toTexture}); // the vertices themselves: run_copies
    const size_t start = s.outIndices.size();
    s.outIndices.resize(start + (size_t)q.count * 3); // at most; cut down below
    uint32_t* const first = s.outIndices.data() + start;
    uint32_t* out = first;
    if (q.primitive == kLineStrip) {
        for (int k = 0; k + 1 < q.count; k++) {
            *out++ = base + k;
            *out++ = base + k + 1;
        }
    } else if (q.primitive == kTriangleStrip) {
        uint32_t at = base;
        for (int strip = 0; strip < (q.stripCount > 0 ? q.stripCount : 1); strip++) {
            const int len = q.stripCount > 0 ? s.stripLengths[q.firstStrip + strip] : q.count;
            for (int k = 0; k + 2 < len; k++) {
                *out++ = at + k;
                *out++ = at + k + 1;
                *out++ = at + k + 2;
            }
            at += len;
        }
    } else {
        for (int k = 0; k + 2 < q.count; k += 3) {
            *out++ = base + k;
            *out++ = base + k + 1;
            *out++ = base + k + 2;
        }
    }
    s.outIndices.resize(start + (out - first));
}

// Adds a host draw to the frame, joining the last DRAWS pass when it is for the same target.
void push_draw(const SsxGfxDraw& d, int target)
{
    State& s = S();
    if (d.index_count == 0 && d.skin_count == 0) {
        return;
    }
    s.outDraws.push_back(d);
    if (!s.outPasses.empty() && s.outPasses.back().kind == SSX_GFX_PASS_DRAWS && s.outPasses.back().target == target &&
        s.outPasses.back().first + s.outPasses.back().count == s.outDraws.size() - 1) {
        s.outPasses.back().count++;
        return;
    }
    SsxGfxPass p;
    memset(&p, 0, sizeof(p));
    p.kind = SSX_GFX_PASS_DRAWS;
    p.target = target;
    p.first = (uint32_t)s.outDraws.size() - 1;
    p.count = 1;
    s.outPasses.push_back(p);
}

void push_pass(const SsxGfxPass& p)
{
    S().outPasses.push_back(p);
}

// The frame's clear (the last flip's colour, alpha 0x80) at the start of each frame.
void start_frame()
{
    State& s = S();
    if (s.started) {
        return;
    }
    s.started = true;
    SsxGfxPass p;
    memset(&p, 0, sizeof(p));
    p.kind = SSX_GFX_PASS_CLEAR;
    p.target = -1;
    p.colour[0] = (s.clearColour & 0xFF) / 255.0f;
    p.colour[1] = ((s.clearColour >> 8) & 0xFF) / 255.0f;
    p.colour[2] = ((s.clearColour >> 16) & 0xFF) / 255.0f;
    p.colour[3] = 128.0f / 255.0f;
    push_pass(p);
}

void push_fog_passes()
{
    State& s = S();
    for (const FogPass& f : s.fogPasses) {
        SsxGfxPass p;
        memset(&p, 0, sizeof(p));
        p.kind = SSX_GFX_PASS_FOG;
        p.target = -1;
        memcpy(p.rect, f.rect, sizeof(p.rect));
        // BuildDepthFogTable's index is the GS z's top byte (z >> 8): z is (1 - depth) * kZMax.
        p.fog_index_scale = kZMax / 256.0f;
        p.fog_near = (float)f.nearIndex;
        p.fog_far = (float)f.farIndex;
        if (f.exponent == SSX_GFX_FOG_SMOOTH) {
            p.fog_near = f.smoothNear;
            p.fog_far = f.smoothFar;
        }
        p.fog_exponent = f.exponent;
        p.fog_density = f.density;
        memcpy(p.colour, f.colour, sizeof(f.colour));
        push_pass(p);
    }
    s.fogPasses.clear();
}

void push_tint_passes()
{
    State& s = S();
    for (const TintPass& t : s.tintPasses) {
        SsxGfxPass p;
        memset(&p, 0, sizeof(p));
        p.kind = SSX_GFX_PASS_TINT;
        p.target = -1;
        memcpy(p.rect, t.rect, sizeof(p.rect));
        memcpy(p.tint_scale, t.scale, sizeof(p.tint_scale));
        memcpy(p.tint_add, t.add, sizeof(p.tint_add));
        p.colour[3] = 128.0f / 255.0f;
        push_pass(p);
    }
    s.tintPasses.clear();
}

// The light glow's four levels: host textures past the texture manager's ids.
const int kGlowTexture = 16300;
static_assert(kGlowTexture + 4 <= SSX_GFX_MAX_TEXTURES && kGlowTexture >= kMaxTextures, "glow textures");

SsxGfxDraw glow_draw()
{
    SsxGfxDraw d;
    memset(&d, 0, sizeof(d));
    d.texture0 = -1;
    d.texture1 = -1;
    d.combine = SSX_GFX_COMBINE_MODULATE;
    d.wrap_u = d.wrap_v = SSX_GFX_WRAP_CLAMP;
    d.linear_min = d.linear_mag = 1;
    d.alpha_test = SSX_GFX_COMPARE_ALWAYS;
    d.depth_test = SSX_GFX_COMPARE_ALWAYS;
    d.colour_scale = kGsUnit;
    d.alpha_scale = 1.0f;
    // The GS passes leave alpha alone (their FRAME masks it).
    d.alpha_op = SSX_GFX_BLEND_ADD;
    d.alpha_src = SSX_GFX_BLEND_ZERO;
    d.alpha_dst = SSX_GFX_BLEND_ONE;
    return d;
}

// One quad of a glow step into target (a glow level or the frame, -1) over pixels x0..x1, y0..y1 of a w x h target,
// sampling u0..u1, v0..v1, in GS colour grey.
void glow_quad(SsxGfxDraw d, int target, int w, int h, float x0, float y0, float x1, float y1, float u0, float v0,
               float u1, float v1, int grey)
{
    State& s = S();
    uint32_t base = (uint32_t)s.outVertices.size();
    const float xs[4] = {x0, x1, x0, x1}, ys[4] = {y0, y0, y1, y1};
    const float us[4] = {u0, u1, u0, u1}, vs[4] = {v0, v0, v1, v1};
    for (int k = 0; k < 4; k++) {
        SsxGfxVertex o;
        memset(&o, 0, sizeof(o));
        o.x = xs[k] * 2.0f / (float)w - 1.0f;
        o.y = 1.0f - ys[k] * 2.0f / (float)h;
        o.w = 1.0f;
        o.u = us[k];
        o.v = vs[k];
        o.r = o.g = o.b = (float)grey / 255.0f;
        o.a = 1.0f;
        s.outVertices.push_back(o);
    }
    d.first_index = (uint32_t)s.outIndices.size();
    const uint32_t idx[6] = {0, 1, 2, 2, 1, 3};
    for (uint32_t i : idx) s.outIndices.push_back(base + i);
    d.index_count = 6;
    push_draw(d, target);
}

// The light glow, as QueueGlowPass: the view captured into the first level, the threshold taken off, then each level
// added over the view and blurred into the next (half the size, four taps at the jitter offset), the last added too.
void push_glow_passes()
{
    State& s = S();
    for (const GlowPass& g : s.glowPasses) {
        int sizes[4];
        for (int l = 0; l < 4; l++) {
            sizes[l] = g.size >> l < 1 ? 1 : g.size >> l;
            if (s.glowSize[l] != sizes[l]) {
                SsxGfxTextureCommand c = {};
                c.op = SSX_GFX_TEXTURE_CREATE;
                c.id = kGlowTexture + l;
                c.width = c.height = sizes[l];
                c.render_target = 1;
                push_texture_command(c);
                s.glowSize[l] = sizes[l];
            }
        }
        // QueueOffsetBlur from the frame (one tap, no offset): the view modulated by captureGrey.
        SsxGfxPass p;
        memset(&p, 0, sizeof(p));
        p.kind = SSX_GFX_PASS_CAPTURE;
        p.target = kGlowTexture;
        memcpy(p.rect, g.rect, sizeof(p.rect));
        p.colour[0] = p.colour[1] = p.colour[2] = (float)g.captureGrey / 128.0f;
        p.colour[3] = 1.0f;
        push_pass(p);
        // QueueGreySubtract: (Cd - grey) * FIX.
        {
            SsxGfxDraw d = glow_draw();
            d.blend = 1;
            d.blend_op = SSX_GFX_BLEND_REVERSE_SUBTRACT;
            d.blend_src = SSX_GFX_BLEND_ONE;
            d.blend_dst = SSX_GFX_BLEND_ONE;
            glow_quad(d, kGlowTexture, sizes[0], sizes[0], 0, 0, (float)sizes[0], (float)sizes[0], 0, 0, 1, 1,
                      g.threshold);
            if (g.thresholdFix != 128) {
                d.blend_op = SSX_GFX_BLEND_ADD;
                d.blend_src = SSX_GFX_BLEND_ZERO;
                d.blend_dst = SSX_GFX_BLEND_CONSTANT;
                d.blend_constant = (float)g.thresholdFix / 128.0f;
                glow_quad(d, kGlowTexture, sizes[0], sizes[0], 0, 0, (float)sizes[0], (float)sizes[0], 0, 0, 1, 1, 128);
            }
        }
        // QueueTextureAdd: the frame times FIX plus the level modulated by its strength.
        auto add = [&](int level) {
            if (g.strength[level] == 0) {
                return;
            }
            SsxGfxDraw d = glow_draw();
            d.texture0 = kGlowTexture + level;
            d.texture_alpha = 0;
            d.blend = 1;
            d.blend_op = SSX_GFX_BLEND_ADD;
            d.blend_src = SSX_GFX_BLEND_ONE;
            d.blend_dst = SSX_GFX_BLEND_CONSTANT;
            d.blend_constant = (float)g.frameFix / 128.0f;
            memcpy(d.scissor, g.rect, sizeof(d.scissor));
            glow_quad(d, -1, s.frameWidth, s.frameHeight, (float)g.rect[0], (float)g.rect[1],
                      (float)(g.rect[0] + g.rect[2]), (float)(g.rect[1] + g.rect[3]), 0, 0, 1, 1, g.strength[level]);
        };
        for (int l = 0; l < 3; l++) {
            add(l);
            // QueueOffsetBlur into the next level: the taps at (-o, -o), (+o, +o), (+o, -o), (-o, +o) over the
            // level shrunk by o at each side, the first replacing, the others added.
            float o = (float)g.jitter / 16.0f / (float)sizes[l];
            const float dx[4] = {-1, 1, 1, -1}, dy[4] = {-1, 1, -1, 1};
            for (int t = 0; t < 4; t++) {
                SsxGfxDraw d = glow_draw();
                d.texture0 = kGlowTexture + l;
                d.texture_alpha = 0;
                if (t > 0) {
                    d.blend = 1;
                    d.blend_op = SSX_GFX_BLEND_ADD;
                    d.blend_src = SSX_GFX_BLEND_ONE;
                    d.blend_dst = SSX_GFX_BLEND_ONE;
                }
                float n = (float)sizes[l + 1];
                glow_quad(d, kGlowTexture + l + 1, sizes[l + 1], sizes[l + 1], 0, 0, n, n, o + dx[t] * o,
                          o + dy[t] * o, 1.0f - o + dx[t] * o, 1.0f - o + dy[t] * o, g.tapGrey);
            }
        }
        add(3);
    }
    s.glowPasses.clear();
}

struct GroupKey {
    int words[4];
    int tex;
    int view;
    int flags; // destAlpha | keepAlpha << 3 | step << 4
    bool operator==(const GroupKey& o) const
    {
        return memcmp(words, o.words, sizeof(words)) == 0 && tex == o.tex && view == o.view && flags == o.flags;
    }
};

struct GroupKeyHash {
    size_t operator()(const GroupKey& k) const
    {
        uint64_t h = 1469598103934665603ull;
        const int* v = k.words;
        for (int i = 0; i < 7; i++) {
            h = (h ^ (uint32_t)(i < 4 ? v[i] : i == 4 ? k.tex : i == 5 ? k.view : k.flags)) * 1099511628211ull;
        }
        return (size_t)h;
    }
};

} // namespace

int g_target_id = -1, g_target_width = 512, g_target_height = 448;

namespace {

// The host frame's width for a screen of width x height shown at 4:3, widened (whole pixels in pairs, so the screen
// stays centred) to show at aspect. Narrower shapes keep the screen's width; the host then squeezes it.
int widened_width(int width, int height, float aspect)
{
    (void)height;
    float wide = (float)width * aspect * 0.75f;
    int w = 2 * (int)(wide * 0.5f + 0.5f);
    return w > width ? (w < 4 * width ? w : 4 * width) : width;
}

// A rectangle in the game's screen pixels as the host frame's: a 3D view's is widened (view_margin), any other moves
// over by the margin, so it stays where it was on the centred screen.
void widen_rect(const State& s, int* rect)
{
    int pad = (s.frameWidth - s.screenWidth) >> 1;
    if (pad <= 0 || rect[2] <= 0) {
        return;
    }
    const int left = view_margin(rect, false), right = view_margin(rect, true);
    if (left && right) {
        rect[0] = 0;
        rect[2] = s.frameWidth;
    } else {
        rect[0] += pad - left;
        rect[2] += left + right;
    }
}

} // namespace

// What the frame shows at the sides of the screen has to pass the game's visibility tests too (vu0micro.h).
static void widen_culling(const State& s)
{
    gVu0ClipWiden = s.screenWidth > 0 ? (float)s.frameWidth / (float)s.screenWidth : 1.0f;
    gVu0CullOff = PORT_ENV_ONCE("SSX3AR_NO_CULLING");
}

int view_margin(const int* rect, bool right)
{
    const State& s = S();
    const bool atLeft = rect[0] <= 0, atRight = rect[0] + rect[2] >= s.screenWidth;
    const bool half = rect[2] == s.screenWidth / 2 && rect[1] <= 0 && rect[1] + rect[3] >= s.frameHeight;
    if (!(atLeft && atRight) && !half) {
        return 0;
    }
    return (right ? atRight : atLeft) ? screen_margin() : 0;
}

int screen_margin()
{
    const State& s = S();
    return (s.frameWidth - s.screenWidth) >> 1;
}

// For the UI's anchors (ps2/ui.h): screen_margin in the units of the 640-wide UI.
float ui_margin()
{
    const State& s = S();
    return s.screenWidth > 0 ? (float)screen_margin() * 640.0f / (float)s.screenWidth : 0.0f;
}

void set_display_aspect(float aspect)
{
    State& s = S();
    int w = widened_width(s.screenWidth, s.frameHeight, aspect > 0.0f ? aspect : 4.0f / 3.0f);
    if (w == s.frameWidth) {
        return;
    }
    s.frameWidth = w;
    if (s.target < 0) {
        s.targetWidth = w;
        g_target_width = w;
    }
    widen_culling(s);
}

void set_frame_size(int width, int height)
{
    State& s = S();
    if (width > 0 && height > 0) {
        s.frameWidth = widened_width(width, height, display_aspect());
        s.screenWidth = width;
        s.frameHeight = height;
        widen_culling(s);
        if (s.target < 0) {
            s.targetWidth = s.frameWidth;
            s.targetHeight = height;
        }
    }
    g_target_id = s.target;
    g_target_width = s.targetWidth;
    g_target_height = s.targetHeight;
}

void set_target(int textureId, int width, int height)
{
    State& s = S();
    s.target = textureId;
    if (textureId < 0) {
        s.targetWidth = s.frameWidth;
        s.targetHeight = s.frameHeight;
    } else {
        s.targetWidth = width;
        s.targetHeight = height;
    }
    g_target_id = s.target;
    g_target_width = s.targetWidth;
    g_target_height = s.targetHeight;
}

int current_target()
{
    return S().target;
}

namespace {

// A draw of the current target with the state it is queued with, without vertices.
Draw make_draw(const sDrawState& state, int viewState, int scissorX, int scissorY, int scissorW, int scissorH, bool textured)
{
    State& s = S();
    Draw d;
    memset(&d, 0, sizeof(d));
    d.kind = kOpDraw;
    memcpy(d.words, &state, sizeof(d.words));
    d.texid[0] = state.m_textureState.m_texid[0];
    d.texid[1] = state.m_textureState.m_texid[1];
    d.view = viewState;
    d.target = s.target;
    d.scissor[0] = scissorX;
    d.scissor[1] = scissorY;
    d.scissor[2] = scissorW;
    d.scissor[3] = scissorH;
    if (s.target < 0) {
        widen_rect(s, d.scissor);
    }
    d.textured = textured;
    d.skin = -1;
    d.lightmap = lightmap_next;
    d.overlay = overlay_next;
    d.late = late_next;
    d.destAlpha = dest_alpha_next;
    d.step = step_next;
    d.keepAlpha = keep_alpha_next;
    d.visible = visible_next;
    return d;
}

} // namespace

Vertex* add_draw(const sDrawState& state, int viewState, int scissorX, int scissorY, int scissorW, int scissorH,
                 Primitive primitive, bool textured, int count)
{
    State& s = S();
    if (count <= 0) {
        static Vertex scratch[4];
        return scratch;
    }
    Draw d = make_draw(state, viewState, scissorX, scissorY, scissorW, scissorH, textured);
    d.primitive = primitive;
    d.first = (int)s.vertices.size();
    d.count = count;
    s.draws.push_back(d);
    s.vertices.resize(s.vertices.size() + count);
    return &s.vertices[d.first];
}

void add_skin(const sDrawState& state, int viewState, int scissorX, int scissorY, int scissorW, int scissorH, bool textured,
              const SsxGfxSkin& skin)
{
    State& s = S();
    Draw d = make_draw(state, viewState, scissorX, scissorY, scissorW, scissorH, textured);
    d.primitive = kTriangles;
    d.skin = (int)s.skins.size();
    s.skins.push_back(skin);
    s.draws.push_back(d);
}

int add_mesh(const SsxGfxMeshVertex* vertices, int vertexCount, const uint32_t* indices, int indexCount,
             const float* morphs, int morphCount)
{
    State& s = S();
    int id;
    if (s.freeMeshes.empty()) {
        id = s.meshCount++;
    } else {
        id = s.freeMeshes.back();
        s.freeMeshes.pop_back();
    }
    s.meshData.emplace_back();
    MeshData& data = s.meshData.back();
    data.vertices.assign(vertices, vertices + vertexCount);
    data.indices.assign(indices, indices + indexCount);
    if (morphCount > 0) data.morphs.assign(morphs, morphs + (size_t)vertexCount * morphCount * 4);
    // Moving the data to another list leaves its memory where it is, so these stay good.
    SsxGfxMeshCommand c = {};
    c.id = id;
    c.vertex_count = (uint32_t)vertexCount;
    c.vertices = data.vertices.data();
    c.index_count = (uint32_t)indexCount;
    c.indices = data.indices.data();
    c.morph_count = (uint32_t)morphCount;
    c.morphs = data.morphs.data();
    s.meshCommands.push_back(c);
    return id;
}

void remove_mesh(int id)
{
    S().removedMeshes.push_back(id);
}

float* add_rows(int count, uint32_t* first)
{
    State& s = S();
    const size_t at = s.rows.size();
    s.rows.resize(at + (size_t)count * 4);
    *first = (uint32_t)(at / 4);
    return &s.rows[at];
}

void bone_rows(float* rows, const float (*toClip)[4], const float (*turn)[4])
{
    // As host_vertices does to each vertex: y the other way up for texture targets, z 0..1.
    const __m128 scale = _mm_setr_ps(1.0f, target_is_texture() ? -1.0f : 1.0f, 0.5f, 1.0f);
    const __m128 halfW = _mm_setr_ps(0.0f, 0.0f, 0.5f, 0.0f);
    for (int i = 0; i < 4; i++) {
        const __m128 p = _mm_loadu_ps(toClip[i]);
        _mm_storeu_ps(rows + i * 4, _mm_add_ps(_mm_mul_ps(p, scale), _mm_mul_ps(_mm_shuffle_ps(p, p, _MM_SHUFFLE(3, 3, 3, 3)), halfW)));
    }
    memcpy(rows + 16, turn, 12 * sizeof(float));
}

void split_strips(const int* lengths, int strips)
{
    State& s = S();
    s.draws.back().firstStrip = (int)s.stripLengths.size();
    s.draws.back().stripCount = strips;
    s.stripLengths.insert(s.stripLengths.end(), lengths, lengths + strips);
}

void add_vertex_job(const VertexJob& job)
{
    State& s = S();
    s.jobs.push_back(job);
    s.jobs.back().first = s.draws.back().first;
    s.jobs.back().count = s.draws.back().count;
}

void add_clear(int textureId, const float rgba[4])
{
    State& s = S();
    Draw d;
    memset(&d, 0, sizeof(d));
    d.kind = kOpClear;
    d.target = textureId;
    memcpy(d.colour, rgba, sizeof(d.colour));
    s.draws.push_back(d);
}

void add_screen_grab(int textureId)
{
    State& s = S();
    Draw d;
    memset(&d, 0, sizeof(d));
    d.kind = kOpGrab;
    d.target = textureId;
    s.draws.push_back(d);
}

void gs_to_clip(float x16, float y16, float z, Vertex& out)
{
    State& s = S();
    float w = (float)s.targetWidth;
    float h = (float)s.targetHeight;
    float px = x16 * (1.0f / 16.0f) - (2048.0f - (float)(s.targetWidth >> 1));
    float py = y16 * (1.0f / 16.0f) - (2048.0f - (float)(s.targetHeight >> 1));
    out.x = px * 2.0f / w - 1.0f;
    out.y = s.target >= 0 ? py * 2.0f / h - 1.0f : 1.0f - py * 2.0f / h;
    out.z = 1.0f - 2.0f * z / kZMax;
    out.w = 1.0f;
}

void texture_added(int id, int width, int height)
{
    State& s = S();
    if (id < 0 || id >= kMaxTextures) {
        return;
    }
    std::lock_guard<std::mutex> lock(s.texLock);
    Texture& t = s.textures[id];
    t.valid = true;
    t.dirty = true;
    t.width = width;
    t.height = height;
}

void texture_changed(int id)
{
    State& s = S();
    if (id < 0 || id >= kMaxTextures) {
        return;
    }
    std::lock_guard<std::mutex> lock(s.texLock);
    s.textures[id].dirty = true;
}

void texture_layers(int id, const std::vector<SsxGfxPictureLayer>* layers)
{
    State& s = S();
    if (id < 0 || id >= kMaxTextures) {
        return;
    }
    std::lock_guard<std::mutex> lock(s.texLock);
    Texture& t = s.textures[id];
    t.dirty = t.dirty || t.layers != layers;
    t.layers = layers;
}

void texture_removed(int id)
{
    State& s = S();
    if (id < 0 || id >= kMaxTextures) {
        return;
    }
    std::lock_guard<std::mutex> lock(s.texLock);
    Texture& t = s.textures[id];
    if (t.created) {
        s.pendingDestroys.push_back(id);
    }
    t = Texture();
}

namespace {
unsigned g_frameCount = 0;
}

unsigned frame_count() { return g_frameCount; }

void reset_frame()
{
    g_frameCount++;
    State& s = S();
    s.draws.clear();
    s.vertices.clear();
    s.stripLengths.clear();
    s.skins.clear();
    s.jobs.clear();
    s.fogPasses.clear();
    s.tintPasses.clear();
    s.glowPasses.clear();
}

void add_fog_pass(const FogPass& pass)
{
    State& s = S();
    s.fogPasses.push_back(pass);
    widen_rect(s, s.fogPasses.back().rect);
}

void add_glow_pass(const GlowPass& pass)
{
    State& s = S();
    s.glowPasses.push_back(pass);
    widen_rect(s, s.glowPasses.back().rect);
}

void add_tint_pass(const TintPass& pass)
{
    State& s = S();
    s.tintPasses.push_back(pass);
    widen_rect(s, s.tintPasses.back().rect);
}

namespace {

// Gives the queued rectangles that show a button of the game's the player's picture of it.
void swap_buttons()
{
    State& s = S();
    if (!s.buttons.begin_frame()) return;
    std::lock_guard<std::mutex> guard(s.buttonLock);
    if (s.buttonCells.empty()) return;
    for (Draw& d : s.draws) {
        if (d.kind != kOpDraw || d.target >= 0 || !d.textured || d.lightmap || d.skin >= 0 || d.primitive != kTriangleStrip ||
            d.count != 4 || d.stripCount > 1) {
            continue;
        }
        Vertex* v = &s.vertices[d.first];
        for (const State::ButtonCell& cell : s.buttonCells) {
            if (cell.texture != d.texid[0]) continue;
            const float w = cell.right - cell.left, h = cell.bottom - cell.top;
            float u[4], t[4];
            bool same = true;
            for (int i = 0; i < 4 && same; i++) {
                u[i] = (v[i].s - cell.left) / w;
                t[i] = (v[i].t - cell.top) / h;
                same = (fabsf(u[i]) < 0.1f || fabsf(u[i] - 1.0f) < 0.1f) && (fabsf(t[i]) < 0.1f || fabsf(t[i] - 1.0f) < 0.1f);
            }
            if (!same) continue;
            // The sides along which u and v change, as long as the player sees them: 512 x 448 pixels are 4:3.
            auto side = [&](int a, int b) {
                const float x = (v[b].x / v[b].w - v[a].x / v[a].w) * (float)s.frameWidth / 512.0f * (4.0f / 3.0f);
                const float y = v[b].y / v[b].w - v[a].y / v[a].w;
                return sqrtf(x * x + y * y);
            };
            const bool upright = fabsf(u[1] - u[0]) > 0.5f; // or turned a quarter
            const float across = side(0, upright ? 1 : 2), down = side(0, upright ? 2 : 1);
            if (down <= 0.0f || !s.buttons.ensure(cell.button,
                                    [&](size_t bytes) {
                                        s.pixels.emplace_back(bytes);
                                        return s.pixels.back().data();
                                    },
                                    push_texture_command)) {
                break;
            }
            for (int i = 0; i < 4; i++) {
                ButtonPrompts::fit(cell.button, across / down, u[i], t[i]);
                v[i].s = u[i];
                v[i].t = t[i];
            }
            d.button = 1 + cell.button;
            break;
        }
    }
}

} // namespace

void execute_frame(cPS2TexMan* texMan)
{
    State& s = S();
    start_frame();
    run_jobs();
    swap_buttons();
    {
        port::sys_vector<int> destroys;
        {
            std::lock_guard<std::mutex> lock(s.texLock);
            destroys.swap(s.pendingDestroys);
        }
        for (int id : destroys) {
            SsxGfxTextureCommand c = {};
            c.op = SSX_GFX_TEXTURE_DESTROY;
            c.id = id;
            push_texture_command(c);
        }
    }

    // Texture targets first, in the order they were queued.
    for (const Draw& d : s.draws) {
        if (d.target < 0) {
            continue;
        }
        Texture* t = ensure_texture(texMan, d.target);
        if (!t) {
            continue;
        }
        if (d.kind == kOpClear) {
            SsxGfxPass p;
            memset(&p, 0, sizeof(p));
            p.kind = SSX_GFX_PASS_CLEAR;
            p.target = d.target;
            // ShadowClearLockTexture leaves a one-pixel border.
            p.rect[0] = 1;
            p.rect[1] = 1;
            p.rect[2] = std::max(t->hostWidth - 2, 0);
            p.rect[3] = std::max(t->hostHeight - 2, 0);
            if (p.rect[2] == 0 || p.rect[3] == 0) {
                continue;
            }
            for (int c = 0; c < 4; c++) {
                p.colour[c] = d.colour[c] / 255.0f;
            }
            push_pass(p);
        } else if (d.kind == kOpGrab) {
            SsxGfxPass p;
            memset(&p, 0, sizeof(p));
            p.kind = SSX_GFX_PASS_GRAB;
            p.target = d.target;
            p.colour[3] = 128.0f / 255.0f;
            push_pass(p);
        } else if (d.skin >= 0) {
            // A rider's shadow is a dozen meshes in the same state.
            const size_t last = &d - s.draws.data();
            const Draw* before = last > 0 ? &s.draws[last - 1] : nullptr;
            if (before && before->kind == kOpDraw && before->skin >= 0 && before->target == d.target && !d.textured && !before->textured &&
                memcmp(before->words, d.words, sizeof(d.words)) == 0 &&
                memcmp(before->scissor, d.scissor, sizeof(d.scissor)) == 0 && !s.outDraws.empty()) {
                s.outSkins.push_back(s.skins[d.skin]);
                s.outDraws.back().skin_count++;
            } else {
                push_draw(skin_draw(texMan, d, true), d.target);
            }
        } else if (d.count > 0) {
            SsxGfxDraw hd = host_draw(texMan, d, true);
            hd.first_index = (uint32_t)s.outIndices.size();
            emit_indices(d, true);
            hd.index_count = (uint32_t)s.outIndices.size() - hd.first_index;
            hd.lines = d.primitive == kLineStrip ? 1 : 0;
            push_draw(hd, d.target);
        }
    }

    // The frame: the defer manager's order. Packets with the same draw state, textures and view state are drawn
    // together where the first of them sorts (cPS2DeferManager::SortPackets); slots are sorted by getSortKey
    // (RadixSortSlots, stable, unsigned).
    const long long orderStart = port_profile_clock();
    // The working memory is kept from frame to frame (thousands of draws a frame: making it anew each time showed up as
    // long frames).
    struct Group {
        GroupKey match;
        unsigned int key;
        int layer;
        int base;                    // overlay groups: the group they belong to; -1 for a base group
        int firstDraw, lastDraw;     // linked through nextDraw
        int firstOverlay, lastOverlay; // a base group's overlay groups (drawn right after it), through nextOverlay
        int nextOverlay;
        bool late;                   // its first draw was late (late_next)
    };
    static port::sys_vector<Group> groups;
    static port::sys_vector<int> nextDraw, table, order;
    groups.clear();
    nextDraw.assign(s.draws.size(), -1);
    size_t slots = 1024;
    while (slots < s.draws.size() * 2) slots *= 2;
    table.assign(slots, -1);
    // The group with this key under this base (-1: a base group); a new one, with no draws, when there is none yet.
    auto find_group = [&](const GroupKey& key, int base) {
        size_t at = GroupKeyHash()(key);
        at ^= (at >> 29) ^ ((size_t)(base + 1) * 0x9E3779B97F4A7C15ull >> 20);
        for (;; at++) {
            int& slot = table[at & (slots - 1)];
            if (slot < 0) {
                slot = (int)groups.size();
                groups.push_back({key, 0, 0, base, -1, -1, -1, -1, -1, false});
                return slot;
            }
            if (groups[slot].base == base && groups[slot].match == key) return slot;
        }
    };
    int lastBase = -1; // the group of the last non-overlay draw
    for (int i = 0; i < (int)s.draws.size(); i++) {
        const Draw& d = s.draws[i];
        if (d.target >= 0 || d.kind != kOpDraw) {
            continue;
        }
        tTexKeyPair pair;
        pair.set(d.texid[0], d.texid[1]);
        GroupKey key;
        memcpy(key.words, d.words, sizeof(key.words));
        key.tex = (int)pair.Value;
        key.view = d.view;
        key.flags = d.destAlpha | (d.keepAlpha ? 8 : 0) | d.step << 4;
        const bool overlay = d.overlay && lastBase >= 0;
        const int index = find_group(key, overlay ? lastBase : -1);
        Group& g = groups[index];
        if (g.firstDraw < 0) { // new
            if (overlay) {
                Group& b = groups[lastBase];
                g.layer = b.layer;
                (b.lastOverlay < 0 ? b.firstOverlay : groups[b.lastOverlay].nextOverlay) = index;
                b.lastOverlay = index;
            } else {
                sDrawState state;
                memcpy(&state, d.words, sizeof(d.words));
                state.m_textureState.m_texid[0] = d.texid[0];
                state.m_textureState.m_texid[1] = d.texid[1];
                cTexKey texKey;
                texKey.Value = pair.Value;
                g.key = (unsigned int)getSortKey(reinterpret_cast<const cDrawStateList*>(&state), texKey);
                g.layer = state.getDrawLayer();
                g.late = d.late;
            }
            g.firstDraw = i;
        } else {
            nextDraw[g.lastDraw] = i;
        }
        g.lastDraw = i;
        if (!overlay) lastBase = index;
    }
    // The order: base groups by sort key (the first queued first when equal), each followed by its overlay groups (in
    // the loop below). Late groups go after every other group below layer 5 (the lightning flash, which covers them), the
    // rest keep their order.
    order.clear();
    for (int i = 0; i < (int)groups.size(); i++) {
        if (groups[i].base < 0) order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        const Group &x = groups[a], &y = groups[b];
        return x.late != y.late ? y.late : x.key != y.key ? x.key < y.key : a < b;
    });
    auto firstLate = std::find_if(order.begin(), order.end(), [&](int g) { return groups[g].late; });
    auto fogPoint = std::find_if(order.begin(), firstLate, [&](int g) { return groups[g].layer >= 5; });
    std::rotate(fogPoint, firstLate, order.end());

    // Consecutive draws of a group with the same scissor and texturing go to the host as one draw (the PS2 sent
    // thousands of small packets a frame). The depth fog goes in after the draws below layer 6, glow and tint after
    // those below layer 9 (the HUD's layers stay untouched), as cPS2DeferManager::ProcessDS runs them between those
    // layers.
    static const int orderPiece = port_profile_piece("order");
    port_profile_add(orderPiece, orderStart);
    bool fogDone = false, tintDone = false;
    for (int b : order)
    // A base group, then its overlay groups.
    for (int gi = b; gi >= 0; gi = gi == b ? groups[b].firstOverlay : groups[gi].nextOverlay) {
        const Group& g = groups[gi];
        if (!fogDone && g.layer >= 6) {
            push_fog_passes();
            fogDone = true;
        }
        if (!tintDone && g.layer >= 9) {
            push_glow_passes();
            push_tint_passes();
            tintDone = true;
        }
        int open = -1;      // the draw in s.outDraws later ones may still join
        int openSource = -1; // the queued draw it was made from
        auto close = [&] {
            SsxGfxDraw failing;
            if (open >= 0 && failing_pixels(s.outDraws[open], failing)) push_draw(failing, -1);
            open = -1;
        };
        for (int i = g.firstDraw; i >= 0; i = nextDraw[i]) {
            const Draw& d = s.draws[i];
            if (d.count <= 0 && d.skin < 0) {
                continue;
            }
            if (d.primitive == kLineStrip) {
                close();
                SsxGfxDraw hd = host_draw(texMan, d, false);
                hd.first_index = (uint32_t)s.outIndices.size();
                emit_indices(d, false);
                hd.index_count = (uint32_t)s.outIndices.size() - hd.first_index;
                hd.lines = 1;
                push_draw(hd, -1);
                continue;
            }
            if (open >= 0) {
                const Draw& o = s.draws[openSource];
                if ((o.skin >= 0) != (d.skin >= 0) || o.textured != d.textured || o.button != d.button || o.lightmap != d.lightmap || o.destAlpha != d.destAlpha ||
                    o.keepAlpha != d.keepAlpha ||
                    memcmp(o.scissor, d.scissor, sizeof(o.scissor)) != 0 ||
                    memcmp(&o.visible, &d.visible, sizeof(o.visible)) != 0 || open != (int)s.outDraws.size() - 1) {
                    close();
                }
            }
            if (d.skin >= 0) {
                if (open < 0) {
                    push_draw(skin_draw(texMan, d, false), -1);
                    open = (int)s.outDraws.size() - 1;
                    openSource = i;
                } else {
                    s.outSkins.push_back(s.skins[d.skin]);
                    s.outDraws[open].skin_count++;
                }
            } else if (open < 0) {
                SsxGfxDraw hd = host_draw(texMan, d, false);
                hd.first_index = (uint32_t)s.outIndices.size();
                hd.index_count = 0;
                emit_indices(d, false);
                hd.index_count = (uint32_t)s.outIndices.size() - hd.first_index;
                push_draw(hd, -1);
                if (hd.index_count > 0) {
                    open = (int)s.outDraws.size() - 1;
                    openSource = i;
                }
            } else {
                emit_indices(d, false);
                s.outDraws[open].index_count = (uint32_t)s.outIndices.size() - s.outDraws[open].first_index;
            }
        }
        close();
    }
    if (!fogDone) {
        push_fog_passes();
    }
    if (!tintDone) {
        push_glow_passes();
        push_tint_passes();
    }
    run_copies();
    reset_frame();
}

void flip(const float scale[3], bool filter, bool skip, unsigned int clearColour)
{
    State& s = S();
    start_frame();
    SsxGfxFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.width = s.frameWidth;
    frame.height = s.frameHeight;
    for (int c = 0; c < 3; c++) {
        frame.display_scale[c] = filter ? scale[c] : 1.0f;
    }
    frame.skip = (!filter && skip) ? 1 : 0;
    frame.textures = s.texCommands.data();
    frame.texture_count = (uint32_t)s.texCommands.size();
    frame.vertices = s.outVertices.data();
    frame.vertex_count = (uint32_t)s.outVertices.size();
    frame.indices = s.outIndices.data();
    frame.index_count = (uint32_t)s.outIndices.size();
    frame.draws = s.outDraws.data();
    frame.draw_count = (uint32_t)s.outDraws.size();
    frame.passes = s.outPasses.data();
    frame.pass_count = (uint32_t)s.outPasses.size();
    frame.skins = s.outSkins.data();
    frame.skin_count = (uint32_t)s.outSkins.size();
    frame.rows = s.rows.data();
    frame.row_count = (uint32_t)(s.rows.size() / 4);
    frame.meshes = s.meshCommands.data();
    frame.mesh_count = (uint32_t)s.meshCommands.size();
    // The host takes the frame while the game goes on with the next one.
    s.shown.wait();
    s.shown.texCommands.swap(s.texCommands);
    s.shown.pixels.swap(s.pixels);
    s.shown.outVertices.swap(s.outVertices);
    s.shown.outIndices.swap(s.outIndices);
    s.shown.outDraws.swap(s.outDraws);
    s.shown.outPasses.swap(s.outPasses);
    s.shown.outSkins.swap(s.outSkins);
    s.shown.rows.swap(s.rows);
    s.shown.meshCommands.swap(s.meshCommands);
    s.shown.meshData.swap(s.meshData);
    s.shown.show(frame);
    set_display_aspect(display_aspect());

    s.texCommands.clear();
    s.pixels.clear();
    s.outVertices.clear();
    s.outIndices.clear();
    s.outDraws.clear();
    s.outPasses.clear();
    s.outSkins.clear();
    s.rows.clear();
    s.meshCommands.clear();
    s.meshData.clear();
    // The meshes let go of while that frame was made: gone from the next one on.
    for (int id : s.removedMeshes) {
        SsxGfxMeshCommand c = {};
        c.id = id;
        s.meshCommands.push_back(c);
        s.freeMeshes.push_back(id);
    }
    s.removedMeshes.clear();
    s.clearColour = clearColour;
    s.started = false;
}

} // namespace gfx
} // namespace port

float port_ui_shift = 0.0f;
float port_ui_margin() { return port::gfx::ui_margin(); }

void port_ui_picture(int texture, unsigned int hashName, float left, float top, float right, float bottom)
{
    static const struct {
        const char* name;
        int button;
    } kButtons[] = {
        {"x NML", SSX_BUTTON_SOUTH},        {"circle NML", SSX_BUTTON_EAST},   {"square NML", SSX_BUTTON_WEST},
        {"triangle NML", SSX_BUTTON_NORTH}, {"bsl1", SSX_BUTTON_LEFT_SHOULDER}, {"bsr1", SSX_BUTTON_RIGHT_SHOULDER},
        {"bsl2", SSX_BUTTON_LEFT_TRIGGER},  {"bsr2", SSX_BUTTON_RIGHT_TRIGGER}, {"dpad", SSX_BUTTON_DPAD},
    };
    if (texture < 0 || right <= left || bottom <= top) return;
    for (const auto& b : kButtons) {
        if (GetHashValue32(b.name) != hashName) continue;
        port::gfx::State& s = port::gfx::S();
        std::lock_guard<std::mutex> guard(s.buttonLock);
        s.buttonCells.push_back({texture, b.button, left, top, right, bottom});
        return;
    }
}

void port_ui_pictures_gone(int texture)
{
    port::gfx::State& s = port::gfx::S();
    std::lock_guard<std::mutex> guard(s.buttonLock);
    s.buttonCells.erase(std::remove_if(s.buttonCells.begin(), s.buttonCells.end(),
                                       [&](const port::gfx::State::ButtonCell& c) { return c.texture == texture; }),
                        s.buttonCells.end());
}
