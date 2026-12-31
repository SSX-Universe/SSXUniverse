// Models, natively (graphics_model.cpp): what VU1 program 5 drew for cGraphicsMan::RenderModel.
#pragma once

struct t4Matrix;
struct t2Vector;
struct t4Vector;
struct tPS2DrawState;

namespace port {
namespace gfx {

// Draws a mesh (tUVScrollMesh::Packet, the model file's vertex data) through toClip (the mesh
// matrix times the view and projection) and the screen's scale and offset (cPS2GraphicsMan::ScreenScale and
// ScreenOffset) with state, its texture coordinates moved by uvOffset when there is one.
// lights is the light rig RenderModel was given (two matrices: graphics_light.h), its directions in the model's own
// space, or null for none.
void draw_model_context(const char* data, const t4Matrix& toClip, const t4Vector& screenScale,
                        const t4Vector& screenOffset, const tPS2DrawState& state, bool textured, const t2Vector* uvOffset,
                        const t4Matrix* lights);

// While it is on, models are read again each time they are drawn, as their points change (object/objnodes.cpp).
void set_model_bends(bool bends);

} // namespace gfx
} // namespace port
