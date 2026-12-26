// The course's surface, natively: what cPS2BezierMan::DrawPatches drew through the patch VU1 programs
// (graphics_patch.cpp). Included by render/ps2bezierman.cpp.
#pragma once

struct t4Matrix;
struct t4Vector;
struct tPS2DrawState;

namespace port {
namespace gfx {

// One patch record (tPatchRecord: the 0x15 quadwords writePatch sent to VU1) evaluated into an n x n grid and drawn
// with state, its texture (state's first) and light map (its second, when it has one); net is the view and
// projection, screenScale and screenOffset the screen's map (cPS2GraphicsMan::CurrentNetMatrix, ScreenScale,
// ScreenOffset).
// lod: the grid sizes the patches across its four edges draw (tPatchEntry::Lod), which the grid's edges are fitted to;
// or null.
void draw_patch(const void* record, int n, const t4Matrix& net, const t4Vector& screenScale,
                const t4Vector& screenOffset, const tPS2DrawState& state, const unsigned char* lod = nullptr);

// The patch again with a texture laid over it (cPS2BezierMan::drawQueued's second pass, a rider's shadow): state's
// second texture, at the place project gives each point (a queued entry's Second, cPlayerShadow's mUVProjMat, as the
// VU took it: u = sum of Rows[k].x * p[k]), blended by state's second mode, over the patch already drawn.
void draw_patch_projected(const void* record, int n, const t4Matrix& net, const t4Vector& screenScale,
                          const t4Vector& screenOffset, const tPS2DrawState& state, const t4Matrix& project,
                          const unsigned char* lod = nullptr);

} // namespace gfx
} // namespace port
