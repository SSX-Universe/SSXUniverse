#pragma once

// What SSX 3's style of play tells its own HUD and sounds about a rider.
#include "ssx/online/course.h"
#include "ssx/online/style.h"

#include <string>
#include <vector>

namespace ssx::online::ssx3 {

// Something on the race display (cHUDFX), as the game keeps it.
struct Effect {
  int slot = 0, id = 0;             // its place in the rider's list (cRiderMetrix::HUDfx), and what it is (eHUDFXID)
  float lasts = -1.0f, age = 0.0f;  // seconds; how far through it is, or how full, is the one over the other
  int number = 0, data = 0, more = 0;
  std::string text;
  float Part() const { return age / lasts; }
};

// What there is to hear of a rider (cRider's Audio members, and what the game tells its sound system).
struct RideNoise {
  // As they last were on the ground, 0 to 1: how fast, how deep in the snow, how far over on an edge, how hard they brake.
  float speed = 0.0f, pressure = 0.0f, edging = 0.0f, braking = 0.0f;
  float pace = 0.0f;  // cm/s, now
  online::GroundKind kind = online::GroundKind::PackedSnow;  // under the board
  enum class On : u8 { Ground, Air, Rail, Crash, None } on = On::None;
  enum class Fall : u8 { None, Slides, Tumbles } fall = Fall::None;  // down on the ground after a crash
  bool boosts = false;
  float flight = 0.0f, flown = 0.0f, rises = 0.0f;  // seconds: a whole jump (0 until it is known), so far, and until its top
  float landed = 0.0f;  // cm/s into the ground, the last time
  int ubers = 0;        // landed since the start
  // What happened in this step.
  enum Happened : u32 { Lifts = 1, Lands = 2, Hits = 4, Crashes = 8, HitsGround = 16, Bumps = 32, GetsUp = 64, Tweaks = 128, NoBoost = 256, PutBack = 512, Earns = 1024 };
  u32 happened = 0;
};

// All of it, for this game's HUD and sounds.
struct RideShow final : online::RideDetails {
  const char* GameId() const override { return "ssx3"; }
  std::vector<Effect> effects;
  float boost = 0.0f;       // how full their boost is, 0 to 1
  bool backwards = false;   // riding the other way round than they like to
  float down = 0.0f;        // how far they have fallen over, 0 to 1
  float uberLeft = 0.0f;    // seconds for ubers
  RideNoise noise;
};

}  // namespace ssx::online::ssx3
