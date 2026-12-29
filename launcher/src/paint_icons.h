#pragma once

#include "ssx/render/canvas.h"

namespace ssx::launcher::detail {

// Pictures of what the painter's buttons do, drawn from lines so that they are sharp at any size and take any look's colour.
enum class PaintIcon { Brush, Eraser, Blend, Fill, Pick, Undo, Redo, ShowAll, Larger, Open, Export, Save, Add, Up, Down, Merge, Remove, Shown, Hidden, Next, Transform, FlipAcross, FlipDown, TurnRight, Reset };

// `colour` has to be opaque: the lines go over each other. `size`: of the square it is in, in pixels.
void DrawPaintIcon(render::Canvas& canvas, PaintIcon icon, Vec2 centre, float size, Color colour);

}  // namespace ssx::launcher::detail
