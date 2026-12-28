#pragma once

// A rider of SSX Tricky: the parts of their body, head and board, joined into one figure on one skeleton. From the decomp's
// animation/boardermodel.cpp (parts, joints, materials, blended matrices) and animation/bdrload_data.inc (which parts there
// are), and from the port's game/graphics_char.cpp, which reads the console's packets (games/tricky/port).
#include "ssx/core/types.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/figure.h"

#include <array>
#include <span>
#include <string>
#include <vector>

namespace ssx::online::tricky {

// The rider as the game's animations know them (tAnimJoint): kept with the character for whoever plays those.
class RiderJoints final : public online::Moves {
public:
  static constexpr size_t kJointBytes = 0x54;
  struct Spot {  // a place on a part that something is done with (tModelHotSpot), in the game's units
    Vec3 place;
    i32 joint = 0;
  };
  struct Part {
    u8 id = 0;  // tModelPartId
    size_t firstBone = 0, firstShape = 0, shapes = 0;
    std::vector<std::array<u8, kJointBytes>> joints;
    std::vector<i32> parents;  // of each joint, among all bones; -1 for none
    std::vector<Spot> spots;   // the board's first two are where the feet stand
  };
  struct Clip {
    int id = 0, frames = 0;
  };
  const char* GameId() const override { return "tricky"; }

  int rider = -1;  // tRiderId
  int rides = 0;   // which of their boards it is as good as
  int kind = 1;    // tBoardKind: how it rides, which another rider's board can have otherwise
  bool cheat = false;  // as cRosterFiller::setupPlayer has the character of the cheat: full abilities, and no words
  bool goofy = false;
  float size = 1.0f;
  std::vector<Part> parts;
  size_t bones = 0, shapes = 0, head = 0, board = 0;
  std::vector<Clip> clips;
};

// The placement of a joint in what it hangs on, from its position (cm) and angles as the game has them (setFrameMatrix).
online::Placement JointPlace(online::Vec3 at, online::Vec3 angles);

// Models in one of the game's files (.mpf), unpacked.
struct ModelFile {
  std::span<const u8> data;
  // The names of those to use, from near and from farther away twice; as the game has them, in any case of letters.
  std::array<std::vector<std::string>, 3> names;
};

// What riders shine with.
struct Shine {
  std::span<const games::common::ShapeImage> maps;  // the course's (DATA/TEXTURES/SPECMAP.SSH)
  const games::common::ShapeImage* all = nullptr;   // for one who shines all over
};

// Puts them together: figure, simpler, the body's bones and as `joints` what the game's animations need. False without the bones people have, or if a file is damaged.
bool BuildRider(std::span<const ModelFile> models, std::span<const games::common::ShapeImage> textures, const Shine& shine, online::Character& out, RiderJoints& joints, std::string* error);

}  // namespace ssx::online::tricky
