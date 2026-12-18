// The native renderer behind cPS2GraphicsMan (port/game/graphics_*.cpp).
//
// The game's drawing calls (cPS2GraphicsMan::DrawMenuStrip, DrawSprite, DrawString3D, ...) are not turned into GS
// packets. graphics_man.cpp works out each primitive's vertices the way the PS2 code did (the same matrices, the same
// GS coordinates, the same raw GS colours) and hands them here as clip-space vertices with the draw state they were
// queued with. At DrawFrame the queued draws are ordered the way cPS2DeferManager::BuildChain ordered the PS2's
// packets (getSortKey's key: draw layer, alpha sort, VU program, texture; same state and texture drawn together at
// the first one's place) and handed to the host as one SsxGfxFrame (graphics_record.cpp), which the host draws
// through its RHI into a frame buffer that stands for the GS frame buffer. From SSX3AR's port/game/graphics_native.h.
//
// The texture bookkeeping (texture_added/changed/removed) may be called from any thread: it only records what
// changed, under a lock, and the next frame sends the host what changed.
#pragma once

#include <stdint.h>
#include <stdlib.h>

// An environment switch (SSX3AR_NO_FOG, ...), looked up once per place it is used (getenv in a per-draw path showed in
// profiles); the Cheats page can change it at run time (cheats.h).
namespace port {
bool& debug_switch(const char* name);
}
#define PORT_ENV_ONCE(name) ([]() -> bool { static bool& set_ = port::debug_switch(name); return set_; }())

struct sDrawState;
struct tPS2TexInfo;
struct tScissorRect;
class cPS2TexMan;


namespace port {
namespace gfx {

// One vertex: clip-space position (GL conventions: y up, z -1 near .. 1 far), texture coordinates (0..1 across the
// texture's 2^TW x 2^TH, as the GS's normalised ST) and the colour as raw GS bytes (0..255; 128 is 1.0 for a
// textured colour and for alpha).
struct Vertex {
    float x, y, z, w;
    float s, t;
    float r, g, b, a;
    float s1, t1; // light map coordinates, for draws queued with lightmap_next set
    // The point in world space, for the AR eyes (clip_vertex fills it); ww 0 for vertices with no world position
    // (GS-direct and screen-space draws: the HUD, menus, full-screen effects).
    float wx = 0, wy = 0, wz = 0, ww = 0;
};

enum Primitive {
    kTriangles = 0,
    kTriangleStrip = 1,
    kLineStrip = 2,
};

// The GS z buffer's range (PSMZ24): GS depth 0 is far, kZMax near.
const float kZMax = 16777215.0f;

// The GS frame buffer's size (cPS2GraphicsMan::FrameWidth/5A34: 512 x 448). Draws aimed at the frame are in it.
void set_frame_size(int width, int height);
// The host frame is the screen widened to the display's shape (display_aspect, read after each frame): the screen
// (the HUD and menus, GS-direct) stays 4:3 in its middle, screen_margin pixels in from each side, and views that
// span the screen are widened over the whole frame (cPS2GraphicsMan::SetViewportPerspective, the scissors and the
// full-screen passes).
void set_display_aspect(float aspect);
int screen_margin();

// Where draws queued from now on go: -1 the frame, else a locked frame texture (cPS2GraphicsMan::LockFrameToTexture).
void set_target(int textureId, int width, int height);
int current_target();
// The current target's id and size (set_target, set_frame_size), read once per vertex by clip_vertex: plain
// variables so that the reads are inline.
extern int g_target_id, g_target_width, g_target_height;
// The current target's size in pixels (its XYOFFSET centres it on the GS's 2048, 2048).
inline void target_size(int* width, int* height)
{
    *width = g_target_width;
    *height = g_target_height;
}
// True when the current target is a texture: its rows go top first (the game samples it with t = 0 at the top),
// so clip-space y is not flipped.
inline bool target_is_texture()
{
    return g_target_id >= 0;
}

// Queues a primitive drawn with state (its scissor rectangle in target pixels already decided) and returns count
// vertices for the caller to fill (valid until the next call). textured says whether the GS primitive had TME set;
// the texture is state.m_textureState.m_texid[0]. viewState is the defer manager's view state index (grouping).
// Which native path queues the next draws (1 characters, 2 models, 3 patches; 0 other), for SSX3AR_DRAWDUMP.
extern int draw_tag;
// When set, the next draws apply their second texture (the draw state's texture 1) at (s1, t1) as a course light
// map: (base - light map colour) x light map alpha, with alpha's 128 = 1.0.
extern bool lightmap_next;
// Draws queued while set are passes over the draw queued just before them (a rider shadow over its patch): the
// frame draws them right after that draw's group, whatever their own sort key, as the PS2's VU program drew them
// right after the patch.
extern bool overlay_next;
// Draws queued while set (and the overlays over them) are drawn after the rest of the world: after every draw below
// layer 6 that isn't late, before the depth fog, so that they are depth tested against the whole course.
extern bool late_next;
// The GS's destination alpha test (TEST DATE/DATM) for the next draws to the frame: 0 off, 1 drawn only where the
// frame's alpha has its top bit set, 2 only where it hasn't.
extern int dest_alpha_next;
// The GS's FBA for the next draws to the frame: the alpha they write has its top bit set.
extern bool fba_next;
// Who the next draws belong to (a patch, a model instance's mesh, a rider's part), for frame interpolation: a draw
// is matched with the previous update's draw of the same identity, state and size, the n-th with the n-th. 0 when
// the drawer doesn't say; such draws are matched by their order among draws of the same state and size, and moved
// only when they moved a little (interpolate_frames).
extern uint64_t draw_ident;
// An identity from a pointer and two small numbers (or any three values), never 0.
inline uint64_t make_ident(uint64_t a, uint64_t b, uint64_t c)
{
    uint64_t h = a * 0x9E3779B97F4A7C15ull;
    h ^= (b + 0x632BE59BD9B4E019ull + (h << 6) + (h >> 2));
    h ^= (c + 0x8CB92BA72F3D8DD7ull + (h << 6) + (h >> 2));
    return h ? h : 1;
}

Vertex* add_draw(const sDrawState& state, int viewState, int scissorX, int scissorY, int scissorW, int scissorH,
                 Primitive primitive, bool textured, int count);

// Fills a locked texture with a raw GS colour (ShadowClearLockTexture), leaving a one-pixel border.
void add_clear(int textureId, const float rgba[4]);
// Copies the displayed picture into a locked texture (TakeScreenGrab): the whole picture scaled to its size.
void add_screen_grab(int textureId);

// A GS-direct vertex (XYZ2: x and y in 1/16 pixel around the GS's 2048 centre, z in z-buffer units, bigger nearer)
// as clip space for the current target.
void gs_to_clip(float x16, float y16, float z, Vertex& out);

// Texture bookkeeping: a slot of the texture manager got a texture of this size (the rows of its pixels are width
// texels long), got new pixels, or went away.
void texture_added(int textureId, int width, int height);
void texture_changed(int textureId);
void texture_removed(int textureId);

// The full-screen passes of a view for the next execute_frame (retail's GS passes in render/ps2glow and
// render/ps2screentint), over its rectangle in GS frame pixels.
struct FogPass {
    int rect[4];         // x, y, w, h
    int nearIndex;       // BuildDepthFogTable's indices: z >> 8 of the fog's near and far planes
    int farIndex;
    int exponent;        // 0 linear, 1 exp(-d), 2 exp(-d * d)
    float density;
    float colour[3];     // 0..1
};
struct TintPass {
    int rect[4];
    float scale[3];      // the frame times this (GS modulate: colour * 127.5 / 128)
    float add[3];        // then plus this (the fill, 0..1 of full white)
};
// The light glow (render/ps2glow QueueGlowPass), in the GS's own units: colours and FIX factors where 128 is 1.0.
struct GlowPass {
    int rect[4];
    int size;            // the capture's side (1 << m_PS2CaptureSize)
    int captureGrey;     // the frame modulated by this into the capture
    int threshold;       // subtracted from the capture (grey) ...
    int thresholdFix;    // ... and what is left times this
    int tapGrey;         // each of a blur's four taps modulated by this
    int jitter;          // the taps' offset, 1/16 texels of the level blurred
    int strength[4];     // each level added over the frame modulated by this (0: not added)
    int frameFix;        // the frame times this as each level is added
};
void add_fog_pass(const FogPass& pass);
void add_tint_pass(const TintPass& pass);
void add_glow_pass(const GlowPass& pass);

// Draws everything queued since the last call: the texture targets' draws in the order they were queued, then the
// frame's, sorted as the defer manager did.
void execute_frame(cPS2TexMan* texMan);

// The flip (cPS2GraphicsMan::FlipDisplayBuffers): copies the frame buffer to the displayed picture through the
// filter (scale is the RGB multiplier, 1.0 = unchanged; filter off shows the frame as it is, and skip then keeps the
// last picture), presents it, then clears the frame buffer to clearColour (0xBBGGRR, alpha 0x80) and the z buffer to
// the far plane.
void flip(const float scale[3], bool filter, bool skip, unsigned int clearColour);

// Drops the queued draws without drawing them.
void reset_frame();

// Frame interpolation (Settings > Games > Frame interpolation). When on, execute_frame keeps the frame's draws and
// those of the update before, and present_interpolated shows the frame again with each matched draw's vertices moved
// between the two by the time since the update, so the picture runs at the display's rate while the game runs at
// 60; what is shown is one update behind. Off, frames are shown once, as retail did.
void set_interpolation(bool on);
bool interpolation_on();
// Presents the last frame at the time since its update; false (nothing shown) when interpolation is off, there is no
// frame to show again, or the next update is due. The game's main loop calls it while it waits for that update.
bool present_interpolated();

// graphics_texdecode.cpp: the top mip level of a texture manager record as RGBA8 with the GS's raw byte values
// (alpha 0x80 = 1.0), rows top first, outWidth x outHeight texels (2^TW x 2^TH). width x height is the image the
// game gave (its rows are width texels long); the rest is filled by repeating the last column and row. False when
// the record has no pixels to read (a locked frame texture) or a format the port does not know.
bool decode_texture(const tPS2TexInfo* info, int width, int height, uint8_t* out, int outWidth, int outHeight);

} // namespace gfx
} // namespace port
