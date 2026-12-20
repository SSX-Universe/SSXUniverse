#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/online/race.h"
#include "ssx/online/style.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::online {

// What a race shows over the picture, in a game's own look. A game reads it from the player's install and lays it out; the
// engine only draws what comes back, so that it needs to know nothing of any game's fonts or meters.

// A part of a picture somewhere on the screen.
struct HudQuad {
  i32 picture = -1;  // of Hud::Pictures; -1 for a plain one
  Vec2 at, size;
  Vec2 from, to{1, 1};  // which part of the picture, 0 to 1
  Color colour;
  i32 layer = 0;
};

struct HudView {
  float width = 640.0f;  // of the screen, in units of which it is 480 high; at least 640
  RidePhase phase = RidePhase::Riding;
  bool starts = true;    // whether there is a countdown
  double clock = 0.0;    // seconds since the start, below zero before it; goes on after the finish
  double time = 0.0;     // the rider's, which stops at the finish
  double best = 0.0;     // and the best so far, 0 for none
  bool bestNow = false;  // whether this one is it
  float distance = 0.0f, length = 0.0f;  // how far down the course they are, and how far that goes, in metres
  float speed = 0.0f;                    // m/s
  float boost = 0.0f, boostComing = 0.0f;  // 0 to 1: what they have, and with what they would get for landing now
  bool backwards = false;                // riding the other way round than they like to
  std::shared_ptr<const RideDetails> details;  // the rider's, from the game they ride in; may be null
  std::vector<std::string> lines;        // what else to say, at the bottom; UTF-8
};

class Hud {
public:
  virtual ~Hud() = default;
  virtual const std::vector<Image>& Pictures() const = 0;
  // Adds what is to be drawn, what comes first furthest back.
  virtual void Draw(const HudView& view, std::vector<HudQuad>& out) const = 0;
};

}  // namespace ssx::online
