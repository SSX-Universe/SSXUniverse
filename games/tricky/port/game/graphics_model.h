// Models, natively (graphics_model.cpp): what VU1 program 5 drew for cPS2GraphicsMan::RenderModel.
#pragma once

struct t4Matrix;
struct t2Vector;
struct t4Vector;
class tPS2DrawState;

namespace port {
namespace gfx {

// Draws one of a mesh's contexts (tMeshQuadContext::Data, the model file's vertex data) through toClip (the mesh
// matrix times the view and projection) and the screen's scale and offset (cPS2GraphicsMan::ScreenScale and
// ScreenOffset) with state, its texture coordinates moved by uvOffset when there is one.
// toWorld is the mesh's matrix (lighting turns the normals into the world with it), lights the light rig RenderModel was
// given (two matrices: graphics_light.h), or null for none.
void draw_model_context(const char* data, const t4Matrix& toClip, const t4Vector& screenScale,
                        const t4Vector& screenOffset, const tPS2DrawState& state, bool textured, const t2Vector* uvOffset,
                        const t4Matrix& toWorld, const t4Matrix* lights);

// Draws one strip of a grid mesh (cPS2GridMesh: a fence bending after a hit): count vertices as it packs them, three
// shorts for a position and a normal (/32767) and two for the texture coordinates (4.12 fixed point); the rest as above.
void draw_grid_strip(const short* positions, const short* normals, const short* uvs, int count, const t4Matrix& toClip,
                     const t4Vector& screenScale, const t4Vector& screenOffset, const tPS2DrawState& state,
                     const t4Matrix& toWorld, const t4Matrix* lights);

// While on, the title screen's picture (four large textured squares, two on each of the doors that open) reaches the
// sides of a wide display: beside each square, the outer part of its picture again, mirrored and as wide as needed.
void extend_title_picture(bool on);

} // namespace gfx
} // namespace port
