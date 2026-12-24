// The course's surface, natively: what cPS2BezierMan::DrawPatches drew through the patch VU1 programs
// (graphics_patch.cpp). Included by render/ps2bezierman.cpp.
#pragma once

struct t4Matrix;
struct t4Vector;
class tPS2DrawState;

namespace port {
namespace gfx {

// One patch record (tPatchRecord: the 0x15 quadwords writePatch sent to VU1) evaluated into an n x n grid and drawn
// with state, its texture (state's first) and light map (its second, when it has one); net is the view and
// projection, screenScale and screenOffset the screen's map (cPS2GraphicsMan::CurrentNetMatrix, ScreenScale,
// ScreenOffset).
void draw_patch(const void* record, int n, const t4Matrix& net, const t4Vector& screenScale,
                const t4Vector& screenOffset, const tPS2DrawState& state);

} // namespace gfx
} // namespace port
