#pragma once

#include "ssx/core/types.h"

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
    // 0 for themself; and the next of the game's cameras. Took: from this step on this machine moved the computer riders still on their
    // way, as who did it before was gone.
    enum class Kind : u8 { Word, Links, Done, Blow, Out, Left, Watch, Camera, Took, Count };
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

}  // namespace ssx::online
