#pragma once

#include "ssx/online/figure.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/ground.h"
#include "ssx/online/placement.h"
#include "ssx/online/race.h"
#include "ssx/online/route.h"

#include <memory>
#include <vector>

namespace ssx::online {

// What a player's device asks of their rider. What it means is up to the style.
struct RideInput {
  float x = 0.0f;  // the stick: -1 to 1, right and up
  float y = 0.0f;
  bool jump = false;  // held
  bool boost = false;
  float trickX = 0.0f;  // what starts tricks, such as a pad's arrows: -1 to 1, right and up
  float trickY = 0.0f;
  u8 grips = 0;         // what is held to hold on to the board: 1 and 2 the left pair, upper and lower, 4 and 8 the right
  bool reset = false;
  RidePhase phase = RidePhase::Riding;
};

// What else a game keeps about a rider, such as their points: only that game's own parts look into it.
class RideDetails {
public:
  virtual ~RideDetails() = default;
  virtual const char* GameId() const = 0;
};

// How a rider is right now: all that is needed to draw them.
struct RiderState {
  std::vector<float> shapes;     // how much of each of their figure's shapes
  std::vector<Placement> bones;  // of their figure; none if they have none, and then only the board is known
  Placement board;       // x its right side, y its front, z up off it
  float crouch = 0.0f;   // 0 to 1
  Vec3 velocity;         // m/s
  bool inAir = false;
  bool onRail = false;
  float down = 0.0f;     // how far they have fallen over, 0 to 1
  float tumble = 0.0f;   // and how far they have rolled since, in radians
  float boost = 0.0f;    // how full their boost is, 0 to 1
  float boostComing = 0.0f;  // and how full it would be if what they are doing paid off now
  bool backwards = false;    // riding the other way round than they like to
  float fade = 0.0f;     // how white the picture is, 0 to 1: they are being put back on the course
  std::shared_ptr<const RideDetails> details;  // may be null
  CameraView camera;
};

// Someone riding. Moves in steps of a fixed length, so that the same input always gives the same ride.
class Rider {
public:
  virtual ~Rider() = default;
  virtual void Step(const RideInput& input) = 0;
  virtual const RiderState& State() const = 0;
};

// How a game plays: its riding, tricks and scoring. One implementation per game, in
// games/<title>/online/. It sees a course only through this engine's types.
class Style {
public:
  virtual ~Style() = default;
  virtual const char* GameId() const = 0;
  virtual double StepSeconds() const = 0;
  // `moves` is the rider's character's, from this same game, or null for a rider without a figure. `ground` and
  // `route` must outlive the rider.
  virtual std::unique_ptr<Rider> NewRider(const Ground& ground, const CourseRoute& route, std::shared_ptr<const Moves> moves, Vec3 start, Vec3 direction) const = 0;
};

// Between two states, for a picture taken between two steps.
RiderState Between(const RiderState& from, const RiderState& to, float part);

// Where to draw them standing: on the board, or lying and rolling once they have fallen.
Placement Standing(const RiderState& state);

}  // namespace ssx::online
