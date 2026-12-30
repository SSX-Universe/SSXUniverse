#pragma once

#include "ssx/core/types.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <string>

// Boards by themselves, to be painted. A game has a few types of them, each with a shape that all of its riders' boards of
// that type share, and a picture for each board.
namespace ssx::online {

struct BoardType {
  std::string id;    // "<game>/board/<type>"
  std::string name;  // for the player, and in a mod's board.json
};

// What a rider stands on, without the rider: as it is modelled, lying along x with its top up, on a bone of its own. Empty if
// they have none.
Figure BoardOf(const Figure& rider);

// Turns a board (BoardOf) end for end: its nose is the other way for who rides goofy.
void TurnBoard(Figure& board);

// Puts another board (BoardOf) under a rider in place of theirs and its bindings, where that one's base is. `bone` is the one it goes along with,
// unless theirs goes by another.
// What else the figure can do with its own board, such as bend it, that one doesn't.
void StandOnBoard(Figure& rider, size_t bone, const Figure& board);

// Has a board stand there upright, to be looked at from both sides: `board` becomes two of it, the left one with its base
// to the camera and the right one with its top. `white` is the brightest that its textures get (Content::PaintWhite).
std::unique_ptr<Standing> StandBoard(Figure& board, u8 white);

}  // namespace ssx::online
