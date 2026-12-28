#pragma once

#include "ssx/core/types.h"
#include "ssx/online/placement.h"
#include "ssx/online/race.h"
#include "ssx/online/rider_flight.h"
#include "ssx/online/things.h"

#include <memory>
#include <span>
#include <vector>

namespace ssx::rhi {
class Device;
}

namespace ssx::online {

class CoursePicture;
class RideDetails;
struct CameraView;

// What a course's own game makes of its things while people ride there by another game's rules: what gives way, breaks or
// opens, and what it gives to whoever sets it off. It comes from the course's details (CourseDetails::NewLife), so a style of
// play never learns whose course it is. A course ridden by its own game's rules needs none.
//
// Every machine has its own and works it out from where everybody is, so nothing about it is sent; what it does by chance
// starts from the same numbers everywhere.

// Somebody who rides, as they are after a step.
struct LifeRider {
  bool known = false;     // whether anything is known of where they are
  bool here = false;      // this machine moves them; only they get anything
  bool computer = false;
  Placement board;        // as RiderState has it
  std::span<const Placement> bones;  // where their figure is, whatever its skeleton; may be none
  Vec3 velocity;          // m/s
  bool inAir = false;
  bool fallen = false, gettingUp = false;
  bool onRail = false;
  RiderFlight flight;
  u32 points = 0;
  int lapsLeft = 0;  // 0 in the last one
};

// Somebody of this machine who has run into something solid.
struct LifeHit {
  size_t rider = 0;
  i32 solid = -1;  // for Ground::Solid
  Vec3 place, normal;  // the way out, unit length
  float depth = 0.0f;
  Vec3 velocity;   // theirs, before it
};

// What they find it to be.
struct LifeAnswer {
  bool there = true;     // false: it has just gone out of their way
  float mass = 1000.0f;  // kg; 0 for something that hardly stops them
  bool givesWay = false;  // it flies off rather than throwing them back
};

// What the course gives a rider, or does to them. The style they ride by makes of it what its game has for that.
struct LifeGift {
  enum class Kind : u8 {
    Push,        // `by`: m/s more; `fallenToo`: it takes those along who have fallen, too
    Upright,     // they stand on their board again, should they have fallen
    Shift,       // `by`: metres further
    Move,        // to `place`, facing its y
    Reset,       // they are where nobody should be
    Points,      // `amount`
    Multiplier,  // of what their next trick is worth, `amount` times
    Boost,       // `amount` of a full boost meter
    SpeedBoost,  // for `amount` seconds
    TrickBoost,  // for `amount` seconds
    Time,        // `amount` seconds more for the event, which everybody gets
    Checkpoint,  // `amount` seconds more for the event, as Time, for being the first of all at a checkpoint (Checkpoints)
    Shake,       // of what they look through: by `amount` of its distance, for `seconds`
  };
  Kind kind = Kind::Push;
  size_t rider = 0;
  float amount = 0.0f;
  float seconds = 0.0f;
  bool fallenToo = false;
  Vec3 by;
  Placement place;
};

struct RiderLit {
  float sun = 1.0f, inside = 0.0f;
};

// Something to be heard of what a course's things do, which only its own game's sounds make anything of.
struct LifeNoise {
  i32 thing = -1, sound = -1;  // by the game's own numbers; no sound for the thing's usual one
  Vec3 place;                  // of who set it off
  float speed = 0.0f;          // and theirs, m/s
  std::shared_ptr<const RideDetails> details;  // for a game that has more to say than fits here: all of a step's at once
};

class CourseLife {
public:
  virtual ~CourseLife() = default;
  // From where the next step is looked at by one of the players here, and how many times as far as the course's game shows (OnlineSettings). Before the
  // first step, too: what is there is brought in.
  virtual void Look(const CameraView& from, float renderDistance, size_t player = 0) { (void)from, (void)renderDistance, (void)player; }
  // The course as its own game draws it, or null for the engine to do it (Riders::Picture).
  virtual CoursePicture* Picture(rhi::Device& device) {
    (void)device;
    return nullptr;
  }
  // After every step of the riders, a sixtieth of a second: the same number of them as at the start. `waits` is how long it
  // is until they may go, in seconds.
  virtual void Step(std::span<const LifeRider> riders, RidePhase phase, float waits) = 0;
  // While they move, as a style's riders run into something.
  virtual LifeAnswer Met(const LifeHit& hit) = 0;
  // What there is to give out since the last time.
  virtual std::vector<LifeGift> TakeGifts() = 0;
  virtual const ThingsNow& Things() const = 0;
  // How the course's light gets to a rider now, or null where what their own game says of it does (RiderState::sun, inside).
  virtual const RiderLit* Lit(size_t rider) const {
    (void)rider;
    return nullptr;
  }
  // What there is to hear since the last time.
  virtual std::vector<LifeNoise> TakeNoises() { return {}; }
};

}  // namespace ssx::online
