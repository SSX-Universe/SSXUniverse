#pragma once

#include "ssx/core/types.h"
#include "ssx/online/options.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online {

// A finished run of this machine's player, kept for the lobby's Leaderboard.
struct BestRun {
  std::string courseId, characterId;  // content ids
  EventKind kind = EventKind::Race;
  double time = 0.0;  // seconds
  u32 points = 0;
  bool operator==(const BestRun&) const = default;
};

// The best runs on each course, for each kind of event: a race by its time, a slopestyle by its points. Saved as text, one
// run a line; a damaged or hand-edited file loses the lines it can't read, never the rest.
class Records {
public:
  static constexpr size_t kKept = 10;  // for each course and kind

  bool Load(const std::string& path);  // false if there is no such file; what it holds is read either way
  bool Save() const;                   // to where it was loaded from
  void Read(std::string_view text);
  std::string Write() const;

  // Where it comes among those kept, from 0; nothing if it isn't good enough to be.
  std::optional<size_t> Add(const BestRun& run);
  u32 Changes() const { return changes_; }  // goes up with every run that is kept
  const std::vector<BestRun>& All() const { return runs_; }  // those of a course and kind together, best first
  // Best first.
  std::vector<BestRun> Best(std::string_view courseId, EventKind kind) const;

private:
  static bool Better(const BestRun& a, const BestRun& b);
  std::string path_;
  std::vector<BestRun> runs_;
  u32 changes_ = 0;
};

}  // namespace ssx::online
