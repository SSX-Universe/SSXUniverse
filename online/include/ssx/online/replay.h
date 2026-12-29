#pragma once

#include "ssx/online/ghost.h"
#include "ssx/online/tape.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ssx::online {

// How it ended for somebody, for a list of replays.
struct ReplayResult {
  std::string name, characterId;
  bool me = false, left = false, out = false;
  std::optional<double> time;
  u32 points = 0;
};

// A party's race as this player had it: what they held at each step, as in a ghost, and what was heard of the others. The run in
// here is no ghost by itself, as the others can get in its way.
struct Replay {
  Ghost run;  // also beyond the finish; its time is 0 if they didn't get there
  Tape tape;
  std::vector<ReplayResult> results;  // best first
};

// What a list of replays needs to know, which is at the start of the file.
struct ReplayInfo {
  std::string gameId, courseId, characterId;
  EventKind kind = EventKind::Race;
  bool mirrored = false;
  i64 when = 0;  // Unix time
  RideVersions riding;
  std::vector<ReplayResult> results;
};

inline constexpr size_t kLongestReplay = 48u << 20;  // bytes; a race that gets longer isn't kept
inline constexpr size_t kReplayInfo = 8192;          // as many bytes of a file as ReadReplayInfo can need

std::vector<u8> WriteReplay(const Replay& replay);
// From a file that may be anybody's: false (with `error`) for one that is damaged or makes no sense.
bool ReadReplay(std::span<const u8> file, Replay& out, std::string* error);
bool ReadReplayInfo(std::span<const u8> start, ReplayInfo& out);

}  // namespace ssx::online
