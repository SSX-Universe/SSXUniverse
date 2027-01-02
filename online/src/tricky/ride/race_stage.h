#pragma once

#include "../../ea/modifiers.h"

// What SSX Tricky's own riding (the copies in this folder) rides on: for a race, the parts of the game it asks for (a cRace),
// with the online engine's course and the players' controllers behind them, and everybody who rides in it. This file is ours, and
// the only one outside this folder is to see.
//
// The copies reach all of it through one pointer, which every call here sets; they can only be used by one thread at a time.
#include "../own_course.h"
#include "../rider_model.h"
#include "rider_word.h"
#include "ssx/online/course_life.h"
#include "ssx/online/ground.h"
#include "ssx/online/options.h"
#include "ssx/online/route.h"
#include "ssx/online/style.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ssx::online::tricky {

struct StageRider {
  std::shared_ptr<const RiderJoints> joints;  // never null
  Vec3 start, direction;
  MovedBy by = MovedBy::Player;
};

struct StageRules {
  EventKind kind = EventKind::Race;
  float abilities = 0.0f;  // how much of what they can learn the players have, 0 to 1
  int difficulty = 1;      // how well computer riders do: 0 to 2
  u32 seed = 1;
  bool mirrored = false;  // EventRules::mirrored
  bool collides = true;   // RidersCollide
  bool levelBoards = true;  // a player's board is as good as the best that rider has of its kind; else as the game has it
  std::optional<double> seconds;  // how long the event lasts on another game's course, if it has a limit; the game's own have theirs
  bool plain = false;  // players have a computer rider's abilities, as in the game's demo races
  ea::Modifiers modifiers;
};

// A bank of the game's animations (ai/animbanks.h), which CheckBank has looked over for everybody in the race.
struct StageBank {
  int number = 0;
  std::span<const u8> data;
};
// Which of them somebody needs, and what a bank's file is called, without its ending.
std::vector<int> BanksFor(const RiderJoints& joints);
std::string BankFile(int bank);

// What the game's cameras go by: its files for the course (nothing for another game's), for every course, and its scripts, each
// from ReadyCameraFile. They are written into, so every race has its own.
inline constexpr size_t kShakeOffsets = 189;
struct StageCameras {
  std::vector<u8> course, common, scripts;
  std::vector<float> shakes;  // how far off a shaking one is, step by step (kShakeOffsets of them)
};

// Whether the game's code can pose somebody with these joints.
bool CanRide(const RiderJoints& joints);

// The riders' trick books (DATA/TUTORIAL/TRICKDEF.DAT), once before anybody rides. False if this can't be them.
bool ReadTrickBooks(std::span<const u8> file);

// From each point of a line to the next, in the measure that the line's marks go by (RouteLine::along). Another game's may be
// on the level, and `way` is longer than 1 then.
struct RouteStep {
  Vec3 way;
  float length = 0.0f;
};
std::vector<RouteStep> StepsOf(const RouteLine& line);

// What of the game's own controller (its PAD_ bits) a player holds.
int PadButtons(const RideInput& in);

// How long a showoff on one of the game's courses lasts to begin with (tVenueRecord).
std::optional<double> ShowoffSeconds(int venue);

// What the game writes down of a rider at each step of a race (its test option record_ride; games/tricky/port/game/tick.cpp has
// the columns), in its own units.
struct RideLine {
  int tick = 0, rider = 0, motion = 0, control = 0, surface = 0, fakie = 0, goofy = 0;
  Vec3 place, front, up, velocity, normal, dampNormal, slip, dig;
  std::array<float, 4> turn{};  // x y z w
  Vec3 lean, crouch, brake;     // value, speed, target
  float boostWarp = 0, timeWarp = 1, speedBoost = 0, trickBoost = 0, boost = 0, snow = 0;
  float knee = 0, topSpeed = 0, spin = 0, flip = 0, leaning = 0, height = 0, launch = 0;
  float heading = 0, path = 0, left = 0;
  int commandFor = 0;
  u32 command = 0;
};

class RaceStage {
public:
  // `own`: null for another game's course. `buttons`: the install's BTNMAP0.DAT, or empty for the game's usual ones. All but
  // the banks' data have to outlive it.
  RaceStage(const Ground& ground, const CourseRoute& route, std::optional<OwnCourse> own, std::span<const StageRider> riders, std::span<const StageBank> banks, StageCameras cameras, const std::string& buttons, const StageRules& rules);
  ~RaceStage();
  RaceStage(const RaceStage&) = delete;
  RaceStage& operator=(const RaceStage&) = delete;

  // Another layout of the controls for whoever plays here, from a file like the first. One that can't be read changes nothing.
  void SetButtons(const std::string& buttons);

  size_t Count() const;
  void Step(std::span<const RideInput> inputs);
  void Meet(CourseLife* life);
  void Take(const LifeGift& gift);
  void SetOff(size_t rider, Vec3 place, Vec3 direction);  // Riders::SetOff
  void Correct(size_t rider, const Correction& to);       // Riders::Correct
  void TakeOver(size_t rider, const TakenOver& from);     // Riders::TakeOver
  // For one whom another machine moves: where they are, and what else it says of them.
  void Place(size_t rider, const RiderState* state, const RiderWord* word);
  RiderWord Word(size_t rider) const;  // what to say of one who is moved here, after a step
  bool Here(size_t rider) const;       // moved by this machine
  // Punches that this machine's riders gave others' in the last step, and one that one of them gets.
  struct Hit {
    size_t from = 0, to = 0;
    float impulse = 0.0f;  // cm/s
    Vec3 way;
  };
  std::vector<Hit> TakeHits();
  void Punched(const Hit& hit);
  void Show(size_t rider, RiderState& state);         // as they are after a step
  // Whom the camera shows: 0 the first player as they play, others as the game's replays do.
  // Of the player who is that rider; somebody else has no camera.
  static constexpr size_t kMostPlayers = 4;  // of this machine
  void Watch(size_t rider, size_t player);
  void NextCamera(size_t player);
  const char* CameraName(size_t player) const;
  online::Riders::Motors Rumble(size_t player) const;  // of their controller
  bool View(size_t player, CameraView& view) const;  // false while there is nothing to see

  // To hold the riding against the game's: a rider does what a command of the game says, rather than their controller; is put into
  // the state that was written down; and what would be written down of them.
  void Follow(size_t rider, std::optional<u32> command);
  void Put(size_t rider, const RideLine& line);
  RideLine Line(size_t rider) const;

  struct Set;

private:
  std::unique_ptr<Set> set_;
};

}  // namespace ssx::online::tricky
