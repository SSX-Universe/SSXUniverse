#pragma once

// What SSX 3's style of play tells its own HUD and sounds about a rider.
#include "ssx/online/course.h"
#include "ssx/online/style.h"

#include <optional>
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

// What there is to hear of a rider, in the game's units and numbers, for its sound system (game/sound).
constexpr int kNobodysVoice = 99;  // of a rider the game doesn't have

struct RideNoise {
  int motion = 0, surface = 0;  // eMotionState, eSurfaceType
  Vec3 at, velocity;            // cm, cm/s
  // As they last were on the ground, 0 to 1: how fast, how deep in the snow, how far over on an edge, how hard they brake.
  float speed = 0.0f, pressure = 0.0f, edging = 0.0f, braking = 0.0f;
  bool flightKnown = false;
  float flight = 0.0f, flown = 0.0f, top = 0.0f;  // seconds: a whole jump, so far, and when it is highest
  float landed = 0.0f;                            // cm/s into the ground, the last time
  float uberLeft = 0.0f;                          // seconds for ubers
  int uber = 0;                                   // eUberState
  int level = 1;                                  // of their abilities (cBEStatInterface::getStatLevel); of riders here alone
  int identity = 10;                              // whose voice they have: a rider's number, those of the game's own ten below 10
  float heading = 0.0f;                           // the way down the course where they are (cRider::PathHeading)
  // What the ride told the sound system in this step, in order (tSoundCall).
  struct Call {
    int what = 0;
    float a = 0.0f;
    int b = 0;
    int motion = 0, surface = 0;
    int uber = 0;  // eUberState
    u32 id = 0;    // of a thing on the course
    Vec3 at;       // where it is (cm)
    int with = -1, with2 = -1;  // other riders it concerns, by their number in the race
  };
  std::vector<Call> calls;
  bool gateDrops = false;  // the starting gate, in this step: only told of a course ridden by another game's rules
  // The avalanches near them (cAvalanche::getAvalancheDataByPosition): where they are on average (cm), how big, how far
  // the nearest is (cm), how many parts.
  Vec3 avalancheAt;
  float avalancheScale = 0.0f, avalancheDistance = 999999.0f;
  int avalancheParts = 0;
};

// All of it, for this game's HUD and sounds.
struct RideShow final : online::RideDetails {
  const char* GameId() const override { return "ssx3"; }
  std::vector<Effect> effects;
  float boost = 0.0f;       // how full their boost is, 0 to 1
  bool backwards = false;   // riding the other way round than they like to
  float down = 0.0f;        // how far they have fallen over, 0 to 1
  int gameMode = 0, gameEvent = 0;  // what the game plays (be/belibrary.h)
  int peakEvent = -1;               // which of the six down a whole peak, its races and then its jams
  RideNoise noise;
  // For the drops on the camera, of the one it films: where it is (cm), whether indoors, whether it was wiped, and where
  // riders landed hard since (cm, and cm/s into the ground).
  struct Lens {
    Vec3 eye;
    bool indoors = false, wiped = false;
    struct Splash {
      Vec3 at;
      float speed = 0.0f;
    };
    std::vector<Splash> splashes;
  };
  std::optional<Lens> lens;
};

}  // namespace ssx::online::ssx3
