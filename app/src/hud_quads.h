#pragma once

#include "ssx/online/hud.h"
#include "ssx/render/button_images.h"
#include "ssx/render/canvas.h"

#include <algorithm>
#include <span>

namespace ssx::app {

// How what a game lays out for a screen 480 high (online::HudQuad) goes onto one of `size`, in pixels.
struct HudFit {
  explicit HudFit(Vec2 size) : HudFit(Rect(0, 0, size.x, size.y)) {}
  explicit HudFit(const Rect& part) : scale(std::min(part.h / 480.0f, part.w / 640.0f)), left(part.x), top(part.y + (part.h - 480.0f * scale) * 0.5f), width(part.w / scale) {}
  Vec2 Place(Vec2 at) const { return Vec2(left + at.x * scale, top + at.y * scale); }
  Rect Place(Vec2 at, Vec2 size) const { return Rect(left + at.x * scale, top + at.y * scale, size.x * scale, size.y * scale); }
  float scale, left, top;  // a tall window has bars of its own
  float width;       // of the screen, as the game has it
};

// A size below 0, as of the back of a picture that spins, becomes the same place with `part` the other way round: the canvas
// draws nothing for one.
void Mirror(Rect& at, Rect& part);

// With `buttons`, the player's choice of button pictures goes in place of the game's own.
void DrawHudQuads(render::Canvas& canvas, const HudFit& fit, std::span<const online::HudQuad> quads, std::span<const render::CanvasImage> pictures, render::ButtonImages* buttons);

}  // namespace ssx::app
