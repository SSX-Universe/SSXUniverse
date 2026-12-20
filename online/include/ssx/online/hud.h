#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/online/race.h"
#include "ssx/online/song.h"
#include "ssx/online/style.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::online {

// What a race shows over the picture, in the look of the game that is played, whichever game the course is from. It reads it from the player's install and lays it out; the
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
  i32 place = 1;                         // among everybody in the race, 1 for who is in front
  std::vector<float> others;             // how far down the course each of the others is, in metres; empty when riding alone
  std::shared_ptr<const RideDetails> details;  // what else there is to the rider, from the same game's style; may be null
  std::shared_ptr<const SongPlaying> song;  // what can be heard of music, if anything
  std::vector<std::string> lines;        // what else to say, at the bottom; UTF-8
};

class Hud {
public:
  virtual ~Hud() = default;
  virtual const std::vector<Image>& Pictures() const = 0;
  // The player changed the game's settings, which it gives as its own keys and values.
  virtual void SetOptions(const std::vector<std::pair<std::string, std::string>>&) {}
  // A race is about to begin, or begins again.
  virtual void Begin() {}
  // How things are after each step of the rider (Style::StepSeconds), for what moves on it.
  virtual void Step(const HudView&) {}
  // Adds what is to be drawn, what comes first furthest back.
  virtual void Draw(const HudView& view, std::vector<HudQuad>& out) const = 0;
};

}  // namespace ssx::online
