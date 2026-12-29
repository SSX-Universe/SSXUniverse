#pragma once

#include "ssx/online/ground.h"
#include "ssx/online/rider_state.h"

#include <span>
#include <vector>

// A rider as another machine gets to see them: what it takes to draw them, whichever game they ride as. What only their
// own game knows about them (RideDetails) and their camera stay behind.
namespace ssx::online {

// Which of a figure's bones keep their place on another one, as an arm does on its shoulder: how each of those is turned says
// where it is. Found by watching the rider, so nobody has to know the figure.
struct BoneLinks {
  static constexpr u8 kNone = 0xFF;
  struct Link {
    u8 to = kNone;  // an earlier bone
    Vec3 at;        // there, by that one's axes
  };
  u8 version = 0;  // never 0 for one that is there
  std::vector<Link> bones;
};
void WriteLinks(const BoneLinks& links, std::vector<u8>& out);
bool ReadLinks(std::span<const u8> data, BoneLinks& out);

// A few hundred bytes, with links less than half as many: places to a fraction of a millimetre, turns to a few thousandths of a degree. What their display
// shows only if it is asked for.
void WriteRider(const RiderState& rider, std::vector<u8>& out, bool display = true, const BoneLinks* links = nullptr);
// What somebody sent, which may be anything. False if it can't be a rider; everything in one that is taken is a sound
// number, but it may have another count of bones or shapes than their figure. `known`: the links that came from them; false
// too if it was written by others.
bool ReadRider(std::span<const u8> data, RiderState& out, std::span<const BoneLinks> known = {});

// Tells others of a rider: when it is time to again (every so often, and at once when they get onto something else), and what.
class RiderTeller {
public:
  static constexpr double kEvery = 0.045;  // seconds
  // After every step.
  bool Due(const RiderState& rider, double clock);
  // Links to be sent before what is written with them, once each, in a way that they surely arrive. Null for no new ones.
  const BoneLinks* NewLinks();
  // Somebody may have missed them.
  void Again() { new_ = coming_.version != 0; }
  // As WriteRider.
  void Write(const RiderState& rider, std::vector<u8>& out, bool display) const;

private:
  void Watch(const RiderState& rider);
  struct Candidate {
    u8 to;
    Vec3 at;
  };
  std::vector<std::vector<Candidate>> could_;  // for each bone, the links that held so far
  BoneLinks links_, coming_;                   // in use, and sent but maybe not arrived yet
  int watched_ = 0, waits_ = 0;
  Vec3 velocity_, pull_, spin_;
  Placement body_;
  double before_ = -1e9;
  double next_ = -1e9;  // when word of them is due again
  Vec3 at_;
  bool put_ = false;    // somewhere else since then
  bool wasInAir_ = false, wasOnRail_ = false, new_ = false;
  bool inAir_ = false, onRail_ = false;  // as they were last told of
};

// Somebody else's rider, from what arrives of them now and then: how they moved is taken from a little in the past, between
// two things that are known, and where they are from there on the way they went. How far in the past follows the connection.
// What is guessed of them follows the snow, the rail they are on or their flight, lands on the snow or a rail and stops at
// what is solid, given the ground they ride on. How they stand turns with the rail, and hurries to catch up when they jump or land, so that it goes with where they are.
class RemoteRider {
public:
  // `clock` is the sender's time in the race at that state, `now` this machine's as it came.
  void Add(double clock, double now, RiderState state);
  // The same from what was sent of them. False if it can't be read.
  bool Add(double clock, double now, std::span<const u8> data);
  bool AddLinks(std::span<const u8> data);
  // As they are at `now`. Null before anything came, and when nothing has for some seconds. `ground` may be null: then guesses go straight on.
  // With `whole`, for who only watches them: the place, too, is as of when they stood like that, so that the two go together, and
  // nothing is guessed. Else they are put where they are by now, as whoever rides beside them needs it. It takes a few seconds to change.
  const RiderState* At(double now, const Ground* ground = nullptr, bool whole = false);
  // How they were at `clock` by what came before and after it, for a replay, which knows both. False where it doesn't. Forgets what was before.
  bool Then(double clock, RiderState& out);
  double Behind() const { return behind_; }  // how long ago they were where they are shown
  double Delay() const { return delay_; }
  // Where they were as it was last told.
  std::optional<Vec3> LastPlace() const { return known_.empty() ? std::nullopt : std::optional(known_.back().state.board.offset); }

private:
  RiderState KnownAt(double clock) const;
  void Turn(const Placement& as, const Placement& before, double passed, Vec3 middle);
  struct Known {
    double clock;
    RiderState state;
    bool turns = false;  // left the snow, a rail or the air for another of them just then
  };
  std::vector<Known> known_;  // oldest first
  std::vector<BoneLinks> links_;  // the last few
  double delay_ = 0.1, behind_ = 0.0, late_ = 0.0, shownAt_ = -1e9, every_ = 0.05;
  Vec3 lastAt_{1e9f, 0, 0}, lastBody_{1e9f, 0, 0};  // where their board and their body were shown last
  Placement faces_;  // their body as it was shown last
  float lift_ = 0.0f;  // m, out of the snow
  RiderState shown_;
};

}  // namespace ssx::online
