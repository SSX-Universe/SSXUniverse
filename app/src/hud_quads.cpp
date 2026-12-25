#include "hud_quads.h"

namespace ssx::app {

void DrawHudQuads(render::Canvas& canvas, const HudFit& fit, std::span<const online::HudQuad> quads, std::span<const render::CanvasImage> pictures) {
  for (const online::HudQuad& q : quads) {
    if (q.shape != online::HudQuad::Shape::Picture) {
      Vec2 points[3];
      for (size_t i = 0; i < 3; ++i) points[i] = Vec2(q.points[i].x * fit.scale, fit.top + q.points[i].y * fit.scale);
      if (q.shape == online::HudQuad::Shape::Triangle) canvas.FillTriangle(points, q.colours);
      else canvas.DrawLine(points[0], points[1], fit.scale, q.colours[0]);
      continue;
    }
    const Rect at = fit.Place(q.at, q.size);
    if (q.picture < 0) canvas.FillRect(at, q.colour);
    else if (static_cast<size_t>(q.picture) < pictures.size()) canvas.DrawImagePart(pictures[static_cast<size_t>(q.picture)], Rect(q.from.x, q.from.y, q.to.x - q.from.x, q.to.y - q.from.y), at, q.colour, q.angle);
  }
}

}  // namespace ssx::app
