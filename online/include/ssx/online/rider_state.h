#pragma once

#include "ssx/core/types.h"
#include "ssx/online/course_effects.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/placement.h"
#include "ssx/online/rider_flight.h"

#include <memory>
#include <optional>
#include <vector>

namespace ssx::online {

// What a game keeps about a rider besides, such as their points or a boost meter: only that game's own style and HUD look
// into it.
class RideDetails {
public:
  virtual ~RideDetails() = default;
  virtual const char* GameId() const = 0;
};

// How a rider lights up.
struct RiderGlow {
  bool whole = false, underfoot = false;  // all of them, or what they stand on, is light on top of what is behind it
  Vec3 from{0, 0, 1}, light;              // and more light on them, from one way (unit length)
};

// How a rider is right now: what it takes to draw them, and the few things true in any game.
struct RiderState {
  std::vector<float> shapes;     // how much of each of their figure's shapes
  std::vector<Placement> bones;  // of their figure; none if they have none, and then something plain stands on the board
  Placement board;       // x its right side, y its front, z up off it
  Vec3 velocity;         // m/s
  bool inAir = false;
  bool fallen = false;  // they lie there, or tumble; only known where they are moved
  bool gettingUp = false;  // after that; known like it
  bool onRail = false;
  bool through = false;  // over the finish line by their own game's reckoning, where it has one: it rides on by itself then
  RiderFlight flight;
  float sun = 1.0f;      // how much of the sun gets to them, 0 to 1
  float inside = 0.0f;   // how far they are in a tunnel or the like, 0 to 1, where neither sky nor snow gets in
  u32 points = 0;       // for tricks, which every SSX game gives; in a knockdown, its Knocks
  u32 pointsToCome = 0;  // what they get on top if they are through now, of tricks in a row that don't count yet; not sent
  u32 doing = 0;         // in their own game's numbers, what others who ride by the same game have to know: whether they duck, say
  // What there is to hear of them, in their own game's terms: another machine's riders make the same sounds of it. At most
  // kMostHeard bytes. As word of it may get lost, it says again what sounded lately.
  std::vector<u8> heard;
  static constexpr size_t kMostHeard = 255;
  // What their game's race display shows of them, in its own terms, for who watches them from another machine. At most
  // kMostDisplay bytes. A party only sends it once somebody is through, as nobody watches before.
  std::vector<u8> display;
  static constexpr size_t kMostDisplay = 400;
  std::shared_ptr<const RiderSpray> spray;  // what they throw up; null for nothing
  RiderGlow glow;
  // How strong the shadow of what they stand on is beside their own, 0 to 1. Not said: whole in the air, and none on the ground.
  std::optional<float> boardShadow;
  float fade = 0.0f;     // how much of the picture has gone to Style::FadeColour, 0 to 1: they are being put back on the course
  float seen = 1.0f;     // and how solid they are themselves meanwhile, 0 for not there at all
  std::shared_ptr<const RideDetails> details;  // may be null
  CameraView camera;
};

// Between two states, for a picture taken between two steps.
RiderState Between(const RiderState& from, const RiderState& to, float part);

}  // namespace ssx::online
