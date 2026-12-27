#include "hud_quads.h"

#include <iterator>

namespace ssx::app {
namespace {

using render::PromptButton;
constexpr PromptButton kButtons[] = {PromptButton::South, PromptButton::East, PromptButton::West, PromptButton::North, PromptButton::LeftShoulder,
                                     PromptButton::RightShoulder, PromptButton::LeftTrigger, PromptButton::RightTrigger, PromptButton::DPad};  // online::HudButton
static_assert(std::size(kButtons) == static_cast<size_t>(online::HudButton::DPad) + 1);

}  // namespace

void Mirror(Rect& at, Rect& part) {
  if (at.w < 0.0f) at.x += at.w, at.w = -at.w, part.x += part.w, part.w = -part.w;
  if (at.h < 0.0f) at.y += at.h, at.h = -at.h, part.y += part.h, part.h = -part.h;
}

void DrawHudQuads(render::Canvas& canvas, const HudFit& fit, std::span<const online::HudQuad> quads, std::span<const render::CanvasImage> pictures, render::ButtonImages* buttons) {
  for (const online::HudQuad& q : quads) {
    if (q.shape != online::HudQuad::Shape::Picture) {
      Vec2 points[3];
      for (size_t i = 0; i < 3; ++i) points[i] = Vec2(q.points[i].x * fit.scale, fit.top + q.points[i].y * fit.scale);
      if (q.shape == online::HudQuad::Shape::Triangle && q.picture >= 0) {
        if (static_cast<size_t>(q.picture) < pictures.size()) canvas.DrawImageTriangle(pictures[static_cast<size_t>(q.picture)], points, q.uv, q.colour);
      } else if (q.shape == online::HudQuad::Shape::Triangle) canvas.FillTriangle(points, q.colours);
      else canvas.DrawLine(points[0], points[1], fit.scale, q.colours[0]);
      continue;
    }
    Rect at = fit.Place(q.at, q.size);
    Rect part(q.from.x, q.from.y, q.to.x - q.from.x, q.to.y - q.from.y);
    Mirror(at, part);
    if (q.button && buttons && buttons->Draw(canvas, kButtons[static_cast<size_t>(*q.button)], at, q.colour)) continue;
    if (q.picture < 0) canvas.FillRect(at, q.colour);
    else if (static_cast<size_t>(q.picture) < pictures.size()) canvas.DrawImagePart(pictures[static_cast<size_t>(q.picture)], part, at, q.colour, q.angle);
  }
}

}  // namespace ssx::app
