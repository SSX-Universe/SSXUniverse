// Copied from SSX Universe's SSX 3 port (games/ssx3/port/game/graphics_native.h): changed only to run in SSX Online (// ONLINE:).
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

#include <optional>
#include <utility>
#include "ssx/host/host_api.h"
#include <stdint.h>
#include <stdlib.h>

namespace ssx::online::ssx3::game {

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

// One vertex: clip-space position (y up; ONLINE: z 1 near .. 0 far, as the GS has it), texture coordinates (0..1 across the
// texture's 2^TW x 2^TH, as the GS's normalised ST) and the colour as raw GS bytes (0..255; 128 is 1.0 for a
// textured colour and for alpha).
struct Vertex {
    float x, y, z, w;
    float s, t;
    float r, g, b, a;
    float s1, t1; // light map coordinates, for draws queued with lightmap_next set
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
// How much of it a view at rect (x, y, width, height on the screen) takes in on its left or right: all of it for one
// that spans the screen, the outer side's for a half of split screen, none for any other.
int view_margin(const int* rect, bool right);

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
// Counts the frames drawn, for caches that want to know what is still in use.
unsigned frame_count();
extern int draw_tag;
// When set, the next draws apply their second texture (the draw state's texture 1) at (s1, t1) as a course light
// map: (base - light map colour) x light map alpha, with alpha's 128 = 1.0.
extern bool lightmap_next;
// Draws queued while set are passes over the draw queued just before them (a rider shadow over its patch): the
// frame draws them right after that draw's group, whatever their own sort key, as the PS2's VU program drew them
// right after the patch.
extern bool overlay_next;
// Draws queued while set (and the overlays over them) are drawn after the rest of the world: after every draw below
// layer 5 that isn't late, before the lightning flash and the depth fog, so that they are depth tested against the
// whole course.
extern bool late_next;
// The GS's destination alpha test (TEST DATE/DATM) for the next draws to the frame: 0 off, 1 drawn only where the
// frame's alpha has its top bit set, 2 only where it hasn't.
extern int dest_alpha_next;
// Which step of an effect the next overlay draws belong to. Draws with the same state are drawn together where the first
// of them comes; those of different steps never are, so a later step stays after the ones between.
extern int step_next;
// The next draws leave the frame's alpha as it is: the GS's second context (FRAME_2) masks it.
extern bool keep_alpha_next;
// With w set, the next draws to the frame fade by how much of this rectangle (screen pixels, up to 16 x 16) the depth
// buffer leaves in view at GS depth z: the sun and the light halos (visualfx/lensfx).
struct Visibility {
    int x, y, w, h;
    float z;
};
extern Visibility visible_next;

Vertex* add_draw(const sDrawState& state, int viewState, int scissorX, int scissorY, int scissorW, int scissorH,
                 Primitive primitive, bool textured, int count);
// The triangle strip draw just added is several strips, each this many of its vertices.
void split_strips(const int* lengths, int strips);

// The vertices of the draw just added, filled later and on another thread: run gets its job and the draw's vertices before
// the frame is put together. What the job points to has to stay as it is until then.
struct VertexJob {
    void (*run)(const VertexJob& job, Vertex* v);
    const void* chain; // the model's decoded vertices
    float clip[4][4];  // model to clip space
    float turn[4][4];  // for the normals: to the world, or with reflect to the (turned) view
    float uv[4][4];    // a texture matrix, with hasUv
    float irradiance[10][4];
    float alpha;
    bool reflect, hasUv, hasIrradiance;
    int first, count;  // add_vertex_job sets these
};
void add_vertex_job(const VertexJob& job);

// Meshes that stay with the host, moved by bones on the graphics card (host_api.h, SsxGfxMeshCommand and SsxGfxSkin).
// add_mesh returns the mesh's id; the host has taken what it points to only once the frame is shown, so it is copied.
// remove_mesh lets it go once the frame being made has been shown.
int add_mesh(const SsxGfxMeshVertex* vertices, int vertexCount, const uint32_t* indices, int indexCount,
             const float* morphs, int morphCount);
void remove_mesh(int id);
// Rows of 4 floats for the skins of the frame being made: room for count, to fill at once, and the first one's number.
float* add_rows(int count, uint32_t* first);
// A skin's rows for a bone: to clip space (in Vertex's terms, for the current target) and the turn of its normals.
const int kBoneRows = 7;
void bone_rows(float* rows, const float (*toClip)[4], const float (*turn)[4]);
// Queues a mesh as add_draw does a primitive. Its colour is in raw GS bytes over 255.
void add_skin(const sDrawState& state, int viewState, int scissorX, int scissorY, int scissorW, int scissorH, bool textured,
              const SsxGfxSkin& skin);

// ONLINE: every picture of a course has a host of its own (../../course_picture.cpp), which starts out without meshes.
// Called when another one than the last is about to be drawn for: the ids given out so far mean nothing any more.
void meshes_anew();
unsigned mesh_era(); // changes with it

// ONLINE: a mesh the host holds, let go of with this.
struct HostMesh {
    int id = -1;
    unsigned era = 0;
    HostMesh() = default;
    HostMesh(HostMesh&& other) noexcept : id(other.id), era(other.era) { other.id = -1; }
    HostMesh& operator=(HostMesh&& other) noexcept
    {
        std::swap(id, other.id);
        std::swap(era, other.era);
        return *this;
    }
    ~HostMesh()
    {
        if (there()) remove_mesh(id);
    }
    bool there() const { return id >= 0 && era == mesh_era(); }
    void make(const SsxGfxMeshVertex* vertices, int vertexCount, const uint32_t* indices, int indexCount)
    {
        *this = HostMesh();
        id = add_mesh(vertices, vertexCount, indices, indexCount, nullptr, 0);
        era = mesh_era();
    }
};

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
// ONLINE: the glow and the tint aren't done to this frame but kept here for SSX Online, which does them once the riders,
// whom it draws itself, are in the picture. Emptied by who takes them, before the frame.
struct LaterPasses {
    std::optional<GlowPass> glow;
    std::optional<TintPass> tint;
};
extern LaterPasses later_passes;
// ONLINE: where the eye of the view that is about to be drawn is exactly (cm), which its matrix only has rounded.
void set_exact_eye(const double (&eye)[3]);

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

// graphics_texdecode.cpp: the top mip level of a texture manager record as RGBA8 with the GS's raw byte values
// (alpha 0x80 = 1.0), rows top first, outWidth x outHeight texels (2^TW x 2^TH). width x height is the image the
// game gave (its rows are width texels long); the rest is filled by repeating the last column and row. False when
// the record has no pixels to read (a locked frame texture) or a format the port does not know.
bool decode_texture(const tPS2TexInfo* info, int width, int height, uint8_t* out, int outWidth, int outHeight);

} // namespace gfx
} // namespace port

} // namespace ssx::online::ssx3::game
