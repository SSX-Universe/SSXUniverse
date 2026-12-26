// Riders, natively (graphics_char.cpp): their models as plain meshes, made once when a model is loaded.
#pragma once

struct t4Matrix;
struct t4Vector;
struct tPS2DrawState;

namespace port {
namespace gfx {

// Makes a mesh of one material's part of a model as it is in the file (data), its positions times scale. blended: its
// vertices are shared between up to three bones, else each batch of it follows one. shadow: it has no texture
// coordinates or normals. Gives its number for draw_rider_mesh, 0 when there is nothing in it. Any thread may load; the
// host gets the mesh when it is first drawn.
int make_rider_mesh(int pool, const char* data, int size, int offset, bool blended, bool shadow, float scale);
// Lets go of the meshes of what was loaded into the pool.
void free_rider_meshes(int pool);

// What the parts drawn next have in common: where they are seen from (cPS2GraphicsMan's net matrix, screen scale and
// offset), and their light, or null for one flat colour (set_rider_colour).
struct RiderView {
    const t4Matrix* net;
    const t4Vector* screenScale;
    const t4Vector* screenOffset;
    const t4Matrix* lights; // tLightMats' two
};
void set_rider_bones(const t4Matrix* bones, int count, const RiderView& view);
// alpha, red, green and blue, 1 for full.
void set_rider_colour(const float argb[4]);

void draw_rider_mesh(int mesh, const tPS2DrawState& state, bool textured);

} // namespace gfx
} // namespace port
