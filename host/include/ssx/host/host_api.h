/* The boundary between SSX Universe and a hosted game module (ROADMAP Phase 6, ADR 0005).
 *
 * Plain C, so a module may be built by a different compiler from the launcher (SSX 3's is built by clang with the
 * decomp's settings): no C++ types, exceptions or standard library objects cross it. Both tables carry their
 * version and size; a side only reads the fields the other side's size covers.
 *
 * Threads: the module's run function is called on a thread of its own (the game thread) and returns when the game
 * ends or the player leaves it. Every host function may be called from the game thread; the audio pull is called on the host's audio
 * thread.
 *
 * Draft: version 1 is what SSX 3 needs to boot and play. It is revised with the second title (ROADMAP Phase 8).
 */
#ifndef SSX_HOST_HOST_API_H
#define SSX_HOST_HOST_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SSX_HOST_API_VERSION 30u

/* --- Input ------------------------------------------------------------------------------------------------- */

/* Buttons by position, as on a modern gamepad (south = the bottom face button). */
enum {
    SSX_PAD_SOUTH = 1u << 0,
    SSX_PAD_EAST = 1u << 1,
    SSX_PAD_WEST = 1u << 2,
    SSX_PAD_NORTH = 1u << 3,
    SSX_PAD_BACK = 1u << 4,
    SSX_PAD_START = 1u << 5,
    SSX_PAD_LEFT_STICK = 1u << 6,
    SSX_PAD_RIGHT_STICK = 1u << 7,
    SSX_PAD_LEFT_SHOULDER = 1u << 8,
    SSX_PAD_RIGHT_SHOULDER = 1u << 9,
    SSX_PAD_UP = 1u << 10,
    SSX_PAD_DOWN = 1u << 11,
    SSX_PAD_LEFT = 1u << 12,
    SSX_PAD_RIGHT = 1u << 13
};

typedef struct SsxPadState {
    uint32_t buttons;         /* SSX_PAD_* held */
    float left_x, left_y;     /* -1..1, +y down */
    float right_x, right_y;
    float left_trigger;       /* 0..1 */
    float right_trigger;
} SsxPadState;

/* --- Audio ------------------------------------------------------------------------------------------------- */

/* Fills count frames of interleaved signed 16-bit PCM (channels per frame as asked for). */
typedef void (*SsxAudioPull)(int16_t* frames, int count, void* user);

/* --- Graphics -----------------------------------------------------------------------------------------------
 *
 * A module hands the host one frame at a time as a list of commands with fixed-function state, the kind of
 * rendering the console generations the six committed titles come from all share: textured, coloured triangles
 * in clip space, texture combine modes, alpha test, depth test, blending with constant factors, render-to-texture
 * and a few full-screen passes. The host plays the list back through its RHI on its own thread; the module never
 * sees a graphics API. Textures are named by the module (small integers, 0 .. SSX_GFX_MAX_TEXTURES-1).
 */

#define SSX_GFX_MAX_TEXTURES 16384

/* Every target, the frame and textures alike: clip-space y up, z 0 near .. 1 far after the divide, and row 0 (v 0
 * when the texture is sampled) at the top. */
typedef struct SsxGfxVertex {
    float x, y, z, w;
    float u, v;         /* texture 0, 0..1 */
    float r, g, b, a;   /* colour, 0..1 */
    float u1, v1;       /* texture 1 */
} SsxGfxVertex;

typedef enum SsxGfxTextureOp {
    SSX_GFX_TEXTURE_CREATE = 0,  /* id, width, height, mipmaps, render_target (drawn into by passes, then sampled);
                                    a texture created again with the same id replaces the old one */
    SSX_GFX_TEXTURE_UPLOAD = 1,  /* id, pixels: the whole top level (RGBA8, rows top first); the host makes the other
                                    levels of a mipmapped texture from it */
    SSX_GFX_TEXTURE_DESTROY = 2
} SsxGfxTextureOp;

/* A PNG (a path in UTF-8) laid over a texture. */
typedef struct SsxGfxPictureLayer {
    const char* picture;
    int32_t whole; /* 1: all of it, and its alpha too if any of it isn't solid; 0: as much as it is solid, and the alpha stays */
} SsxGfxPictureLayer;

typedef struct SsxGfxTextureCommand {
    uint32_t op;        /* SsxGfxTextureOp */
    int32_t id;
    int32_t width, height;
    int32_t mipmaps;
    int32_t render_target;
    const uint8_t* pixels;

    /* For an upload, or null: a PNG or DDS (BC7) file (a path in UTF-8, or as the mods' list has it) that the host shows in place of these pixels as
     * soon as it has read it, at its own size or as much of it as the graphics memory allows. */
    const char* picture;
    float picture_across, picture_down; /* the part of the texture it covers, 0..1 from the top left; the rest repeats its edge */
    float picture_alpha;                /* what alpha its solid parts get, 0..1 */

    /* What the host lays over that picture, or over these pixels where there is none, one after the other. The three above
     * hold for them too. */
    const SsxGfxPictureLayer* layers;
    uint32_t layer_count;

    /* For an upload, or null: maps that fit over it, files as picture is, which hold with or without one. They show where the
     * texture is texture 0 of a skin with lamps and an eye (SsxGfxSkin), for each pixel, once they have been read:
     * bump     a normal map, x across, y down and z out of the surface as red, green and blue, 128 being 0
     * gloss    how much and in which colour it shines; black is matt */
    const char* bump;
    const char* gloss;

    /* What the picture's colours are multiplied by as it is drawn, where the game has its own at another brightness, or 0 for as
     * they are. The layers are at the game's. */
    float picture_brightness;
} SsxGfxTextureCommand;

/* A mesh: triangles that stay with the host from frame to frame, moved by bones (SsxGfxSkin). The module names meshes
 * as it does textures; there may be any number, but the ids should stay small. */
typedef struct SsxGfxMeshVertex {
    float x, y, z;       /* in its bone's space */
    float bone;          /* a whole number: which of the skin's bones moves it */
    float nx, ny, nz;    /* its normal, in its bone's space */
    float index;         /* the vertex's own place in the mesh, from 0 (its morphs are found by it) */
    float u, v;
    float u1, v1;        /* the light map's, for draws with one; or its colour (SsxGfxSkin's vertex_colours): red +
                            256 * green + 65536 * blue, each 0..255, and the alpha, 0..1 */
} SsxGfxMeshVertex;

typedef struct SsxGfxMeshCommand {
    int32_t id;
    uint32_t vertex_count;   /* 0: the mesh goes away; else it is made, in place of any before it with this id */
    const SsxGfxMeshVertex* vertices;
    uint32_t index_count;    /* triangles, counting from the mesh's first vertex */
    const uint32_t* indices;
    uint32_t morph_count;    /* shapes it can be bent towards (faces), 0 for none */
    const float* morphs;     /* vertex_count * morph_count moves of 4 floats (x, y, z, unused): all of the first
                                vertex's, then the second's ... */
} SsxGfxMeshCommand;

#define SSX_GFX_NO_ROWS 0xFFFFFFFFu

/* One mesh drawn with the bones, light and shape it has this frame. All of these are rows of 4 floats in the frame's
 * rows, named by the number of their first row. p and n are the vertex's position and normal, p with its morphs added. */
typedef struct SsxGfxSkin {
    int32_t mesh;
    uint32_t bones;       /* 7 rows a bone: to clip space (p.x * row 0 + p.y * row 1 + p.z * row 2 + row 3; as
                             SsxGfxVertex's, for the target it is drawn into), then the turn of its normals
                             (N = n.x * row 4 + n.y * row 5 + n.z * row 6) */
    uint32_t bone_count;  /* a vertex whose bone isn't among them takes the first */
    uint32_t light;       /* 10 rows, the light from all sides as a polynomial of the normal's direction (x, y, z), a
                             colour each: 1; xx, yy, zz; xy, xz, yz; x, y, z. The sum, clamped to 0..1, times colour is
                             the vertex colour. SSX_GFX_NO_ROWS: it is colour alone */
    uint32_t sphere;      /* 2 rows: u and v become N.x * row.x + N.y * row.y + N.z * row.z + row.w (a reflection).
                             SSX_GFX_NO_ROWS: the mesh's own */
    uint32_t morphs;      /* the morphs' weights, 4 to a row. SSX_GFX_NO_ROWS: all 0 */
    uint32_t lamps;       /* 1 + 2 * lamp_count rows, the light from lamps far away, in place of light's: the colour there
                             is everywhere, then each lamp's direction (towards it, of length 1) and its colour. The sum
                             of the first and each lamp's times max(0, N . direction), N made of length 1, clamped to
                             0..1, times colour is the vertex colour */
    uint32_t lamp_count;  /* 0: there are none, and lamps isn't looked at */
    float uv_offset[2];   /* added to the mesh's own u and v */
    uint32_t vertex_colours;  /* 1: the vertex colour is times the mesh's own (SsxGfxMeshVertex's u1 and v1), for
                                 models whose light was worked out beforehand. Not for draws with a light map */
    uint32_t blended;     /* 1: p isn't the vertex's own position but shared between bones, and the mesh's morphs are its
                             shares: x, y and z in a bone's space, and w that bone's number plus half its weight. The
                             weights add up to 1; the first takes what the others leave. n goes by the vertex's own bone.
                             morphs isn't looked at then */
    float colour[4];
    float origin[3];      /* taken off p before the rows move it (not with blended): for a mesh that lies in a large
                             world's own space, a place near the eye, with row 3 to match, or else the sums round so
                             much that it shakes and fights with what it touches */
    uint32_t eye;         /* with has_eye, 3 rows, for the textures' maps (SsxGfxTextureCommand): from the eye to a vertex, in the
                             space of N, is its clip x * row 0 + clip y * row 1 + clip w * row 2 */
    uint32_t has_eye;
} SsxGfxSkin;

typedef enum SsxGfxCompare {
    SSX_GFX_COMPARE_ALWAYS = 0,
    SSX_GFX_COMPARE_NEVER = 1,
    SSX_GFX_COMPARE_LESS = 2,
    SSX_GFX_COMPARE_LESS_EQUAL = 3,
    SSX_GFX_COMPARE_GREATER = 4,
    SSX_GFX_COMPARE_GREATER_EQUAL = 5,
    SSX_GFX_COMPARE_EQUAL = 6,
    SSX_GFX_COMPARE_NOT_EQUAL = 7
} SsxGfxCompare;

typedef enum SsxGfxBlendFactor {
    SSX_GFX_BLEND_ZERO = 0,
    SSX_GFX_BLEND_ONE = 1,
    SSX_GFX_BLEND_SRC_ALPHA = 2,
    SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA = 3,
    SSX_GFX_BLEND_DST_ALPHA = 4,
    SSX_GFX_BLEND_ONE_MINUS_DST_ALPHA = 5,
    SSX_GFX_BLEND_DST_COLOR = 6,
    SSX_GFX_BLEND_CONSTANT = 7,           /* the draw's blend_constant, on all four channels */
    SSX_GFX_BLEND_ONE_MINUS_CONSTANT = 8
} SsxGfxBlendFactor;

typedef enum SsxGfxBlendOp {
    SSX_GFX_BLEND_ADD = 0,
    SSX_GFX_BLEND_SUBTRACT = 1,          /* src - dst */
    SSX_GFX_BLEND_REVERSE_SUBTRACT = 2   /* dst - src */
} SsxGfxBlendOp;

/* How texture 0 (t) meets the vertex colour (c), the classic combine modes. k is the draw's colour_scale. Where
 * texture_alpha is off, the alpha is c.a in every mode. */
typedef enum SsxGfxCombine {
    SSX_GFX_COMBINE_MODULATE = 0,   /* rgb t * c * k;          alpha t.a * c.a * k */
    SSX_GFX_COMBINE_DECAL = 1,      /* rgb t;                  alpha t.a */
    SSX_GFX_COMBINE_HIGHLIGHT = 2,  /* rgb t * c * k + c.a;    alpha t.a + c.a */
    SSX_GFX_COMBINE_HIGHLIGHT2 = 3  /* rgb t * c * k + c.a;    alpha t.a */
} SsxGfxCombine;

typedef enum SsxGfxWrap {
    SSX_GFX_WRAP_REPEAT = 0,
    SSX_GFX_WRAP_CLAMP = 1
} SsxGfxWrap;

typedef struct SsxGfxDraw {
    uint32_t first_index;     /* into the frame's indices */
    uint32_t index_count;
    uint32_t first_skin;      /* into the frame's skins */
    uint32_t skin_count;      /* not 0: these are drawn, in order, and the draw has no indices */
    uint8_t lines;            /* 1: the indices are line segment pairs, else triangles */
    uint8_t combine;          /* SsxGfxCombine, when texture0 >= 0 */
    uint8_t texture_alpha;    /* 0: the alpha is the colour's (c.a) in every combine mode */
    uint8_t lightmap;         /* 1: texture 1 (lm) darkens: rgb = max(rgb - lm.rgb, 0) * lm.a * colour_scale */
    int32_t texture0, texture1;
    uint8_t wrap_u, wrap_v;   /* SsxGfxWrap, texture 0 */
    uint8_t linear_min, linear_mag, mipmap;
    uint8_t linear_min1, linear_mag1, mipmap1;  /* texture 1, which is always clamped */
    uint8_t alpha_test;       /* SsxGfxCompare of the combined alpha (before alpha_scale) with alpha_ref; a pixel
                                 that fails is not drawn at all. ALWAYS = off */
    uint8_t depth_test;       /* SsxGfxCompare; ALWAYS = off */
    uint8_t depth_write;
    uint8_t blend;            /* 0: off */
    uint8_t blend_op, blend_src, blend_dst;  /* colour */
    uint8_t alpha_op, alpha_src, alpha_dst;  /* alpha */
    uint8_t rgb_from_alpha;   /* 1: the output's colour is its alpha (masks written into textures). 2: the colour is
                                 multiplied by what the alpha (times alpha_scale) has over 1, and clamped to 1, so that
                                 adding or taking away colour * alpha comes out right for consoles whose alphas go on
                                 past 1. 0: neither */
    uint8_t dest_alpha_test;  /* frame draws only: 0 off; 1 drawn only where the frame's alpha is at least 1 (as
                                 written with alpha_scale), 2 only where it is below 1 (the GS's DATE/DATM) */
    float alpha_ref;
    float blend_constant;
    float colour_scale;       /* see SsxGfxCombine (1 for plain modulation; consoles whose colours treat 0.5 as 1
                                 use 2) */
    float alpha_scale;        /* the alpha written (and used by blending) is the combined alpha times this, clamped
                                 to 1 */
    int32_t scissor[4];       /* x, y, w, h in target pixels (top-left origin); w <= 0: none */
    /* Frame draws without a depth test or depth writes only. With visible_rect's w > 0 the colour's alpha is multiplied
     * by how much of that rectangle of the frame (x, y, w, h in whole frame pixels, w and h up to 16) is in view at
     * visible_depth (0 near .. 1 far, or see depth_reversed): of its w * h pixels, the share whose depth so far is
     * visible_depth or further.
     * Where part of it lies outside the scissor, what is in view counts above half of them instead (0 at worst). For
     * light halos and the sun, which fade as they go behind things. */
    float visible_rect[4];
    float visible_depth;
    /* With visible_full > 0 the share is another one: 0 with visible_none pixels in view or fewer, 1 with visible_full, and
     * in a line from there on, also above 1. */
    float visible_none, visible_full;
    /* Not 0: the draw gets smaller by the share instead, towards visible_centre (its x and y in clip space, w being 1), and
     * keeps its alpha. */
    int32_t visible_shrinks;
    float visible_centre[2];
    /* With has_relief, for a surface whose light was worked out ahead: 4 of the frame's rows, for the bump map that a mod may
     * have brought for texture 0 (SsxGfxTextureCommand::bump). From the eye to a place is its clip x * row 0 + clip y * row 1 +
     * clip w * row 2 (x, y, z), in a space of the game's choice; the three w are the colour that the light is multiplied by where the
     * sun doesn't reach. Row 3 is the direction towards the sun there, of length 1, and w how bright that colour counts, which
     * is made up for, so that the surface as a whole stays as bright. */
    uint32_t relief;
    uint32_t has_relief;
} SsxGfxDraw;

typedef enum SsxGfxPassKind {
    SSX_GFX_PASS_DRAWS = 0,  /* draws[first .. first + count) into target */
    SSX_GFX_PASS_CLEAR = 1,  /* target to colour (the frame's depth to far too); only rect when its w > 0 */
    SSX_GFX_PASS_GRAB = 2,   /* the last picture shown, scaled into target (a texture), alpha colour[3]; only rect
                                of it (in frame pixels) when its w > 0 */
    SSX_GFX_PASS_FOG = 3,    /* table fog over rect of the frame, from its depth (below) */
    SSX_GFX_PASS_TINT = 4,   /* the frame over rect becomes min(frame * tint_scale + tint_add, 1), alpha colour[3] */
    SSX_GFX_PASS_CAPTURE = 5 /* the frame as drawn so far, scaled into target (a texture) with linear filtering and
                                multiplied by colour (clamped to 1); only rect of it (in frame pixels) when its
                                w > 0. For effects made from the picture (light glow) */
} SsxGfxPassKind;

/* FOG: each pixel's depth d (0 near .. 1 far; 1 - depth when depth_reversed) gives an index i = min(floor((1 - d) * fog_index_scale), 255). Where
 * i >= fog_near the pixel keeps its colour; else its weight w is, with r = max(fog_near - fog_far + 1, 1) and
 * j = max(fog_far, i):
 *   linear (fog_exponent 0)     w = clamp(floor((j - fog_far) * 128 / r), 0, 128) / 128
 *   exp (1), exp squared (2)    x = fog_density * 0.1 * (fog_near - j + 1) / r, w = exp(-x) or exp(-x * x)
 *   smooth (3)                  as exp, but with i, fog_near and fog_far as fractions rather than whole steps of a
 *                               table, and r = fog_near - fog_far, without the + 1 in both
 * and the pixel becomes colour * w + fog colour * (1 - w). */
#define SSX_GFX_FOG_SMOOTH 3

typedef struct SsxGfxPass {
    uint32_t kind;           /* SsxGfxPassKind */
    int32_t target;          /* -1: the frame, else a render-target texture */
    uint32_t first, count;   /* DRAWS */
    float colour[4];         /* CLEAR's colour; FOG's in rgb; GRAB's and TINT's alpha in [3] */
    int32_t rect[4];         /* x, y, w, h in target pixels (top-left origin) */
    float fog_index_scale;
    float fog_near, fog_far; /* indices, 0..255 */
    int32_t fog_exponent;
    float fog_density;
    float tint_scale[3], tint_add[3];
} SsxGfxPass;

typedef struct SsxGfxFrame {
    int32_t width, height;                  /* the frame's size in its own pixels (the module's native size); the
                                               host may render it larger, and scales rects and scissors to match */
    float display_scale[3];                 /* the picture shown is the frame times this */
    int32_t skip;                           /* 1: show the previous picture again */
    const SsxGfxTextureCommand* textures;   /* applied first, in order */
    uint32_t texture_count;
    const SsxGfxMeshCommand* meshes;        /* as textures */
    uint32_t mesh_count;
    const SsxGfxVertex* vertices;
    uint32_t vertex_count;
    const uint32_t* indices;
    uint32_t index_count;
    const SsxGfxSkin* skins;
    uint32_t skin_count;
    const float* rows;                      /* row_count rows of 4 floats, for the skins */
    uint32_t row_count;
    const SsxGfxDraw* draws;
    uint32_t draw_count;
    const SsxGfxPass* passes;               /* run in order */
    uint32_t pass_count;
    int32_t depth_reversed;                 /* 0: the frame's depth is 0 near .. 1 far. 1: it is 1 near .. 0 far, which
                                               keeps its precision into the distance as it is a float: the draws then
                                               compare the other way round (GREATER for nearer), CLEAR sets it to 0 and
                                               further is less */
} SsxGfxFrame;

/* --- The host's table -------------------------------------------------------------------------------------- */

typedef enum SsxLogLevel { SSX_LOG_INFO = 0, SSX_LOG_WARN = 1, SSX_LOG_ERROR = 2 } SsxLogLevel;

/* The kinds of sound the player has a volume for (the launcher's Settings > Audio). */
typedef enum SsxSoundKind { SSX_SOUND_MUSIC = 0, SSX_SOUND_EFFECTS = 1, SSX_SOUND_VOICE = 2 } SsxSoundKind;

/* The buttons button_picture draws, by position (south is the bottom face button). */
typedef enum SsxPromptButton {
    SSX_BUTTON_SOUTH = 0,
    SSX_BUTTON_EAST,
    SSX_BUTTON_WEST,
    SSX_BUTTON_NORTH,
    SSX_BUTTON_LEFT_SHOULDER,
    SSX_BUTTON_RIGHT_SHOULDER,
    SSX_BUTTON_LEFT_TRIGGER,
    SSX_BUTTON_RIGHT_TRIGGER,
    SSX_BUTTON_BACK,
    SSX_BUTTON_START,
    SSX_BUTTON_LEFT_STICK,
    SSX_BUTTON_RIGHT_STICK,
    SSX_BUTTON_DPAD, /* the whole of it */
    SSX_BUTTON_DPAD_UP,
    SSX_BUTTON_DPAD_DOWN,
    SSX_BUTTON_DPAD_LEFT,
    SSX_BUTTON_DPAD_RIGHT,
    SSX_BUTTON_COUNT
} SsxPromptButton;

/* What a part of a game's work took of a frame (frame_timings). */
typedef struct SsxTiming {
    const char* name; /* UTF-8, for developers */
    float ms;
    uint32_t times;   /* how often it was done in the frame */
    uint32_t inside;  /* 0: these follow each other and make up the frame. 1: a piece somewhere in them, which may hold others */
} SsxTiming;

typedef struct SsxHostApi {
    uint32_t version;  /* SSX_HOST_API_VERSION */
    uint32_t size;     /* sizeof(SsxHostApi) */
    void* host;        /* passed back to every call */

    void (*log)(void* host, int level, const char* message);

    /* Shows a frame. Blocks until the host has taken what it needs from it (the frame's memory may be reused once
     * it returns). Returns nonzero once the player has asked to leave the game. */
    int (*present)(void* host, const SsxGfxFrame* frame);
    int (*quit_requested)(void* host);

    /* Controller state for player 0, 1, ...; returns 0 when no controller is there. */
    int (*read_pad)(void* host, int player, SsxPadState* out);

    /* Starts pulling audio: rate in Hz, channels 1 or 2. */
    void (*start_audio)(void* host, SsxAudioPull pull, void* user, int rate, int channels);

    /* Paths, UTF-8, ending in a separator: the installed game's folder (its install.cfg, files/, image/) and a
     * folder the game may write its saves and settings in, which may not exist yet: the game creates it when it does. */
    const char* (*install_directory)(void* host);
    const char* (*save_directory)(void* host);

    /* The game's own options (Settings > Games), as saved: the value for key, or null when it was never changed. The
     * values follow changes the player makes while the game runs (in the in-game menu's settings); the string is the
     * caller's to copy at once, before the same thread asks for another. Any thread may ask. */
    const char* (*option)(void* host, const char* key);

    /* Address space for the module's own allocator: reserve_memory reserves size bytes anywhere (null on failure),
     * unusable until committed (read-write) with commit_memory, which returns 0 on failure. Reservations last as long
     * as the process. */
    void* (*reserve_memory)(void* host, uint64_t size);
    int (*commit_memory)(void* host, void* address, uint64_t size);

    /* The shape the picture is shown in (width / height, as the player sees it): the launcher's Display > Aspect
     * ratio, or the window's where that fills the window. It can change at any frame; a frame of another shape is
     * stretched to it. */
    float (*display_aspect)(void* host);

    /* The frame rate the player asked for, in frames a second (the launcher's Display > Frame rate, where the
     * display's own rate is the default): how often a game that can choose should update and draw. It can change at any
     * time. A game may run faster than a low one; the host then leaves frames out. */
    int (*frame_rate)(void* host);

    /* Whether the player asked for no limit at all: 1 when a game should draw as often as the machine can, also between
     * updates, which keep to frame_rate. It can change at any time. */
    int (*frame_rate_unlimited)(void* host);

    /* Opens the launcher's in-game menu, on its Settings: what a game does where its own menus say Options, as all
     * options are in the launcher. Returns at once; the game is paused at its next present until the player goes on.
     * The launcher makes the sound of opening it, so the game should make none for the button. */
    void (*open_menu)(void* host);

    /* How loud the player wants a kind of sound (SsxSoundKind), 0..1, for games that mix theirs apart. The master volume
     * isn't in it: the host applies that to all the game's sound. It can change at any time. */
    float (*sound_volume)(void* host, int kind);

    /* Runs the motors of a player's controller, the strong slow one (low) and the weak fast one (high), each 0..1, until
     * the next call. The host stops them while the game is paused and when it ends. */
    void (*rumble)(void* host, int player, float low, float high);

    /* Where the game's memory cards are, UTF-8 and ending in a separator: card 1 is the folder mc0/ in it and card 2
     * mc1/, each save a folder of its own as on the card. Shared by every game of the same console, as a real card was;
     * the launcher's memory cards show them. */
    const char* (*memory_card_directory)(void* host);

    /* Keeps the next frame given to present as a picture of the player's: what a game's photo mode does. The host saves
     * it as the player sees it, without what the launcher draws over it, and says where. */
    void (*save_picture)(void* host);

    /* Whose buttons the player wants to see named on the screen (the launcher's Controls > Button prompts): 0 for the
     * game's own pictures, else a number that is another one whenever button_picture's pictures have changed. It can
     * change at any time. */
    uint32_t (*button_pictures)(void* host);

    /* Draws the picture of a button (SsxPromptButton) into rgba, width x height pixels of 8-bit R, G, B, A, top row first,
     * alpha not multiplied in. It keeps its shape and is centred, with nothing at the edges. Returns 0, and draws nothing,
     * when there is none: the game then shows its own. */
    int (*button_picture)(void* host, int button, uint32_t width, uint32_t height, uint8_t* rgba);

    /* How many pixels wide and high the host draws each pixel of a frame (the launcher's Graphics > Game resolution), for
     * what a game makes finer than its own: letters, say. It can change at any time. */
    int (*render_scale)(void* host);

    /* The list of what the player's mods change in the game's files (games/common/port/mod_files.h), a path in UTF-8, or null
     * when none is on. It and the files it names stay as they are while the game runs. Its pictures go to the host with the
     * textures they are for (SsxGfxTextureCommand::picture). */
    const char* (*mod_list)(void* host);

    /* What the player is doing in the game, in a few words of UTF-8 such as "Race on Garibaldi", or null for nothing in
     * particular: the launcher shows it where it says what is played. Can be said again every frame. */
    void (*set_activity)(void* host, const char* text);

    /* Whether somebody is looking at where the time goes (F3 pressed twice): a game that times itself then does so, and says
     * after each frame it has presented what that took, as a list that is the caller's again when the call returns. It can
     * change at any time. */
    int (*timings_wanted)(void* host);
    void (*frame_timings)(void* host, const SsxTiming* timings, uint32_t count);
} SsxHostApi;

/* --- The module's table ------------------------------------------------------------------------------------ */

/* A cheat or test tool the game offers on the in-game menu's Cheats page: an action (a button), an on/off toggle or one
 * of a list of choices. A menu row isn't a cheat: it is a button on the menu itself for a screen of the game's own, such
 * as saving, which closes the menu. Its get_cheat says whether it can be used right now; it isn't shown otherwise. */
typedef enum SsxCheatKind {
    SSX_CHEAT_ACTION = 0,
    SSX_CHEAT_TOGGLE = 1,
    SSX_CHEAT_CHOICE = 2,
    SSX_CHEAT_MENU_ROW = 3
} SsxCheatKind;

typedef struct SsxCheat {
    const char* key;    /* stable id */
    const char* label;  /* shown (UTF-8) */
    const char* note;   /* a line saying what it does, or null */
    uint32_t kind;      /* SsxCheatKind */
    const char* const* choices; /* SSX_CHEAT_CHOICE: what can be chosen (UTF-8), ending in a null; else null */
    const char* category; /* the heading it is listed under (UTF-8; those of one category come together), or null */
} SsxCheat;

#define SSX_RUN_STILL_BUSY (-1000)

typedef struct SsxGameModule {
    uint32_t version;  /* SSX_HOST_API_VERSION the module was built against */
    uint32_t size;     /* sizeof(SsxGameModule) */
    const char* game_id;

    /* Runs the game on the calling thread until it ends by itself or the host asks it to quit (quit_requested, or what
     * present returns). When it returns, every thread the module started has ended, its files are closed and the host
     * unloads it, so the next launch starts afresh. Returns 0 on a normal exit, or SSX_RUN_STILL_BUSY when a thread
     * would not end: the module then can't be unloaded. */
    int (*run)(const SsxHostApi* host, int argc, char** argv);

    /* The Cheats page (none: count 0). get_cheat and set_cheat are called on the host's thread, only while the game
     * is paused (waiting in present); a toggle's value is 0 or 1, a
     * choice's is its place in the list from 0, an action's is 1. The game should take a change up
     * on its own thread once it goes on. Either may be null when there are no cheats. */
    uint32_t cheat_count;
    const SsxCheat* cheats;
    int32_t (*get_cheat)(const char* key);
    void (*set_cheat)(const char* key, int32_t value);
} SsxGameModule;

/* Every module exports this (as a dynamic library) or links it under its own name (static builds). */
typedef const SsxGameModule* (*SsxGetGameModule)(void);
#define SSX_GAME_MODULE_ENTRY "ssx_game_module"

#ifdef __cplusplus
}
#endif

#endif
