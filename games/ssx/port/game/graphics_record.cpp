// The frame's draws as host commands (graphics_record.h).
//
// A draw's state comes from what the game set (current_state), field by field as cPS2DrawStateMan::SetupDrawState reads
// it (render/bxps2tex.cpp): the blend mode, the alpha and depth tests, the depth mask, clamping and
// the two texture ids. Colours stay the GS's raw values over 255 (128 is 1.0 for a texture's colour and every alpha),
// so draws scale by 255/128 (colour_scale, alpha_scale), as SSX 3's port does.
#include "graphics_record.h"

#include <stddef.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <unordered_map>
#include <string>
#include <array>
#include <chrono>
#include <math.h>
#include <vector>

#include "common.h"
#include "render/bxps2tex.h"
#include "render/graphicsman.h"

#include "../core/log.h"
#include "../vfs/game_files.h"
#include "graphics_mesh.h"
#include "graphics_native.h"
#include "ps2/tick.h"
#include "port_game.h"
#include "../../../common/port/button_prompts.h"

namespace port {
namespace gfx {
namespace {

constexpr float kRawToOne = 255.0f / 128.0f; // a raw GS value of 128 as 1.0

struct TextureRecord {
    const char* data = nullptr;
    const char* palette = nullptr;
    int width = 0, height = 0, format = -1;
    bool changed = true;
    bool seeThrough = false; // some of it is
    bool target = false; // a render target (set_target): drawn into by the host, never uploaded
};

struct State {
    std::vector<SsxGfxVertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<SsxGfxDraw> draws;
    std::vector<uint32_t> keys;               // each draw's sort key (sort_key)
    std::vector<uint32_t> blendKeys;          // of the draws made in two (split_see_through), the second's key; else 0
    int modelDistance = -1;                   // how far the model being drawn is (set_model_distance)
    std::vector<int> drawTargets;             // each draw's target: -1 the frame, else a texture
    int target = -1;                          // where draws go now (set_target)
    std::vector<int> targetOrder;             // the textures drawn into this frame, in the order first used
    std::vector<std::pair<int, std::array<float, 4>>> clears; // clear_target's this frame
    int scissor[4] = {0, 0, 0, 0};            // the view's window in the game's screen (set_scissor); no width, all of it
    int view = 0;                             // the draw state manager's current view state (set_view)
    std::vector<SsxGfxTextureCommand> textureCommands;
    std::vector<std::vector<uint8_t>> pixels; // kept until the frame is shown
    std::vector<TextureRecord> sent;          // what the host has, by texture id
    cPS2TexMan* texMan = nullptr;
    int width = 512, height = 448; // the game's screen
    int frameWidth = 512;          // the host frame's: the screen widened to the display's shape (begin_frame)
    unsigned frames = 0;
    std::map<std::string, int> unported;      // draws not made yet, by the manager's function, since the last note
    // Meshes: what the host is told this frame (with the data kept until it is shown), and the ids free again.
    std::vector<SsxGfxMeshCommand> meshCommands;
    std::vector<std::vector<SsxGfxMeshVertex>> meshVertices;
    std::vector<std::vector<uint32_t>> meshIndices;
    std::vector<std::vector<float>> meshMorphs;
    std::vector<int> freeMeshes;
    int nextMesh = 0;
    std::vector<SsxGfxSkin> skins;
    std::vector<float> rows;
};

State g;

// The player's choice of buttons, and which one the next strip shows (port_draw_button): where the game's own picture of
// it is in its texture. -1: none.
ButtonPrompts gButtons;
struct {
    int button = -1;
    float left = 0.0f, top = 0.0f, right = 1.0f, bottom = 1.0f;
} gButtonNext;

// --- textures ---------------------------------------------------------------------------------------------------

uint32_t rgba32(uint8_t r, uint8_t g8, uint8_t b, uint8_t a)
{
    return (uint32_t)r | ((uint32_t)g8 << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

// The texture's top level as RGBA8 with the GS's raw values. Its data is as cPS2TexMan::AddTexture keeps it: linear
// (the port leaves out layOutMemory's swizzle), 8-bit palettes in the GS's CSM1 order.
bool decode(const tPS2TexEntry& tex, std::vector<uint8_t>& out)
{
    PORT_PROFILE("texture decoding");
    const int w = tex.Width, h = tex.Height;
    if (!tex.Data || w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;
    out.resize((size_t)w * h * 4);
    uint32_t* dst = reinterpret_cast<uint32_t*>(out.data());
    const unsigned char* src = reinterpret_cast<const unsigned char*>(tex.Data);
    switch (tex.TexelFormat) {
    case 0: // 32-bit
        memcpy(dst, src, (size_t)w * h * 4);
        return true;
    case 1: // 24-bit
        for (int i = 0; i < w * h; i++) dst[i] = rgba32(src[i * 4], src[i * 4 + 1], src[i * 4 + 2], 0x80);
        return true;
    // Their one bit of alpha chose between two values, which retail set to the same (TEXA, ps2graphicsman.cpp): opaque.
    case 2:    // 16-bit
    case 10: { // 16-bit, the other layout in GS memory
        const uint16_t* p = reinterpret_cast<const uint16_t*>(src);
        for (int i = 0; i < w * h; i++) {
            const uint16_t c = p[i];
            dst[i] = rgba32((uint8_t)((c & 0x1F) << 3), (uint8_t)(((c >> 5) & 0x1F) << 3),
                            (uint8_t)(((c >> 10) & 0x1F) << 3), 0x80);
        }
        return true;
    }
    case 0x13:   // 8-bit: of each 32 palette entries, 8-15 and 16-23 are kept swapped (CSM1)
    case 0x1B: { // 8-bit, kept in the top bytes of 32-bit words in GS memory: the same data
        if (!tex.Palette) return false;
        const uint32_t* pal = reinterpret_cast<const uint32_t*>(tex.Palette);
        for (int i = 0; i < w * h; i++) {
            const unsigned idx = src[i];
            dst[i] = pal[(idx & ~0x18u) | ((idx & 0x08u) << 1) | ((idx & 0x10u) >> 1)];
        }
        return true;
    }
    case 0x14: { // 4-bit, 16 entries
        if (!tex.Palette) return false;
        const uint32_t* pal = reinterpret_cast<const uint32_t*>(tex.Palette);
        for (int i = 0; i < w * h; i++) dst[i] = pal[(src[i >> 1] >> ((i & 1) * 4)) & 0xF];
        return true;
    }
    default:
        return false;
    }
}

// Makes sure the host has texture id as it is now; false when it can't be had (no pixels, a format not known).
bool ensure_texture(int id)
{
    if (!g.texMan || id < 0 || id >= g.texMan->NumTextures || id >= SSX_GFX_MAX_TEXTURES) return false;
    if (id < (int)g.sent.size() && g.sent[id].target) return true;
    const tPS2TexEntry& tex = g.texMan->Textures[id];
    if ((int)g.sent.size() <= id) g.sent.resize(id + 1);
    TextureRecord& rec = g.sent[id];
    if (!rec.changed && rec.data == tex.Data && rec.palette == tex.Palette && rec.width == tex.Width &&
        rec.height == tex.Height && rec.format == tex.TexelFormat) {
        return rec.format >= 0;
    }
    rec.data = tex.Data;
    rec.palette = tex.Palette;
    rec.width = tex.Width;
    rec.height = tex.Height;
    rec.changed = false;
    std::vector<uint8_t> px;
    // The mods' picture that the host shows in place of the game's as soon as it has read it.
    const port::ModPicture* const mod = tex.Data && tex.Width * tex.Height >= 32 ? port::game_files().picture_of(tex.Data) : nullptr;
    bool decoded;
    {
        const port::UnmarkedPixels unmarked(tex.Data, mod);
        decoded = decode(tex, px);
    }
    if (!decoded) {
        rec.format = -1;
        static int noted;
        if (noted++ < 8)
            PORT_LOGW("graphics: texture %d (%.8s, format 0x%X, %dx%d) can't be decoded", id, tex.Name,
                      tex.TexelFormat, tex.Width, tex.Height);
        return false;
    }
    // By the game's own, also under a mod's picture: one taken for see-through without being it is drawn in two, and then
    // lies over what the game dims it with. A mark is in the first 16 bytes, up to 32 pixels.
    rec.seeThrough = false;
    for (size_t i = mod && !mod->path.empty() ? 32 * 4 + 3 : 3; i < px.size() && !rec.seeThrough; i += 4) rec.seeThrough = px[i] < 0x80;
    rec.format = tex.TexelFormat;
    SsxGfxTextureCommand create = {};
    create.op = SSX_GFX_TEXTURE_CREATE;
    create.id = id;
    create.width = tex.Width;
    create.height = tex.Height;
    create.mipmaps = tex.NumMipLevels ? 1 : 0;
    g.textureCommands.push_back(create);
    g.pixels.push_back(std::move(px));
    SsxGfxTextureCommand upload = create;
    upload.op = SSX_GFX_TEXTURE_UPLOAD;
    upload.pixels = g.pixels.back().data();
    if (mod) port::set_mod_picture(upload, *mod);
    g.textureCommands.push_back(upload);
    return true;
}

// --- draw state -------------------------------------------------------------------------------------------------

// The game's blend modes (cPS2DrawStateMan::WriteAlpha's cases) as the host's. Each is (A - B) * C + D over the source colour
// Cs, the frame's Cd and the source alpha As; mode 0 doesn't blend.
void set_blend(SsxGfxDraw& d, int mode, int fix)
{
    d.blend = 1;
    d.blend_op = SSX_GFX_BLEND_ADD;
    d.alpha_op = SSX_GFX_BLEND_ADD;
    d.alpha_src = SSX_GFX_BLEND_ZERO;
    d.alpha_dst = SSX_GFX_BLEND_ONE; // the frame's alpha stays, as the GS's blend leaves it
    d.blend_constant = (float)fix / 128.0f;
    auto set = [&](uint8_t op, uint8_t src, uint8_t dst) {
        d.blend_op = op;
        d.blend_src = src;
        d.blend_dst = dst;
    };
    switch (mode) {
    case 0: // Cs
        d.blend = 0;
        break;
    case 1: // Cd: only the depth is written
        set(SSX_GFX_BLEND_ADD, SSX_GFX_BLEND_ZERO, SSX_GFX_BLEND_ONE);
        break;
    case 2: // (Cd - 0) * As + 0
        set(SSX_GFX_BLEND_ADD, SSX_GFX_BLEND_ZERO, SSX_GFX_BLEND_SRC_ALPHA);
        break;
    case 3: // (Cs - Cd) * As + Cd, the usual blend
        set(SSX_GFX_BLEND_ADD, SSX_GFX_BLEND_SRC_ALPHA, SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA);
        break;
    case 4: // (0 - Cd) * As + Cd
        set(SSX_GFX_BLEND_ADD, SSX_GFX_BLEND_ZERO, SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA);
        break;
    case 5: // Cs * As + Cd, adding
        set(SSX_GFX_BLEND_ADD, SSX_GFX_BLEND_SRC_ALPHA, SSX_GFX_BLEND_ONE);
        break;
    case 6: // (Cd - Cs) * As + 0
        set(SSX_GFX_BLEND_REVERSE_SUBTRACT, SSX_GFX_BLEND_SRC_ALPHA, SSX_GFX_BLEND_SRC_ALPHA);
        break;
    case 7: // Cd - Cs * As, taking away
        set(SSX_GFX_BLEND_REVERSE_SUBTRACT, SSX_GFX_BLEND_SRC_ALPHA, SSX_GFX_BLEND_ONE);
        break;
    case 8: // Cd * As + Cd: the output's colour is its alpha, times the frame, added (SSX 3's port's mode 21)
        set(SSX_GFX_BLEND_ADD, SSX_GFX_BLEND_DST_COLOR, SSX_GFX_BLEND_ONE);
        d.rgb_from_alpha = 1;
        break;
    default:
        d.blend = 0;
        break;
    }
}

// The draw the game's state makes (cPS2DrawStateMan::SetupDrawState's reading of it, context 1).
SsxGfxDraw make_draw(const tPS2DrawState& s, bool textured, bool lightmap = false)
{
    SsxGfxDraw d = {};
    d.texture0 = -1;
    d.texture1 = -1;
    d.colour_scale = kRawToOne;
    d.alpha_scale = kRawToOne;
    if (textured && ensure_texture(s.Texture0)) {
        d.texture0 = s.Texture0;
        d.combine = SSX_GFX_COMBINE_MODULATE; // cPS2TexMan::EnsureResident: modulate, the texture's alpha used
        d.texture_alpha = 1;
        d.linear_mag = 1;
        d.linear_min = 1;
        // Smaller levels where the texture came with some, and between them too (TEX1's MMIN 5). The host makes them, and
        // picks by the size on the screen: the course's own distances for them (cPS2TexMan::UpdateLodSettings) were set
        // for 448 lines.
        d.mipmap = !g.sent[s.Texture0].target && g.texMan->Textures[s.Texture0].NumMipLevels ? 1 : 0;
        const uint8_t wrap = s.TextureClamp0 ? SSX_GFX_WRAP_CLAMP : SSX_GFX_WRAP_REPEAT;
        d.wrap_u = wrap;
        d.wrap_v = wrap;
        if (lightmap && ensure_texture(s.Texture1)) {
            d.texture1 = s.Texture1;
            d.lightmap = 1;
            d.linear_min1 = 1;
            d.linear_mag1 = 1;
        }
    }
    set_blend(d, (int)s.BlendMode0, s.FixAlpha0);
    switch (s.AlphaTest) { // the alpha test: 0 none, 1 less than the reference, 2 greater
    case 1:
        d.alpha_test = SSX_GFX_COMPARE_LESS;
        break;
    case 2:
        d.alpha_test = SSX_GFX_COMPARE_GREATER;
        break;
    default:
        d.alpha_test = SSX_GFX_COMPARE_ALWAYS;
        break;
    }
    d.alpha_ref = (float)(s.AlphaReference & 0xFF) / 255.0f;
    switch (s.DepthTest) { // the depth test, larger is nearer as on the GS: 0 nearer, 1 as near, 2 none
    case 0:
        d.depth_test = SSX_GFX_COMPARE_GREATER;
        break;
    case 1:
        d.depth_test = SSX_GFX_COMPARE_GREATER_EQUAL;
        break;
    default:
        d.depth_test = SSX_GFX_COMPARE_ALWAYS;
        break;
    }
    d.depth_write = s.DepthMask ? 0 : 1;
    return d;
}

// cPS2DrawStateMan::getSortKey for a draw with state s (render/bxps2tex.cpp): the layer (19 - DrawLayer) on top, then
// the mode (0 and 1 fixed, 2 the alpha sort's depth in AlphaSortKey), the shader's kind, the first texture and the view.
// The manager draws its states from the largest key down, keeping the order they came in among equal keys.
uint32_t sort_key(const tPS2DrawState& s, int view)
{
    const uint32_t depth = (uint32_t)(19 - (int)s.DrawLayer) & 0x1F;
    uint32_t mode;
    switch ((int)s.AlphaSort) {
    case 0: mode = 0x3FF; break;
    case 1: mode = 0; break;
    case 2: mode = s.AlphaSortKey & 0x3FF; break;
    default: mode = 0; break;
    }
    uint32_t type;
    switch ((int)s.Shader) {
    case 3: type = 7; break;
    case 2: type = 6; break;
    case 1: type = 5; break;
    case 4: type = 4; break;
    case 5: type = 3; break;
    case 8:
    case 9: type = 2; break;
    case 6:
    case 7:
    case 10: type = 1; break;
    default: type = 0; break;
    }
    const uint32_t texture = s.Texture0 >= 0 ? (uint32_t)s.Texture0 : 0;
    const uint32_t v = view >= 0 ? (uint32_t)view : 0;
    return (depth << 27) | (mode << 17) | (type << 14) | (texture << 3) | v;
}

// Whether two draws differ in nothing but what they draw, which is what comes first in one.
bool same_draw(const SsxGfxDraw& a, const SsxGfxDraw& b)
{
    constexpr size_t kFrom = offsetof(SsxGfxDraw, lines);
    static_assert(kFrom == 4 * sizeof(uint32_t), "first and count, of indices and of skins");
    return memcmp((const char*)&a + kFrom, (const char*)&b + kFrom, sizeof(a) - kFrom) == 0;
}

// The size in pixels of where draws go now.
void target_size(float* w, float* h)
{
    if (g.target >= 0) {
        const TextureRecord& rec = g.sent[g.target];
        *w = (float)rec.width;
        *h = (float)rec.height;
    } else {
        *w = (float)g.frameWidth;
        *h = (float)g.height;
    }
}

// A draw's state as it goes into the current target: textures have no depth of their own (a locked texture on the
// PS2 was drawn with the test off, cBoarderRender::render).
void for_target(SsxGfxDraw& d)
{
    if (g.target >= 0) {
        d.depth_test = SSX_GFX_COMPARE_ALWAYS;
        d.depth_write = 0;
        // One texel stays empty all round, as retail's clear left it (AddClearPacket's scissor): the shadows are laid on
        // the ground clamped, so anything drawn on the edge would run on across the snow.
        const TextureRecord& rec = g.sent[g.target];
        if (rec.width > 2 && rec.height > 2) {
            d.scissor[0] = d.scissor[1] = 1;
            d.scissor[2] = rec.width - 2;
            d.scissor[3] = rec.height - 2;
        }
    } else if (g.scissor[2] > 0) {
        // A side of the window that is the screen's own is the frame's, which may be wider.
        const int margin = (g.frameWidth - g.width) / 2;
        const int left = g.scissor[0] <= 0 ? 0 : g.scissor[0] + margin;
        const int right = g.scissor[0] + g.scissor[2] >= g.width ? g.frameWidth : g.scissor[0] + g.scissor[2] + margin;
        d.scissor[0] = left;
        d.scissor[1] = g.scissor[1];
        d.scissor[2] = right - left;
        d.scissor[3] = g.scissor[3];
    }
}

// The draw a state makes where draws go now. Most states are the one before's: particles, a rider's trails, a model's pieces.
const SsxGfxDraw& made_draw(const tPS2DrawState& state, bool textured, bool lightmap = false)
{
    static struct {
        tPS2DrawState state;
        bool textured = false, lightmap = false;
        int target = -1, scissor[4] = {}, frameWidth = 0, width = 0, height = 0;
        unsigned frame = ~0u;
        SsxGfxDraw draw;
    } last;
    if (last.frame == g.frames && last.textured == textured && last.lightmap == lightmap && last.target == g.target &&
        last.frameWidth == g.frameWidth && last.width == g.width && last.height == g.height &&
        memcmp(last.scissor, g.scissor, sizeof(g.scissor)) == 0 && memcmp(&last.state, &state, sizeof(state)) == 0 &&
        // Whether it is still to be had, and as it is now.
        (last.draw.texture0 < 0 || (ensure_texture(last.draw.texture0) && (last.draw.texture1 < 0 || ensure_texture(last.draw.texture1))))) {
        return last.draw;
    }
    last.draw = make_draw(state, textured, lightmap);
    for_target(last.draw);
    memcpy((void*)&last.state, &state, sizeof(state));
    last.textured = textured;
    last.lightmap = lightmap;
    last.target = g.target;
    memcpy(last.scissor, g.scissor, sizeof(g.scissor));
    last.frameWidth = g.frameWidth;
    last.width = g.width;
    last.height = g.height;
    last.frame = g.frames;
    return last.draw;
}

bool joins(uint32_t key, const SsxGfxDraw& d, uint32_t blendKey = 0)
{
    return !g.draws.empty() && g.keys.back() == key && g.blendKeys.back() == blendKey && g.drawTargets.back() == g.target &&
           same_draw(g.draws.back(), d);
}

void push_draw(const SsxGfxDraw& d, uint32_t key, uint32_t blendKey = 0)
{
    g.draws.push_back(d);
    g.keys.push_back(key);
    g.blendKeys.push_back(blendKey);
    g.drawTargets.push_back(g.target);
}

SsxGfxDraw& current_draw_keyed(uint32_t key, const SsxGfxDraw& d, uint32_t blendKey = 0)
{
    if (!joins(key, d, blendKey) || g.draws.back().skin_count != 0) {
        push_draw(d, key, blendKey);
        g.draws.back().first_index = (uint32_t)g.indices.size();
    }
    return g.draws.back();
}

SsxGfxDraw& current_draw(const tPS2DrawState& state, SsxGfxDraw d)
{
    for_target(d);
    const uint32_t key = sort_key(state, g.view);
    return current_draw_keyed(key, d);
}

// A distance as a sort key: as cPS2GraphicsMan::CalcSortZ has it, short of the keys of what isn't sorted (sort_key) and of
// kSolidHalf.
int distance_key(float distance)
{
    return (int)std::min(distance * (1023.0f / 40000.0f), 1021.0f);
}

// Whether a draw is one of a model whose texture is see-through in places. The original drew such a model in one go: also
// where it hardly shows, at the soft edges of trees and fences and all over a fence far away, it then hid whatever was
// drawn after it, wherever that was. So it is drawn in two (split_see_through).
bool is_split(const tPS2DrawState& s)
{
    return g.modelDistance >= 0 && g.target < 0 && (int)s.BlendMode0 == 3 && (int)s.AlphaTest == 2 && !s.DepthMask &&
           (int)s.DepthTest != 2 && g.sent[s.Texture0].seeThrough;
}

// Makes the draws of is_split two: first where they are solid, which hides what is behind; then, from the furthest to
// the nearest and hiding nothing, where they are see-through.
void split_see_through()
{
    PORT_PROFILE("splitting see-through draws");
    const size_t count = g.draws.size();
    for (size_t i = 0; i < count; i++) {
        if (!g.blendKeys[i]) continue;
        SsxGfxDraw blended = g.draws[i];
        blended.depth_write = 0;
        blended.depth_test = SSX_GFX_COMPARE_GREATER_EQUAL;
        const int target = g.drawTargets[i];
        g.draws[i].alpha_ref = 125.0f / 255.0f; // of 128, all but solid
        push_draw(blended, g.blendKeys[i]);
        g.drawTargets.back() = target;
    }
}

// How far 2D draws move sideways now, in the game's screen pixels (port_ui_set_shift): only into the frame.
float gUIShift = 0.0f; // in the units of a 640-wide screen
float ui_shift_pixels()
{
    return g.target < 0 ? gUIShift * (float)g.width / 640.0f : 0.0f;
}

// The order of the solid halves (is_split): after what goes first, before all that is sorted, which hides nothing and would
// be painted over by whatever solid came later, even from behind.
constexpr int kSolidHalf = 1022;

// Where a draw goes in the order: its key, and for one of is_split's its see-through half's (else 0). The game had what it
// draws of its effects (spray, sparks, trails) go last, as the see-through models before them hid what was behind. Now
// those don't, so effects have their place among them by how far they are (distance; 1 for flat pictures, 0 for what stays
// last), and so do the riders that fade out, which shared their place.
uint32_t draw_keys(const tPS2DrawState& state, const SsxGfxDraw& made, const tPS2DrawState* sortState, uint32_t* blendKey,
                   float distance = 0.0f)
{
    *blendKey = 0;
    if (made.texture0 < 0 || !is_split(state)) {
        tPS2DrawState placed = sortState ? *sortState : state;
        if ((int)placed.AlphaSort == 2 && placed.AlphaSortKey == 0 && g.modelDistance < 0 && g.target < 0)
            placed.AlphaSortKey = effect_step(distance);
        return sort_key(placed, g.view);
    }
    tPS2DrawState blended = state;
    blended.AlphaSort = 2;
    blended.AlphaSortKey = g.modelDistance;
    *blendKey = sort_key(blended, g.view);
    tPS2DrawState solid = state;
    if ((int)solid.AlphaSort != 0) {
        solid.AlphaSort = 2;
        solid.AlphaSortKey = kSolidHalf;
    }
    return sort_key(solid, g.view);
}

// Where a corner is in clip space: the GS's window is centred on (2048, 2048), the frame's middle.
void to_clip(const ScreenVertex& v, float* x, float* y)
{
    float tw, th;
    target_size(&tw, &th);
    const float px = v.x / 16.0f - (2048.0f - tw / 2.0f) + ui_shift_pixels();
    const float py = v.y / 16.0f - (2048.0f - th / 2.0f);
    *x = px * 2.0f / tw - 1.0f;
    *y = 1.0f - py * 2.0f / th;
}

uint32_t vertex(const ScreenVertex& v, const unsigned char rgba[4])
{
    SsxGfxVertex o = {};
    to_clip(v, &o.x, &o.y);
    const float z = v.z / 16777216.0f;
    o.z = z < 0.0f ? 0.0f : (z > 1.0f ? 1.0f : z);
    o.w = 1.0f;
    o.u = v.u;
    o.v = v.v;
    o.r = rgba[0] / 255.0f;
    o.g = rgba[1] / 255.0f;
    o.b = rgba[2] / 255.0f;
    o.a = rgba[3] / 255.0f;
    g.vertices.push_back(o);
    return (uint32_t)(g.vertices.size() - 1);
}

} // namespace

} // namespace gfx
} // namespace port

// The picture's width over the 4:3 screen's, 1 or more: the side planes of the game's box clip move out by it
// (math/vu0micro.h), so what the wider frame shows at the sides is drawn too.
float gVu0ClipWiden = 1.0f;

// The front end's widgets anchored to a side (ui/uidef.h): drawn moved out by the margin while it is wider than 4:3.
namespace {
std::unordered_map<const void*, int>& ui_anchors()
{
    static auto* anchors = new std::unordered_map<const void*, int>;
    return *anchors;
}
} // namespace

void port_ui_anchor(const void* thing, int side)
{
    if (side) {
        ui_anchors()[thing] = side;
    } else {
        ui_anchors().erase(thing);
    }
}

int port_ui_anchor_of(const void* thing)
{
    auto& anchors = ui_anchors();
    if (anchors.empty()) return 0;
    auto it = anchors.find(thing);
    return it != anchors.end() ? it->second : 0;
}

void port_ui_forget(const void* thing)
{
    auto& anchors = ui_anchors();
    if (!anchors.empty()) anchors.erase(thing);
}

float port_ui_shift()
{
    return port::gfx::gUIShift;
}

void port_ui_set_shift(float x)
{
    port::gfx::gUIShift = x;
}

// How far the frame reaches past each side of the game's screen, in the units of a 640-wide screen (the HUD's):
// the race HUD's side elements move out by it (ui/hudoverlay.cpp).
float port_ui_margin()
{
    using namespace port::gfx;
    return g.width > 0 ? (float)(g.frameWidth - g.width) * 0.5f * 640.0f / (float)g.width : 0.0f;
}

// The part of the frame a view has whose window is width pixels wide from x: a side that is the screen's own is the
// frame's, which may be wider (as for_target).
void port_widen_view(float* x, float* width)
{
    using namespace port::gfx;
    const float margin = (float)(g.frameWidth - g.width) * 0.5f;
    float right = *x + *width;
    if (right >= (float)g.width) right += margin;
    if (*x <= 0.0f) *x -= margin;
    *width = right - *x;
}

namespace port {
namespace gfx {

namespace {

// The host frame's width for a screen of width pixels shown at 4:3, widened to show at aspect (whole pixels in pairs,
// so the screen stays centred); narrower shapes keep the screen's width. SSX 3's port's.
int widened_width(int width, float aspect)
{
    const float wide = (float)width * aspect * 0.75f;
    const int w = 2 * (int)(wide * 0.5f + 0.5f);
    return w > width ? (w < 4 * width ? w : 4 * width) : width;
}

} // namespace

tPS2DrawState current_state(const cPS2GraphicsMan& graphics)
{
    const tRenderState& in = graphics.State;
    tPS2DrawState out;
    out.AlphaSort = in.AlphaSort;
    out.AlphaSortKey = in.AlphaSortKey;
    out.DrawLayer = in.DrawLayer;
    out.Shader = in.Shader;
    out.Texture0 = graphics.Texture1;
    out.Texture1 = graphics.Texture2;
    out.TextureClamp0 = in.TextureClamp1;
    out.BlendMode0 = in.BlendMode1;
    out.BlendMode1 = in.BlendMode2;
    out.FixAlpha0 = 0;
    out.DepthMask = in.DepthMask1 == 1;
    out.DepthTest = in.DepthTest1;
    out.AlphaTest = in.AlphaTest1;
    out.AlphaReference = (int)(in.AlphaReference1 * 128.0f);
    set_view(graphics.mDrawStateMan->CurrentViewState);
    return out;
}

static float g_menuBrightness = 1.0f;

float menu_brightness()
{
    return g_menuBrightness;
}

void begin_frame(cPS2TexMan* texMan, int width, int height)
{
    g_menuBrightness = option_on("bright_menus") ? 2.0f : 1.0f;
    g.texMan = texMan;
    g.width = width > 0 ? width : 512;
    g.height = height > 0 ? height : 448;
    // The game's screen in the middle of a frame of the display's shape: its 3D views reach the sides (their
    // projection is unchanged), its 2D stays where it was on the screen.
    g.frameWidth = widened_width(g.width, display_aspect());
    gVu0ClipWiden = (float)g.frameWidth / (float)g.width;
    gButtons.begin_frame();
}

void sprite(const tPS2DrawState& state, const ScreenVertex& a, const ScreenVertex& b, const unsigned char rgba[4],
            bool textured)
{
    // A GS sprite takes its depth from its second corner.
    ScreenVertex c[4] = {a, a, b, a};
    c[0].z = c[1].z = c[3].z = b.z;
    c[1].x = b.x;
    c[1].u = b.u;
    c[3].y = b.y;
    c[3].v = b.v;
    SsxGfxDraw& d = current_draw(state, make_draw(state, textured));
    uint32_t i[4];
    for (int k = 0; k < 4; k++) i[k] = vertex(c[k], rgba);
    const uint32_t order[6] = {i[0], i[1], i[2], i[0], i[2], i[3]};
    g.indices.insert(g.indices.end(), order, order + 6);
    d.index_count += 6;
}

void add_light(int textureId, const SeenBox& box, const ScreenVertex* corners, const unsigned char (*rgba)[4], int count,
               const ScreenVertex* shrinkTo)
{
    SsxGfxDraw d = {};
    d.texture0 = d.texture1 = -1;
    d.colour_scale = d.alpha_scale = kRawToOne;
    if (textureId >= 0 && ensure_texture(textureId)) {
        d.texture0 = textureId;
        d.combine = SSX_GFX_COMBINE_MODULATE;
        d.texture_alpha = 1;
        d.linear_mag = d.linear_min = 1;
        d.wrap_u = d.wrap_v = SSX_GFX_WRAP_CLAMP;
    }
    set_blend(d, 5, 0);
    d.alpha_test = SSX_GFX_COMPARE_ALWAYS;
    d.depth_test = SSX_GFX_COMPARE_ALWAYS;
    d.visible_rect[0] = (float)(box.x + (g.frameWidth - g.width) / 2);
    d.visible_rect[1] = (float)box.y;
    d.visible_rect[2] = (float)box.width;
    d.visible_rect[3] = (float)box.height;
    d.visible_depth = (box.z + 0.5f) / 16777216.0f; // half a step off, as the depths compared are rounded
    d.visible_none = (float)box.none;
    d.visible_full = (float)box.full;
    if (shrinkTo) {
        d.visible_shrinks = 1;
        to_clip(*shrinkTo, &d.visible_centre[0], &d.visible_centre[1]);
    }
    for_target(d);
    SsxGfxDraw& to = current_draw_keyed(0, d); // the lowest key: after everything else
    for (int i = 0; i < count; i++) g.indices.push_back(vertex(corners[i], rgba[i]));
    to.index_count += (uint32_t)count;
}

void line(const tPS2DrawState& state, const ScreenVertex& a, const unsigned char ca[4], const ScreenVertex& b,
          const unsigned char cb[4])
{
    SsxGfxDraw made = make_draw(state, false);
    made.lines = 1;
    SsxGfxDraw& d = current_draw(state, made);
    const uint32_t from = vertex(a, ca), to = vertex(b, cb);
    g.indices.push_back(from);
    g.indices.push_back(to);
    d.index_count += 2;
}

// Adds the part of a triangle that is beyond the near plane; returns how many indices that took. The GPU doesn't leave out
// what is nearer but gives it the nearest depth, where a wall at the camera would hide the race display, drawn with a
// depth test after it. On the GS such a z ran over its 24 bits, so nothing that near hid anything.
static uint32_t cut_at_near(uint32_t a, uint32_t b, uint32_t c)
{
    const uint32_t corners[3] = {a, b, c};
    uint32_t kept[4];
    int count = 0;
    for (int i = 0; i < 3; i++) {
        const uint32_t at = corners[i], next = corners[(i + 1) % 3];
        const SsxGfxVertex p = g.vertices[at], q = g.vertices[next];
        const float inP = p.w - p.z, inQ = q.w - q.z; // how far behind the near plane
        if (inP >= 0.0f) kept[count++] = at;
        if ((inP < 0.0f) == (inQ < 0.0f)) continue;
        // From the nearer end whichever way round the edge is, so that two triangles get the same point on a shared one.
        const SsxGfxVertex& from = inP < 0.0f ? p : q;
        const SsxGfxVertex& to = inP < 0.0f ? q : p;
        const float part = fabsf(inP < 0.0f ? inP : inQ) / (fabsf(inP) + fabsf(inQ));
        const auto mix = [part](float x, float y) { return x + (y - x) * part; };
        SsxGfxVertex o = from;
        o.x = mix(from.x, to.x);
        o.y = mix(from.y, to.y);
        o.w = mix(from.w, to.w);
        o.z = o.w;
        o.u = mix(from.u, to.u);
        o.v = mix(from.v, to.v);
        o.r = mix(from.r, to.r);
        o.g = mix(from.g, to.g);
        o.b = mix(from.b, to.b);
        o.a = mix(from.a, to.a);
        o.u1 = mix(from.u1, to.u1);
        o.v1 = mix(from.v1, to.v1);
        kept[count++] = (uint32_t)g.vertices.size();
        g.vertices.push_back(o);
    }
    for (int i = 2; i < count; i++) {
        g.indices.push_back(kept[0]);
        g.indices.push_back(kept[i - 1]);
        g.indices.push_back(kept[i]);
    }
    return count > 2 ? (uint32_t)(count - 2) * 3 : 0;
}

namespace {

// A button's rectangle with the player's picture of it instead of the game's; false when that stays.
bool show_button(const HomogeneousVertex* in, HomogeneousVertex* out)
{
    const int button = gButtonNext.button;
    const float w = gButtonNext.right - gButtonNext.left, h = gButtonNext.bottom - gButtonNext.top;
    if (w == 0.0f || h == 0.0f) return false;
    if (!has_button(button)) return false;
    for (int i = 0; i < 4; i++) {
        out[i] = in[i];
        out[i].u = (in[i].u - gButtonNext.left) / w;
        out[i].v = (in[i].v - gButtonNext.top) / h;
    }
    // The sides along which u and v change, as long as the player sees them: 512 x 448 pixels are 4:3.
    auto side = [&](int b) {
        const float x = (in[b].x / in[b].w - in[0].x / in[0].w) / 512.0f * 4.0f;
        const float y = (in[b].y / in[b].w - in[0].y / in[0].w) / 448.0f * 3.0f;
        return sqrtf(x * x + y * y);
    };
    const bool upright = fabsf(out[1].u - out[0].u) > 0.5f; // or on its side
    const float across = side(upright ? 1 : 2), down = side(upright ? 2 : 1);
    if (down <= 0.0f) return false;
    for (int i = 0; i < 4; i++) ButtonPrompts::fit(button, across / down, out[i].u, out[i].v);
    return true;
}

} // namespace

void strip(const tPS2DrawState& state, const HomogeneousVertex* vertices, int count, bool textured, bool lightmap,
           const tPS2DrawState* sortState)
{
    if (count < 3) return;
    HomogeneousVertex shown[4];
    const bool button = gButtonNext.button >= 0 && textured && count == 4 && show_button(vertices, shown);
    if (button) vertices = shown;
    const uint32_t first = (uint32_t)g.vertices.size();
    float tw, th;
    target_size(&tw, &th);
    const float baseX = 2048.0f - tw / 2.0f, baseY = 2048.0f - th / 2.0f, shift = ui_shift_pixels();
    g.vertices.resize(first + (size_t)count);
    SsxGfxVertex* const to = g.vertices.data() + first;
    // Whether all of it is past one side of the view, or nearer than the near plane (cut_at_near): then there is nothing to
    // draw. Of a crowd's trails most are.
    bool left = true, right = true, below = true, above = true, near = true, someNear = false;
    // Nor is there where it blends by an alpha of 0 and leaves the depth alone, as one side of a board's trail does.
    const int mode = (int)state.BlendMode0;
    bool clear = state.DepthMask && (mode == 3 || mode == 4 || mode == 5 || mode == 7 || mode == 8);
    for (int i = 0; i < count; i++) {
        const HomogeneousVertex& h = vertices[i];
        SsxGfxVertex& o = to[i];
        o.x = (h.x / 16.0f - baseX * h.w + shift * h.w) * 2.0f / tw - h.w;
        o.y = h.w - (h.y / 16.0f - baseY * h.w) * 2.0f / th;
        o.z = h.z / 16777216.0f;
        // Past the far end the GS keeps its smallest z rather than leaving the pixel out (the PS2's programs clip only
        // against the guard band, sideways), and the game puts its backdrops there: so does this.
        if (h.w > 0.0f && o.z < h.w * kFarthest) o.z = h.w * kFarthest;
        o.w = h.w;
        o.u = h.u;
        o.v = h.v;
        o.r = h.rgba[0] / 255.0f;
        o.g = h.rgba[1] / 255.0f;
        o.b = h.rgba[2] / 255.0f;
        o.a = h.rgba[3] / 255.0f;
        o.u1 = h.u1;
        o.v1 = h.v1;
        left &= o.x < -o.w;
        right &= o.x > o.w;
        below &= o.y < -o.w;
        above &= o.y > o.w;
        near &= o.z > o.w;
        someNear |= o.z > o.w;
        clear &= h.rgba[3] == 0;
    }
    if (left || right || below || above || near || clear) {
        g.vertices.resize(first);
        return;
    }
    float distance = 0.0f;
    if (state.DepthMask) {
        for (int i = 0; i < count; i++) distance += vertices[i].w;
        distance /= (float)count;
    }
    const SsxGfxDraw* made = &made_draw(state, textured, lightmap);
    SsxGfxDraw withButton;
    if (button) {
        withButton = *made;
        ButtonPrompts::set(withButton, gButtonNext.button);
        made = &withButton;
    }
    uint32_t blendKey;
    const uint32_t key = draw_keys(state, *made, sortState, &blendKey, distance);
    SsxGfxDraw& d = current_draw_keyed(key, *made, blendKey);
    for (int i = 2; i < count; i++) { // a strip's triangles, every other one turned round
        const uint32_t a = first + i - 2, b = first + i - 1, c = first + i;
        const auto tooNear = [](uint32_t i) { return g.vertices[i].z > g.vertices[i].w; };
        if (someNear && (tooNear(a) || tooNear(b) || tooNear(c))) {
            d.index_count += (i & 1) ? cut_at_near(b, a, c) : cut_at_near(a, b, c);
            continue;
        }
        const uint32_t three[3] = {i & 1 ? b : a, i & 1 ? a : b, c};
        g.indices.insert(g.indices.end(), three, three + 3);
        d.index_count += 3;
    }
}

bool has_button(int button)
{
    return gButtons.ensure(button,
                           [](size_t bytes) {
                               g.pixels.emplace_back(bytes);
                               return g.pixels.back().data();
                           },
                           [](const SsxGfxTextureCommand& c) { g.textureCommands.push_back(c); });
}

void draw_button(const tPS2DrawState& state, int button, const HomogeneousVertex corners[4])
{
    tPS2DrawState blended = state;
    blended.BlendMode0 = static_cast<decltype(blended.BlendMode0)>(3);
    const auto before = gButtonNext;
    gButtonNext = {button, 0.0f, 0.0f, 1.0f, 1.0f};
    strip(blended, corners, 4, true, false, nullptr);
    gButtonNext = before;
}

int add_mesh(const SsxGfxMeshVertex* vertices, int vertexCount, const uint32_t* indices, int indexCount,
             const float* morphs, int morphCount)
{
    PORT_PROFILE("new models");
    if (vertexCount <= 0 || indexCount <= 0) return -1;
    int id;
    if (!g.freeMeshes.empty()) {
        id = g.freeMeshes.back();
        g.freeMeshes.pop_back();
    } else {
        id = g.nextMesh++;
    }
    g.meshVertices.emplace_back(vertices, vertices + vertexCount);
    g.meshIndices.emplace_back(indices, indices + indexCount);
    if (morphs && morphCount > 0) {
        g.meshMorphs.emplace_back(morphs, morphs + (size_t)vertexCount * morphCount * 4);
    } else {
        morphCount = 0;
    }
    SsxGfxMeshCommand c = {};
    c.id = id;
    c.vertex_count = (uint32_t)vertexCount;
    c.vertices = g.meshVertices.back().data();
    c.index_count = (uint32_t)indexCount;
    c.indices = g.meshIndices.back().data();
    c.morph_count = (uint32_t)morphCount;
    c.morphs = morphCount ? g.meshMorphs.back().data() : nullptr;
    g.meshCommands.push_back(c);
    return id;
}

void remove_mesh(int id)
{
    if (id < 0) return;
    SsxGfxMeshCommand c = {};
    c.id = id;
    g.meshCommands.push_back(c);
    g.freeMeshes.push_back(id);
}

float* add_rows(int count, uint32_t* first)
{
    *first = (uint32_t)(g.rows.size() / 4);
    g.rows.resize(g.rows.size() + (size_t)count * 4, 0.0f);
    return g.rows.data() + (size_t)*first * 4;
}

// screen_z's a * w + b, on the GS's scale; b is 0 for an orthographic projection.
static struct {
    float a = 0.0f, b = 0.0f, centre = 0.0f;
} gDepth;

void set_depth_range(float nearZ, float farZ, float centre)
{
    const float part = nearZ > 0.0f ? 2.0f * nearZ / (farZ - nearZ) : 0.0f;
    gDepth = {-centre * part, centre * part * farZ, centre};
}

float screen_z(const t4Vector& c, const t4Vector& scale, const t4Vector& offset)
{
    if (gDepth.b == 0.0f) return c.z() * scale.z() + c.w() * offset.z();
    return c.w() * (gDepth.a + (offset.z() - gDepth.centre)) + gDepth.b; // the offset has the viewport's z bias
}

void screen_map(const float net[4][4], const t4Vector& scale, const t4Vector& offset, float out[4][4])
{
    float m[4][4];
    memset(m, 0, sizeof(m));
    float w, h;
    target_size(&w, &h);
    const float baseX = 2048.0f - w / 2.0f - ui_shift_pixels(), baseY = 2048.0f - h / 2.0f;
    m[0][0] = scale.x() * 2.0f / w;
    m[3][0] = (offset.x() - baseX) * 2.0f / w - 1.0f;
    m[1][1] = -scale.y() * 2.0f / h;
    m[3][1] = 1.0f - (offset.y() - baseY) * 2.0f / h;
    m[2][2] = scale.z() / 16777216.0f;
    m[3][2] = offset.z() / 16777216.0f;
    m[3][3] = 1.0f;
    multiply(net, m, out);
    if (gDepth.b == 0.0f) return;
    for (int r = 0; r < 4; r++) out[r][2] = out[r][3] * ((gDepth.a + (offset.z() - gDepth.centre)) / 16777216.0f);
    out[3][2] += gDepth.b / 16777216.0f;
}

void skin_draw(const tPS2DrawState& state, bool textured, const SsxGfxSkin& s, const tPS2DrawState* sortState,
               bool lightmap, float distance)
{
    if (s.mesh < 0) return;
    const SsxGfxDraw& d = made_draw(state, textured, lightmap);
    uint32_t blendKey;
    const uint32_t key = draw_keys(state, d, sortState, &blendKey, distance);
    // Joined to the draw before when it is the same state and its skins end here.
    if (!joins(key, d, blendKey) || g.draws.back().skin_count == 0 ||
        g.draws.back().first_skin + g.draws.back().skin_count != g.skins.size()) {
        push_draw(d, key, blendKey);
        g.draws.back().first_skin = (uint32_t)g.skins.size();
    }
    g.skins.push_back(s);
    g.draws.back().skin_count++;
}

bool texture_size(int id, int* width, int* height)
{
    if (!g.texMan || id < 0 || id >= g.texMan->NumTextures) return false;
    const tPS2TexEntry& tex = g.texMan->Textures[id];
    if (tex.Width <= 0 || tex.Height <= 0) return false;
    *width = tex.Width;
    *height = tex.Height;
    return true;
}

unsigned frame_count()
{
    return g.frames;
}

void unported(const char* what)
{
    g.unported[what]++;
}

void set_view(int view)
{
    g.view = view;
}

bool set_target(int textureId)
{
    if (textureId < 0) {
        g.target = -1;
        return true;
    }
    if (!g.texMan || textureId >= g.texMan->NumTextures || textureId >= SSX_GFX_MAX_TEXTURES) return false;
    const tPS2TexEntry& tex = g.texMan->Textures[textureId];
    if (tex.Width <= 0 || tex.Height <= 0 || tex.Width > 4096 || tex.Height > 4096) return false;
    if ((int)g.sent.size() <= textureId) g.sent.resize(textureId + 1);
    TextureRecord& rec = g.sent[textureId];
    if (!rec.target || rec.width != tex.Width || rec.height != tex.Height) {
        rec = TextureRecord();
        rec.target = true;
        rec.changed = false;
        rec.width = tex.Width;
        rec.height = tex.Height;
        rec.format = tex.TexelFormat;
        SsxGfxTextureCommand create = {};
        create.op = SSX_GFX_TEXTURE_CREATE;
        create.id = textureId;
        create.width = tex.Width;
        create.height = tex.Height;
        create.mipmaps = 1;
        create.render_target = 1;
        g.textureCommands.push_back(create);
    }
    g.target = textureId;
    if (std::find(g.targetOrder.begin(), g.targetOrder.end(), textureId) == g.targetOrder.end())
        g.targetOrder.push_back(textureId);
    return true;
}

int current_target()
{
    return g.target;
}

void current_size(int* width, int* height)
{
    float w, h;
    target_size(&w, &h);
    *width = (int)w;
    *height = (int)h;
}

void clear_target(int textureId, const unsigned char rgba[4])
{
    if (textureId < 0 || textureId >= (int)g.sent.size() || !g.sent[textureId].target) return;
    std::array<float, 4> c = {rgba[0] / 255.0f, rgba[1] / 255.0f, rgba[2] / 255.0f, rgba[3] / 255.0f};
    for (auto& cl : g.clears) {
        if (cl.first == textureId) {
            cl.second = c;
            return;
        }
    }
    g.clears.push_back({textureId, c});
}

// The last picture shown, taken up to show through the next (blend_last_picture): the texture id before the film's.
constexpr int kLastPictureTexture = SSX_GFX_MAX_TEXTURES - 2;
static int gLastWidth = 0, gLastHeight = 0;

// Lays the last picture shown over the finished frame, weight strong (0..1). The frame gets its brightness here already,
// as what lies over it has been through that; the caller then shows it as it is.
static void blend_last_picture(std::vector<SsxGfxPass>& passes, float weight, const float brightness[3])
{
    if (gLastWidth != g.frameWidth || gLastHeight != g.height) {
        gLastWidth = g.frameWidth;
        gLastHeight = g.height;
        SsxGfxTextureCommand create = {};
        create.op = SSX_GFX_TEXTURE_CREATE;
        create.id = kLastPictureTexture;
        create.width = g.frameWidth;
        create.height = g.height;
        create.mipmaps = 1;
        create.render_target = 1;
        g.textureCommands.push_back(create);
    }
    SsxGfxPass grab = {};
    grab.kind = SSX_GFX_PASS_GRAB;
    grab.target = kLastPictureTexture;
    grab.colour[3] = 1.0f;
    passes.push_back(grab);
    SsxGfxPass tint = {};
    tint.kind = SSX_GFX_PASS_TINT;
    tint.target = -1;
    tint.rect[2] = g.frameWidth;
    tint.rect[3] = g.height;
    tint.colour[3] = 1.0f;
    for (int c = 0; c < 3; c++) tint.tint_scale[c] = brightness[c] * (1.0f / 128.0f);
    passes.push_back(tint);
    const uint32_t first = (uint32_t)g.vertices.size();
    for (int i = 0; i < 4; i++) {
        const bool right = i == 1 || i == 2, bottom = i >= 2;
        SsxGfxVertex v = {};
        v.x = right ? 1.0f : -1.0f;
        v.y = bottom ? -1.0f : 1.0f;
        v.w = 1.0f;
        v.u = right ? 1.0f : 0.0f;
        v.v = bottom ? 1.0f : 0.0f;
        v.r = v.g = v.b = 1.0f;
        v.a = weight;
        g.vertices.push_back(v);
    }
    SsxGfxDraw d = {};
    d.first_index = (uint32_t)g.indices.size();
    d.index_count = 6;
    for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) g.indices.push_back(first + i);
    d.combine = SSX_GFX_COMBINE_MODULATE;
    d.texture0 = kLastPictureTexture;
    d.texture1 = -1;
    d.wrap_u = d.wrap_v = SSX_GFX_WRAP_CLAMP;
    d.colour_scale = d.alpha_scale = 1.0f;
    set_blend(d, 3, 0);
    SsxGfxPass draws = {};
    draws.kind = SSX_GFX_PASS_DRAWS;
    draws.target = -1;
    draws.first = (uint32_t)g.draws.size();
    draws.count = 1;
    g.draws.push_back(d);
    passes.push_back(draws);
}

// The share of the last picture that stays, for the time since that one: the game means it for 60 pictures a second, and a
// boost's blur or a dissolve would be over sooner the more are drawn.
static float last_picture_share(float share)
{
    static std::chrono::steady_clock::time_point last;
    const auto now = std::chrono::steady_clock::now();
    const float since = std::chrono::duration<float>(now - last).count() * 60.0f;
    last = now;
    if (share <= 0.0f || share >= 1.0f) return share < 1.0f ? 0.0f : 1.0f;
    // Between updates a picture comes whenever the machine is done with it; otherwise there is one for each update.
    const float frames = port_uncapped() ? (since < 1.0f ? since : 1.0f) : port_tick_scale;
    return powf(share, frames);
}

// The GS blends with alpha up to 1.99, a graphics card up to 1. What is added to the picture (the trails from the hands,
// some sparks) gets what is above 1 in its colour instead, which adds up to the same.
static void strengthen_glows()
{
    constexpr float kFull = 128.0f / 255.0f;
    for (const SsxGfxDraw& d : g.draws) {
        if (!d.blend || d.skin_count || d.blend_op != SSX_GFX_BLEND_ADD || d.blend_src != SSX_GFX_BLEND_SRC_ALPHA ||
            d.blend_dst != SSX_GFX_BLEND_ONE) {
            continue;
        }
        for (uint32_t i = 0; i < d.index_count; i++) {
            SsxGfxVertex& v = g.vertices[g.indices[d.first_index + i]];
            if (v.a <= kFull) continue;
            const float more = v.a / kFull;
            v.r *= more;
            v.g *= more;
            v.b *= more;
            v.a = kFull;
        }
    }
}

void present(unsigned int clearColour, int pictureTop, int pictureHeight, const float brightness[3], float lastPicture)
{
    strengthen_glows();
    split_see_through();
    // The textures drawn into come first, each in the order first used, then the frame; within each, the draw state
    // manager's order (sort_key): largest key first, as they came among equals.
    const auto group = [](int target) {
        if (target < 0) return (int)g.targetOrder.size();
        return (int)(std::find(g.targetOrder.begin(), g.targetOrder.end(), target) - g.targetOrder.begin());
    };
    // Draws that come to lie beside each other and differ in nothing but what they draw become one: that is most of the
    // course's, and each costs the host more than what is in it. Their memory stays from frame to frame.
    static std::vector<int> groups;
    static std::vector<uint32_t> places, order, spare;
    static std::vector<SsxGfxDraw> sorted;
    static std::vector<SsxGfxSkin> skins;
    static std::vector<uint32_t> indices;
    static std::vector<SsxGfxPass> passes;
    passes.clear();
    {
        PORT_PROFILE("sorting draws");
        const size_t count = g.draws.size();
        places.resize(count);
        order.resize(count);
        spare.resize(count);
        int target = -1, at = group(-1);
        for (size_t i = 0; i < count; i++) {
            if (g.drawTargets[i] != target) {
                target = g.drawTargets[i];
                at = group(target);
            }
            places[i] = (uint32_t)at;
            order[i] = (uint32_t)i;
        }
        // By the key from the largest down, then by the target, a byte at a time from the lowest. What is equal stays as it
        // came.
        const auto sortBy = [&](const std::vector<uint32_t>& values, uint32_t flip) {
            for (int shift = 0; shift < 32; shift += 8) {
                uint32_t starts[256] = {};
                const auto byte = [&](uint32_t i) { return ((values[i] ^ flip) >> shift) & 0xFF; };
                for (uint32_t i : order) starts[byte(i)]++;
                if (count == 0 || starts[byte(order[0])] == count) continue; // they all have the same
                uint32_t start = 0;
                for (uint32_t& n : starts) {
                    const uint32_t here = n;
                    n = start;
                    start += here;
                }
                for (uint32_t i : order) spare[starts[byte(i)]++] = i;
                order.swap(spare);
            }
        };
        sortBy(g.keys, ~0u);
        sortBy(places, 0);
        sorted.clear();
        groups.clear();
        skins.clear();
        indices.clear();
        for (const uint32_t i : order) {
            const SsxGfxDraw& from = g.draws[i];
            const int to = (int)places[i];
            const bool meshes = from.skin_count != 0;
            if (sorted.empty() || groups.back() != to || (sorted.back().skin_count != 0) != meshes ||
                !same_draw(sorted.back(), from)) {
                sorted.push_back(from);
                groups.push_back(to);
                SsxGfxDraw& d = sorted.back();
                d.first_skin = (uint32_t)skins.size();
                d.first_index = (uint32_t)indices.size();
                d.skin_count = d.index_count = 0;
            }
            SsxGfxDraw& d = sorted.back();
            if (meshes) {
                const auto first = g.skins.begin() + from.first_skin;
                skins.insert(skins.end(), first, first + from.skin_count);
                d.skin_count += from.skin_count;
            } else {
                const auto first = g.indices.begin() + from.first_index;
                indices.insert(indices.end(), first, first + from.index_count);
                d.index_count += from.index_count;
            }
        }
        g.draws.swap(sorted);
        g.skins.swap(skins);
        g.indices.swap(indices);
    }
    size_t next = 0;
    for (int k = 0; k <= (int)g.targetOrder.size(); k++) {
        const int target = k < (int)g.targetOrder.size() ? g.targetOrder[k] : -1;
        SsxGfxPass clear = {};
        clear.kind = SSX_GFX_PASS_CLEAR;
        clear.target = target;
        if (target < 0) {
            clear.colour[0] = (float)(clearColour & 0xFF) / 255.0f;
            clear.colour[1] = (float)((clearColour >> 8) & 0xFF) / 255.0f;
            clear.colour[2] = (float)((clearColour >> 16) & 0xFF) / 255.0f;
            clear.colour[3] = 0x80 / 255.0f;
            passes.push_back(clear); // no rect: the whole frame, its depth too (a rect would clear only colour)
            // The bars above and below a picture less high than the screen, as cPS2GraphicsMan::FlipDisplayBuffers
            // cleared them.
            const int bars[2][2] = {{0, pictureTop}, {pictureTop + pictureHeight, g.height}};
            for (const auto& bar : bars) {
                if (bar[1] <= bar[0]) continue;
                clear.colour[0] = clear.colour[1] = clear.colour[2] = 0.0f;
                clear.rect[1] = bar[0];
                clear.rect[2] = g.frameWidth;
                clear.rect[3] = bar[1] - bar[0];
                passes.push_back(clear);
            }
        } else {
            for (const auto& cl : g.clears) {
                if (cl.first == target) {
                    for (int c = 0; c < 4; c++) clear.colour[c] = cl.second[c];
                    passes.push_back(clear);
                }
            }
        }
        const size_t first = next;
        while (next < g.draws.size() && groups[next] == k) next++;
        if (next > first) {
            SsxGfxPass draws = {};
            draws.kind = SSX_GFX_PASS_DRAWS;
            draws.target = target;
            draws.first = (uint32_t)first;
            draws.count = (uint32_t)(next - first);
            passes.push_back(draws);
        }
    }

    SsxGfxFrame frame = {};
    frame.width = g.frameWidth;
    frame.height = g.height;
    lastPicture = last_picture_share(lastPicture);
    if (lastPicture > 0.0f) {
        blend_last_picture(passes, lastPicture, brightness);
        frame.display_scale[0] = frame.display_scale[1] = frame.display_scale[2] = 1.0f;
    } else {
        for (int c = 0; c < 3; c++) frame.display_scale[c] = brightness[c] * (1.0f / 128.0f);
    }
    frame.textures = g.textureCommands.data();
    frame.texture_count = (uint32_t)g.textureCommands.size();
    frame.vertices = g.vertices.data();
    frame.vertex_count = (uint32_t)g.vertices.size();
    frame.indices = g.indices.data();
    frame.index_count = (uint32_t)g.indices.size();
    frame.draws = g.draws.data();
    frame.draw_count = (uint32_t)g.draws.size();
    frame.meshes = g.meshCommands.data();
    frame.mesh_count = (uint32_t)g.meshCommands.size();
    frame.skins = g.skins.data();
    frame.skin_count = (uint32_t)g.skins.size();
    frame.rows = g.rows.data();
    frame.row_count = (uint32_t)(g.rows.size() / 4);
    frame.passes = passes.data();
    frame.pass_count = (uint32_t)passes.size();
    frame.depth_reversed = 1;
    // What the game asked for and isn't drawn yet, now and then.
    if (++g.frames % 300 == 1 && !g.unported.empty()) {
        std::string missing;
        for (const auto& u : g.unported) missing += " " + u.first + " x" + std::to_string(u.second);
        PORT_LOGI("graphics: frame %u: %u draws, %u vertices; not drawn yet since the last note:%s", g.frames,
                  frame.draw_count, frame.vertex_count, missing.c_str());
        g.unported.clear();
    }
    const int stage = port_profile_stage(kProfileHost);
    present_frame(&frame);
    port_profile_stage(stage);
    g.vertices.clear();
    g.indices.clear();
    g.draws.clear();
    g.keys.clear();
    g.drawTargets.clear();
    g.blendKeys.clear();
    g.targetOrder.clear();
    g.clears.clear();
    g.target = -1;
    g.textureCommands.clear();
    g.pixels.clear();
    g.meshCommands.clear();
    g.meshVertices.clear();
    g.meshIndices.clear();
    g.meshMorphs.clear();
    g.skins.clear();
    g.rows.clear();
}

// The film's picture on the host: the last texture id there is, which the game's own never reach.
constexpr int kFilmTexture = SSX_GFX_MAX_TEXTURES - 1;
static int gFilmWidth = 0, gFilmHeight = 0;

void show_film_picture(const unsigned char* rgba, int width, int height)
{
    SsxGfxTextureCommand commands[2] = {};
    uint32_t commandCount = 0;
    if (rgba) {
        SsxGfxTextureCommand& c = commands[commandCount++];
        c.op = SSX_GFX_TEXTURE_CREATE;
        c.id = kFilmTexture;
        c.width = width;
        c.height = height;
        c.mipmaps = 1;
        if (width == gFilmWidth && height == gFilmHeight) commandCount = 0; // the host has one of that size
        SsxGfxTextureCommand& upload = commands[commandCount++];
        upload = commands[0];
        upload.op = SSX_GFX_TEXTURE_UPLOAD;
        upload.pixels = rgba;
        gFilmWidth = width;
        gFilmHeight = height;
    }
    const int screenWidth = 640, screenHeight = 480; // the films' own display mode
    const int frameWidth = widened_width(screenWidth, display_aspect());
    const float x = (float)gFilmWidth / (float)frameWidth, y = (float)gFilmHeight / (float)screenHeight;
    SsxGfxVertex corners[4] = {};
    for (int i = 0; i < 4; i++) {
        SsxGfxVertex& v = corners[i];
        const bool right = i == 1 || i == 2, bottom = i >= 2;
        v.x = right ? x : -x;
        v.y = bottom ? -y : y;
        v.w = 1.0f;
        v.u = right ? 1.0f : 0.0f;
        v.v = bottom ? 1.0f : 0.0f;
        v.r = v.g = v.b = v.a = 1.0f;
    }
    const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    SsxGfxDraw draw = {};
    draw.index_count = 6;
    draw.combine = SSX_GFX_COMBINE_DECAL;
    draw.texture0 = kFilmTexture;
    draw.texture1 = -1;
    draw.wrap_u = draw.wrap_v = SSX_GFX_WRAP_CLAMP;
    draw.linear_min = draw.linear_mag = 1;
    draw.colour_scale = draw.alpha_scale = 1.0f;
    SsxGfxPass passes[2] = {};
    passes[0].kind = SSX_GFX_PASS_CLEAR;
    passes[0].target = -1;
    passes[0].colour[3] = 1.0f;
    passes[1].kind = SSX_GFX_PASS_DRAWS;
    passes[1].target = -1;
    passes[1].count = 1;
    SsxGfxFrame frame = {};
    frame.width = frameWidth;
    frame.height = screenHeight;
    frame.display_scale[0] = frame.display_scale[1] = frame.display_scale[2] = 1.0f;
    frame.textures = commands;
    frame.texture_count = commandCount;
    frame.vertices = corners;
    frame.vertex_count = 4;
    frame.indices = indices;
    frame.index_count = 6;
    frame.draws = &draw;
    frame.draw_count = 1;
    frame.passes = passes;
    frame.pass_count = gFilmWidth > 0 ? 2 : 1;
    present_frame(&frame);
}

void end_film()
{
    if (gFilmWidth == 0) return;
    gFilmWidth = gFilmHeight = 0;
    SsxGfxTextureCommand destroy = {};
    destroy.op = SSX_GFX_TEXTURE_DESTROY;
    destroy.id = kFilmTexture;
    g.textureCommands.push_back(destroy);
}

void set_scissor(int x, int y, int width, int height)
{
    if (x <= 0 && y <= 0 && x + width >= g.width && y + height >= g.height) {
        g.scissor[2] = 0;
        return;
    }
    g.scissor[0] = x;
    g.scissor[1] = y;
    g.scissor[2] = width;
    g.scissor[3] = height;
}

void set_model_distance(float distance)
{
    g.modelDistance = distance < 0.0f ? -1 : distance_key(distance);
}

int effect_step(float distance)
{
    // Steps of 4 keys (a metre and a half) up close and of a quarter of the distance far away: about thirty in all, so that
    // what lies close together, such as falling snow, stays few draws.
    static const std::array<int, 1024> steps = [] {
        std::array<int, 1024> all;
        for (int key = 0; key < (int)all.size(); key++) {
            int width = 4;
            while (key >= width * 8) width *= 2;
            all[key] = key / width * width;
        }
        return all;
    }();
    return steps[distance_key(std::max(distance, 0.0f))];
}

void textures_replaced()
{
    // What the host has under these numbers are the last set's textures. Memory is used again, so another set's can be of
    // the same size at the same address, and a number that was a shadow's to draw into can be a rider's clothes now.
    g.sent.clear();
}

void texture_changed(int textureId)
{
    if (textureId >= 0 && textureId < (int)g.sent.size()) g.sent[textureId].changed = true;
}

} // namespace gfx
} // namespace port

// What the game's pictures ask for (render/pictureman.h).
void port_draw_button(int button, float left, float top, float right, float bottom)
{
    port::gfx::gButtonNext = {button, left, top, right, bottom};
}
