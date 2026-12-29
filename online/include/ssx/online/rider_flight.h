#pragma once

#include "ssx/online/vec3.h"

namespace ssx::online {

// When a rider last left the snow, a rail or the air for another of them, and where a flight is going to end: what another machine needs to
// show a jump, a landing or getting onto a rail where they are, instead of where it guesses them.
struct RiderFlight {
  float since = 1e9f;    // seconds since `inAir` or `onRail` last changed; a lot for never
  Vec3 turnedAt;         // where the board was then
  float landsIn = 0.0f;  // seconds until they come down, as their game foresees it; 0 for not known, or not in the air
  Vec3 landsAt;
  Vec3 pull;             // m/s²: how their way bends and how they speed up just now
  Vec3 spin;             // radians a second about it: how all of them turns, as their body does
};

}  // namespace ssx::online
