#pragma once

#include "ssx/online/options.h"
#include "ssx/online/style.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online {

// What a controller holds in the fineness that a ghost keeps it in. Every player's input goes through this before it is ridden
// by, so that the ghost gets the very same.
RideInput Quantised(RideInput input);

// Which riding a run is of. Each game has a number that goes up whenever its riding or its courses change so that runs from
// before go another way: that of the game that was played, and that of the course's.
struct RideVersions {
  u32 game = 1, course = 1;
  bool operator==(const RideVersions&) const = default;
};

// A run against more than this many others, players or computer riders, is neither a ghost nor on a leaderboard (the owner's decision).
constexpr size_t kMostOpponentsKept = 6;

// A finished run, kept as what its player held at each step: riding by that again from the same start is the same run, as riders
// move in steps of a fixed length and chance comes from a seed. It holds content ids and no game data.
struct Ghost {
  std::string gameId;  // the game it was played as
  std::string courseId, characterId, outfit;
  std::vector<std::string> opponents;  // the characters of the computer riders, who can get in the way
  EventRules rules;
  u32 stepsPerSecond = 60;
  double time = 0.0;  // at the finish, in seconds
  u32 points = 0;
  i64 when = 0;       // Unix time
  std::string player;  // what they call themselves, in one that is handed to others; empty if it isn't said
  RideVersions riding;
  // Of a run in a party. The others aren't in the file, so ridden again without them it goes another way from where one of them
  // got in the way. `opponents` says who they were, players and computer riders.
  struct InParty {
    double startedAt = 0.0;  // the race's clock at the first step, which may come late in the countdown
    u32 place = 0;           // at the start, from 0
    bool operator==(const InParty&) const = default;
  };
  std::optional<InParty> party;
  std::string madeBy;  // the version of the program it was ridden in; empty in files from before that was kept
  std::vector<std::pair<u32, std::string>> layouts;  // Riders::SetControlLayout, from which step on; the first from 0

  std::vector<RideInput> inputs;  // of every step from the first of the countdown; what isn't the controller's isn't kept

  // Where the rider was after every kMarkEvery-th step. A replay that isn't there has gone another way, as it does once the riding
  // was changed, and then this still says how the run went.
  static constexpr u32 kMarkEvery = 6;
  std::vector<Placement> marks;

  // The rest of how they were then, beside each mark: only to find out what became otherwise in a replay that goes another way.
  struct Condition {
    enum : u8 { kInAir = 1, kFallen = 2, kOnRail = 4, kPutBack = 8, kAll = 15 };
    Vec3 velocity;   // m/s
    u8 is = 0;       // kInAir and so on
    u32 points = 0;
    u32 doing = 0;   // RiderState::doing
    u16 others = 0;  // the sums of all other riders, in one
    bool operator==(const Condition&) const = default;
  };
  static Condition ConditionOf(const RiderState& after, u16 others);
  // Of where somebody is, how fast and in what condition, to the last bit.
  static u16 SumOf(const RiderState& after, u16 before = 0);
  std::vector<Condition> conditions;  // none in files from before they were kept, as with `sums`
  std::vector<u16> sums;              // after every step

  // After each step, with what was held for it. `others` is SumOf the other riders, each going on from the one before.
  void Note(const RideInput& input, const RiderState& after, u16 others = 0);
  // For a replay's step: nothing is held once the run is over.
  RideInput InputAt(size_t step) const { return step < inputs.size() ? inputs[step] : RideInput{}; }
  const std::string& LayoutAt(size_t step) const;
  // How far a replay is from it after a step, in metres; nothing where there is no mark.
  std::optional<float> Apart(size_t step, const RiderState& after) const;
  // Where the rider was after a step, how fast and in what condition: worked out between the marks. Nothing once the run is over.
  std::optional<RiderState> At(size_t step) const;
};

// Where a replay stops being the run it was: the very step, and how the two differ at the next mark. It is told of every step of
// the replay in order.
class GhostCheck {
public:
  struct Difference {
    size_t step = 0;  // of the mark
    Placement was, is;
    Ghost::Condition wasIn, isIn;
  };
  void Step(const Ghost& run, size_t step, const RiderState& after, u16 others);
  std::optional<size_t> Parted() const { return parted_; }              // the first step after which the rider isn't the same
  std::optional<size_t> OthersParted() const { return othersParted_; }  // and the first mark at which somebody else isn't
  // From just before the rider parted, the first few.
  const std::vector<Difference>& Differences() const { return differences_; }

private:
  static constexpr size_t kMost = 20;
  std::optional<size_t> parted_, othersParted_;
  std::vector<Difference> differences_;
};

// How a ghost's rider moved, to be shown beside a race: what is to be seen of them after each step.
class GhostTrack {
public:
  // More steps than this (15 minutes) and only every second one is kept, then every fourth, so that no file can ask for more
  // memory than a long run needs.
  static constexpr size_t kMost = 15 * 60 * 60;
  // After each step of the run, in order.
  void Keep(const RiderState& after);
  // After so many steps, which may lie between two; null past the end.
  std::optional<RiderState> At(double step) const;
  size_t Steps() const { return steps_; }

private:
  u32 every_ = 1;  // steps from one state to the next
  size_t steps_ = 0;
  // What is seen of a ghost; a whole RiderState for each step of a long run would take far more memory.
  struct Pose {
    std::vector<Placement> bones;
    decltype(RiderState::shapes) shapes;
    Placement board;
    decltype(RiderState::seen) seen = 1.0f;
  };
  std::vector<Pose> poses_;
};

inline constexpr size_t kLongestGhost = 60 * 60 * 60;  // steps; longer runs aren't kept

std::vector<u8> WriteGhost(const Ghost& ghost);
// From a file that may be anybody's: false (with `error`) for one that is damaged or makes no sense.
bool ReadGhost(std::span<const u8> file, Ghost& out, std::string* error);

// For lists, from the start of such a file: Ghost::madeBy, empty if it isn't said or can't be read.
std::string GhostMadeBy(std::span<const u8> start);
inline constexpr size_t kGhostStart = 8192;  // as many bytes as it is usually in
// Which version that names, for players to read: "0.0.3" of "0.0.3 (2d7d699)". Empty if it names none.
std::string VersionNumber(std::string_view madeBy);

}  // namespace ssx::online
