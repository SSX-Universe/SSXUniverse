#pragma once

#include "ssx/online/ground.h"
#include "ssx/online/style.h"

#include <span>
#include <vector>

// A rider as another machine gets to see them: what it takes to draw them, whichever game they ride as. What only their
// own game knows about them (RideDetails) and their camera stay behind.
namespace ssx::online {

// A few hundred bytes: places to a fraction of a millimetre, turns to a few thousandths of a degree. What their display
// shows only if it is asked for.
void WriteRider(const RiderState& rider, std::vector<u8>& out, bool display = true);
// What somebody sent, which may be anything. False if it can't be a rider; everything in one that is taken is a sound
// number, but it may have another count of bones or shapes than their figure.
bool ReadRider(std::span<const u8> data, RiderState& out);

// Somebody else's rider, from what arrives of them now and then: how they moved is taken from a little in the past, between
// two things that are known, and where they are from there on the way they went. How far in the past follows the connection.
// What is guessed of them follows the snow or their flight, lands on the snow and stops at what is solid, given the ground
// they ride on. How they stand hurries to catch up when they jump or land, so that it goes with where they are.
class RemoteRider {
public:
  // `clock` is the sender's time in the race at that state, `now` this machine's as it came.
  void Add(double clock, double now, RiderState state);
  // As they are at `now`. Null before anything came. `ground` may be null: then guesses go straight on.
  const RiderState* At(double now, const Ground* ground = nullptr);
  double Delay() const { return delay_; }

private:
  struct Known {
    double clock;
    RiderState state;
    bool turns = false;  // left the ground or came back to it just then
  };
  std::vector<Known> known_;  // oldest first
  double delay_ = 0.1, late_ = 0.0, shownAt_ = -1e9, every_ = 0.05;
  Vec3 lastAt_{1e9f, 0, 0};
  RiderState shown_;
};

}  // namespace ssx::online
