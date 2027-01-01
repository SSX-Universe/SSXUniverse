#pragma once

#include "ssx/core/types.h"
#include "ssx/online/ghost.h"
#include "ssx/online/options.h"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online {

// A finished run of this machine's player, kept for the leaderboards.
struct BestRun {
  std::string courseId, characterId;  // content ids
  EventKind kind = EventKind::Race;
  double time = 0.0;  // seconds
  u32 points = 0;
  std::string gameId = {};  // the game it was played as: each rides in its own way, so their runs aren't held against each other
  i64 when = 0;             // Unix time; 0 if it isn't known
  bool mirrored = false;    // on the course left for right, which is a board of its own
  RideVersions riding = {};  // those from before that was noted are of the first
  bool operator==(const BestRun&) const = default;
};

// What the ghost of a run that is kept is called, in a folder of ghosts.
std::string GhostFileName(const BestRun& run);

// The best runs on each course, for each kind of event and game that was played: a race by its time, a slopestyle by its points. A freeride has none.
// Saved as text, one
// run a line; a damaged or hand-edited file loses the lines it can't read, never the rest.
class Records {
public:
  static constexpr size_t kKept = 10;  // for each course, kind and game

  // `before`: the game that runs were played as which were saved before that was noted, unless course and rider are both of
  // another one.
  explicit Records(std::string before = {}) : before_(std::move(before)) {}
  bool Load(const std::string& path);  // false if there is no such file; what it holds is read either way
  bool Save() const;                   // to where it was loaded from
  void Read(std::string_view text);
  std::string Write() const;

  // Where it comes on its board, from 0; nothing if it isn't good enough to be.
  std::optional<size_t> Add(const BestRun& run);
  // Takes one away, by the name of its ghost. False if there is none.
  bool Remove(std::string_view ghostName);
  static bool Better(const BestRun& a, const BestRun& b);  // of two of the same course, kind and game
  u32 Changes() const { return changes_; }  // goes up with every run that is kept
  const std::vector<BestRun>& All() const { return runs_; }  // those of a course, board (BoardOf) and game together, best first
  // Those on that kind's board, best first.
  std::vector<BestRun> Best(std::string_view courseId, EventKind kind, std::string_view gameId, bool mirrored = false) const;

private:
  std::string before_;
  std::string path_;
  std::vector<BestRun> runs_;
  u32 changes_ = 0;
};

}  // namespace ssx::online
