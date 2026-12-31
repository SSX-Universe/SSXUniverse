// The frame's draws, made into host commands (graphics_record.cpp), as in SSX Tricky's port, where it came from.
//
// The game's graphics manager (render/ps2graphicsman.cpp) keeps its maths: where a sprite or a glyph lands on the
// screen, its texture coordinates and colour, all as the PS2 code works them out. Instead of writing that into GS
// packets, it hands the corners here with the draw state the game set (graphics_state.h), and at the end of the frame
// the draws go to the host as one SsxGfxFrame. Textures are decoded from the texture manager's own records.
#pragma once

#include <stdint.h>

#include "ssx/host/host_api.h"
#include "graphics_state.h"

class cPS2TexMan;
struct t4Vector;

namespace port {
namespace gfx {

// A corner as the game works it out for the GS: x and y in 16ths of a pixel around the GS's window centre (2048, 2048),
// z on the GS's 24-bit scale (larger is nearer), u and v from 0 to 1 across the texture.
struct ScreenVertex {
    float x, y, z;
    float u, v;
};

// Starts a frame of width x height pixels, with its textures from texMan.
void begin_frame(cPS2TexMan* texMan, int width, int height);

// A screen-aligned rectangle from corner a to corner b (a GS sprite), coloured rgba (the GS's raw values, 128 for 1.0),
// drawn with state; textured with state's first texture when textured.
void sprite(const tPS2DrawState& state, const ScreenVertex& a, const ScreenVertex& b, const unsigned char rgba[4],
            bool textured);

// A line one of the frame's pixels wide between a and b, coloured from ca to cb, untextured, drawn with state.
void line(const tPS2DrawState& state, const ScreenVertex& a, const unsigned char ca[4], const ScreenVertex& b,
          const unsigned char cb[4]);

// A corner a VU1 program would have made: the screen matrix's output before the divide (x and y in 16ths of a pixel
// around 2048, z on the GS's scale, all times w, and w), so the host clips and interpolates in perspective; u and v
// across the texture, and a colour in the GS's raw values.
struct HomogeneousVertex {
    float x, y, z, w;
    float u, v;
    unsigned char rgba[4];
    float u1, v1; // the light map's coordinates, when the strip has one
};

// A triangle strip of count corners drawn with state, Gouraud shaded; textured with state's first texture when textured.
// With lightmap, state's second texture is a light map as SSX's course patches use it: the textured colour less the
// light map's, times its alpha (128 as 1.0).
// sortState, when given, places the draw among the others in its stead (a second pass over a surface goes where the
// surface's own state put it).
void strip(const tPS2DrawState& state, const HomogeneousVertex* vertices, int count, bool textured,
           bool lightmap = false, const tPS2DrawState* sortState = nullptr);

// Meshes that stay with the host from frame to frame (SsxGfxMeshCommand), for the models moved by bones: an id, which
// remove_mesh gives back. morphs: vertexCount * morphCount moves of 4 floats, or none.
int add_mesh(const SsxGfxMeshVertex* vertices, int vertexCount, const uint32_t* indices, int indexCount,
             const float* morphs = nullptr, int morphCount = 0);
void remove_mesh(int id);

// count rows of 4 floats in this frame's rows (for skins' bones, light and morph weights); first is the first's number.
float* add_rows(int count, uint32_t* first);

// A mesh drawn with its bones this frame, with state; textured with state's first texture when textured.
// With sortState, the draw takes its place in the order by that state instead (a second pass over the one before).
// lightmap as strip's. distance is how far it is, for one that may go among the effects (AlphaSortKey 0).
void skin_draw(const tPS2DrawState& state, bool textured, const SsxGfxSkin& skin,
               const tPS2DrawState* sortState = nullptr, bool lightmap = false, float distance = 0.0f);

// The map from what the game's net matrix gives (c) to the host's clip space in the current target, as the VU1 programs
// and the GS did it: x and y to GS pixels by the screen's scale and offset, then around the window's centre (2048, 2048)
// to the frame, and z on the GS's 24-bit scale, larger nearer (what strip does to each corner). The frame's depth is that
// way round too (SsxGfxFrame's depth_reversed). m = net, then that map; both take row vectors.
void screen_map(const float net[4][4], const t4Vector& scale, const t4Vector& offset, float m[4][4]);

// The depth, over w, given to what is past the far plane: just nearer than nothing at all (0).
constexpr float kFarthest = 1e-7f;

// The depth range of the perspective projection that is set now, or an orthographic one (nearZ 0): screen_z works the
// depth out from the distance alone. The net matrix's z and w are nearly the same far away, and the difference
// between them lost what tells two surfaces there apart.
void set_depth_range(float nearZ, float farZ, float centre);

// The GS's z, before the divide, of a point the net matrix gave as c.
float screen_z(const t4Vector& c, const t4Vector& scale, const t4Vector& offset);

// A texture's size in texels, from the texture manager; false when there is none.
bool texture_size(int textureId, int* width, int* height);

// Frames shown so far.
unsigned frame_count();

// The draw state manager's current view state (cPS2DrawStateMan::CurrentViewState), part of each draw's sort key.
void set_view(int view);

// Later draws go into the texture textureId, a locked frame texture (cPS2GraphicsMan::LockFrameToTexture), which the
// host keeps as a render target; -1 goes back to the frame. Corners are then around 2048 in the texture's own pixels.
// False when there is no such texture.
bool set_target(int textureId);
int current_target();
// The size in pixels of where draws go now: the target's, or the frame's (the screen widened to the display's shape).
void current_size(int* width, int* height);
// Clears a texture drawn into this frame to rgba (the GS's raw values) before its draws.
void clear_target(int textureId, const unsigned char rgba[4]);

// Notes a draw the port doesn't make yet (what: the manager's function), for the log.
void unported(const char* what);

// Hands the frame to the host, cleared first to clearColour (0x00BBGGRR, the GS's raw values), its draws in the order
// the PS2's draw state manager would have drawn them (cPS2DrawStateMan::SortDrawStates). The picture is
// the pictureHeight lines from pictureTop on; above and below it the frame is cleared to black.
// brightness: what the flip multiplied each colour by, 128 for 1.0 (the screen's tint; the brightness setting is the launcher's).
// lastPicture: how much of the picture shown before shines through, 0 to 1. The game's fades and dissolves are made of
// it: the flip laid the frame over what the screen still showed, with the filter's alpha.
void present(unsigned int clearColour, int pictureTop, int pictureHeight, const float brightness[3], float lastPicture);

// What the light of the menus' models and the colours of text and of the HUD's and menus' pictures are multiplied by: 1 as
// the original, whose menus are half as bright as a screen can be (their textures stop at 128), or 2 with the option
// bright_menus. Taken up once a frame.
float menu_brightness();

// Whether the player's own picture of a button (SSX_BUTTON_...) is there; draw_button puts it over a rectangle of the
// screen, as wide and high as fits, corners as strip takes them.
bool has_button(int button);
void draw_button(const tPS2DrawState& state, int button, const HomogeneousVertex corners[4]);

// Models drawn from here on are the front end's object of this instance (section and index); 0 for none. What the menus
// stand in front of is made to fill a picture wider than 4:3.
void set_menu_object(int instance);

// Shows a film's picture at once, as a frame of its own: width x height pixels of RGBA, rows top first, in the middle
// of the display as the game's 512 x 448 screen lies there. nullptr shows the last one again. What the game has drawn
// for its next frame stays. end_film lets go of the picture.
void show_film_picture(const unsigned char* rgba, int width, int height);
void end_film();

// A texture got new pixels (cPS2TexMan::SetNewTextureData): it is sent to the host again when next used.
void texture_changed(int textureId);

// Another set of textures took the last one's place (cPS2TexMan::layOutMemory): their numbers mean others now.
void textures_replaced();

// How far away the model is that the next strips are of, in the course's units; less than 0: they aren't a model's.
void set_model_distance(float distance);

// The sort key an effect this far away is drawn with, 0 the nearest; they come in steps. Many small ones are best handed
// in sorted by it, as each change is a draw of its own.
int effect_step(float distance);

// Where draws into the frame may go from now on (a view's window), in the game's screen pixels.
void set_scissor(int x, int y, int width, int height);

// A box on the game's screen, in whole pixels (at most 16 each way), and a depth on the GS's scale.
struct SeenBox {
    int x, y, width, height;
    float z;
    int none, full; // how many of its pixels in view leave nothing of the light, and how many all of it (more: more)
};
// Adds light over everything drawn so far: count corners, three for each triangle, coloured rgba (the GS's raw values,
// alpha 128 as 1.0), as strong as the share of box that nothing nearer than its depth covers, or with shrinkTo (in the
// corners' units) at its full strength but so much smaller, towards that point. With the texture textureId, or none (-1).
void add_light(int textureId, const SeenBox& box, const ScreenVertex* corners, const unsigned char (*rgba)[4],
               int count, const ScreenVertex* shrinkTo = nullptr);

} // namespace gfx
} // namespace port
