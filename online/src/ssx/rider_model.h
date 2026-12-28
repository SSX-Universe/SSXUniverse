#pragma once

// A rider of SSX (2000): the parts of their body, head and board, joined into one figure on one skeleton. From the decomp's
// animation/boardermodel.cpp (parts, bones, materials, blended matrices) and animation/riderload.cpp (which parts there are
// and in which order their matrices lie), and from the port's game/graphics_char.cpp, which reads the console's packets
// (games/ssx/port). SSX Tricky's (../tricky/rider_model.h) grew out of it, but keeps its files another way.
#include "ssx/core/types.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/figure.h"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ssx::online::ssx1 {

// tModelPartId, and tBoardKind.
enum RiderPartId : u8 { kPartBody = 0, kPartBoard = 1, kPartHead = 2 };
enum BoardKind : int { kBoardBX = 0, kBoardFreestyle = 1, kBoardAlpine = 2 };

// The rider as the game's animations know them: kept with the character for whoever plays those.
class RiderParts final : public online::Moves {
public:
  struct Spot {  // a place on a part that something is done with (tHotSpot), in the game's units
    Vec3 place;
    i32 bone = 0;
  };
  struct Part {
    u8 id = 0;  // tModelPartId
    size_t firstBone = 0;
    std::vector<Vec3> at;      // where each bone is on what it hangs on, in the game's units (tModelBone::Position)
    std::vector<i32> parents;  // of each bone, among all of them; -1 for none
    std::vector<Spot> spots;   // the board's first two are where the feet stand
    bool placed = false;       // the animations say where the bones are too (cBoarderModelPart::IsBlended)
  };
  const char* GameId() const override { return "ssx"; }

  int rider = -1;  // tGameRider
  int rides = 0;   // which of their boards it is as good as; `kind` is how it rides, which another rider's board can have otherwise
  BoardKind kind = kBoardFreestyle;
  bool goofy = false;
  float size = 1.0f;
  std::shared_ptr<const online::Figure> finer;  // as the game's menus have them, without the hat they race in
  std::vector<Part> parts;  // in the order in which the game keeps their matrices
  size_t bones = 0, head = 0, board = 0;
};

// The placement of a bone on what it hangs on, from its position (in the game's units) and angles (setFrameMatrix).
online::Placement BonePlace(online::Vec3 at, online::Vec3 angles);

// One part of a rider at each distance, from near to farther away: a model in one of the game's files (.mpf), unpacked.
struct PartModels {
  std::array<std::span<const u8>, 4> files;
  std::array<std::string, 4> names;  // as the game has them; empty if there is none
  bool placed = false;               // RiderParts::Part::placed
};

// Puts them together: figure, simpler, the body's bones, and as `parts` what the game's animations need. The parts have to be
// in the game's order (cAsyncBdrLoad::buildBoarder). False without the bones people have, or if a file is damaged.
bool BuildRider(std::span<const PartModels> models, std::span<const games::common::ShapeImage> textures, online::Character& out, RiderParts& parts, std::string* error);

}  // namespace ssx::online::ssx1
