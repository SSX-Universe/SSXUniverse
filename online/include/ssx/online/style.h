#pragma once

#include "ssx/online/figure.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/ground.h"
#include "ssx/online/placement.h"
#include "ssx/online/race.h"
#include "ssx/online/route.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online {

// A controller's buttons, by where they are. A keyboard stands in for one.
enum class PadButton : u8 { South, East, West, North, LeftShoulder, RightShoulder, Up, Down, Left, Right, Back, LeftStick, RightStick, Count };

// How a player holds their controller. Only the style of play knows what any of it means: there is no button for jumping
// here, as the games don't agree on one, nor on what there is to do at all.
struct RideInput {
  Vec2 left, right;                          // the sticks: -1 to 1, right and up
  float leftTrigger = 0.0f, rightTrigger = 0.0f;  // 0 to 1
  u32 buttons = 0;                           // a bit for each PadButton
  RidePhase phase = RidePhase::Riding;

  bool Down(PadButton b) const { return (buttons >> static_cast<u32>(b) & 1) != 0; }
  void Press(PadButton b) { buttons |= 1u << static_cast<u32>(b); }
};

// What a game keeps about a rider besides, such as their points or a boost meter: only that game's own style and HUD look
// into it.
class RideDetails {
public:
  virtual ~RideDetails() = default;
  virtual const char* GameId() const = 0;
};

// The track a rider presses into the snow right now.
struct Pressing {
  bool on = false;
  Vec3 left, right;   // its edges, on the snow
  Vec3 up{0, 0, 1};   // off the snow there
  float aside = 0.3f;  // m: how far beyond the edges the snow is pushed
};

// How a rider is right now: what it takes to draw them, and the few things true in any game.
struct RiderState {
  std::vector<float> shapes;     // how much of each of their figure's shapes
  std::vector<Placement> bones;  // of their figure; none if they have none, and then something plain stands on the board
  Placement board;       // x its right side, y its front, z up off it
  Vec3 velocity;         // m/s
  bool inAir = false;
  bool onRail = false;
  float sun = 1.0f;      // how much of the sun gets to them, 0 to 1
  Pressing pressing;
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

class Hud;
class RideSounds;

// How a game plays: its controls, riding, tricks, scoring, camera, HUD and sounds. One implementation per game, in
// online/src/<title>/, and none of them is the usual one: what a game doesn't say here, it doesn't have. A style sees a
// course only through this engine's types, as the course may be another game's.
class Style {
public:
  virtual ~Style() = default;
  virtual const char* GameId() const = 0;
  virtual double StepSeconds() const = 0;
  // How long riders wait at the start of a race before they may go.
  virtual double StartSeconds() const = 0;
  // `moves` is the rider's character's, or null for a rider without a figure. Another game's are for its style to leave
  // alone. `ground` and `route` must outlive the rider.
  virtual std::unique_ptr<Rider> NewRider(const Ground& ground, const CourseRoute& route, std::shared_ptr<const Moves> moves, Vec3 start, Vec3 direction) const = 0;
  // What its races show over the picture. Null (with `error`) if it can't be read; races then show something plain.
  virtual std::unique_ptr<Hud> LoadHud(std::string* error) const = 0;
  // What a race sounds like, with the character's own voice: content ids, which may be another game's. Null (with `error`)
  // if it can't be read; races are then silent.
  virtual std::unique_ptr<RideSounds> LoadSounds(std::string_view courseId, std::string_view characterId, std::string* error) const = 0;
  // Holds the controller as it takes to do something the game has a word for, such as "jump" (scripted test runs). False
  // if it knows no such word.
  virtual bool Do(std::string_view what, RideInput& input) const = 0;
};

// Between two states, for a picture taken between two steps.
RiderState Between(const RiderState& from, const RiderState& to, float part);

}  // namespace ssx::online
