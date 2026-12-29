#pragma once

#include "ssx/online/ghost.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ssx::online {

// What came over the network of a party's race, with the step of the ride at which this machine heard of it: given it again at
// the same steps, a Party (Party::Replay) says the same of everybody as it did then, to the last bit.
struct Tape {
  struct Rider {
    u8 id = 0;  // net::PlayerId
    std::string name, characterId, outfit;
    bool computer = false;
    bool hosted = false;  // a computer rider whom this machine moved, and so the replay does too
  };
  std::vector<Rider> riders;  // everybody but this player, in the order in which the ride had them
  u8 me = 0;
  bool host = false;          // this machine was the party's
  u16 toFinish = 60;          // PartyRoom::toFinish
  double startedAt = 0.0;     // the race's clock at the first step

  struct Heard {
    // Word: where a rider is, as it was sent. Links: BoneLinks. Done: somebody finished. Blow: somebody was hit. Out: they left the race.
    // Left: the party as well. Watch and Camera are this player's: whom they looked at after their finish, by the place in `riders` and one more,
    // 0 for themself; and the next of the game's cameras.
    enum class Kind : u8 { Word, Links, Done, Blow, Out, Left, Watch, Camera, Count };
    Kind kind = Kind::Word;
    u32 step = 0;
    u8 who = 0, to = 0;      // `to` is of a blow
    double clock = 0.0;      // a word's race time, or that of a finish
    double now = 0.0;        // the race's clock here as a word came
    float left = 0.0f;       // m, with a word
    u32 points = 0;
    std::vector<u8> data;
  };
  std::vector<Heard> heard;  // in the order it came
};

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
