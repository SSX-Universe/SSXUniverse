#pragma once

#include "ssx/online/ground.h"

#include <algorithm>

namespace ssx::online::ssx3 {

// How much of the sun gets to a rider, and how far they are inside, from step to step (cRenderStateMan::update): the light
// the ground around them sends back is the snow's under them while they ride, as it was while they are on a rail; in the air
// it goes towards full light, and near the end of a flight towards that of where they will land.
class RiderShade {
public:
  struct Now {
    Vec3 at;  // m, as everything here
    bool onRail = false, inAir = false, inTunnel = false;
    bool foreseen = false;  // whether it is known where they land:
    float landsIn = 0.0f, whole = 0.0f;  // seconds until then, and of all of the flight
    Vec3 landsAt;
  };

  void Step(const online::Ground& ground, const Now& now) {
    constexpr float kOnGround = 0.9f, kInAir = 0.02f, kMostLanding = 0.1f, kTaken = 0.5f;  // of the difference, each step
    inside = inside * 0.9f + (now.inTunnel ? 0.1f : 0.0f);
    if (from_ < 0.0f) {
      from_ = sun = ground.Sun(now.at);
      return;
    }
    float target = 1.0f, part = kInAir;
    if (now.onRail) {
      target = from_, part = 0.0f;
    } else if (now.inAir) {
      const float fades = std::min(std::max(now.whole * 0.5f, 2.0f), now.whole);
      if (now.foreseen && now.landsIn < fades) {
        target = ground.Sun(now.landsAt);
        part = std::clamp((fades - now.landsIn) / std::max(fades, 1.0f / 60.0f), 0.0f, kMostLanding);
      }
    } else {
      target = ground.Sun(now.at), part = kOnGround;
    }
    from_ += (target - from_) * part;
    sun += (from_ - sun) * kTaken;
  }

  float sun = 1.0f, inside = 0.0f;  // as RiderState has them

private:
  float from_ = -1.0f;  // what the ground sends back; less than nothing before the first step
};

}  // namespace ssx::online::ssx3
