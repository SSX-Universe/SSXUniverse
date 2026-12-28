#pragma once

#include "ssx/online/content.h"
#include "ssx/online/outfit.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// More boards (docs/plans/online-boards.md): a rider on another rider's board, or on a mod's. It brings its looks and its type;
// its stats are those of the rider's own best board of that type. For the games whose riders have boards of their own of a few types.
namespace ssx::online {

// Such a board, as the end of an outfit's text: "@<rider>/<number from 1 on>", or "@<type>:<id>" for a mod's. The type stands
// there so that everybody agrees on the ride, whether they have the mod or not.
struct OtherBoard {
  std::string rider;  // whose it is, by the key of their files
  int number = 0;     // from 0 on
  int type = -1;      // a mod's: which of the game's
  std::string mod;    // and its id

  bool None() const { return rider.empty() && mod.empty(); }
  bool operator==(const OtherBoard&) const = default;
};

// A game's types in its own order, each as it is called in a BoardType::id and for the player.
using BoardTypeNames = std::span<const std::pair<const char*, const char*>>;

// Cuts it off a text. None if there is nothing that makes sense, which leaves them their own board.
OtherBoard CutOtherBoard(std::string_view& text, BoardTypeNames types);
std::string OtherBoardText(const OtherBoard& board, BoardTypeNames types);

// The boards of one rider.
struct RiderBoards {
  struct Board {
    std::string name;
    int type = 0;
    int worth = 0;  // all that it adds to their stats
  };
  std::string key, name;
  std::vector<Board> boards;
};

// Which of the rider's own is as good as one of this type: their best of it, or their best of all if they have none.
int BoardLike(const RiderBoards& own, int type);

// What somebody rides.
struct RiddenBoard {
  int stats = 0;  // which of their own it is as good as
  int type = 0;
  std::string rider;  // whose picture it has, and which of theirs
  int number = 0;
  const ModBoard* mod = nullptr;  // over that picture
};
// `own`: the number of their own board, which they ride if `other` isn't there. `all`: every rider of the game who has boards.
RiddenBoard FindBoard(const RiderBoards& rider, int own, const OtherBoard& other, std::span<const RiderBoards> all, std::span<const ModBoard> mods);

// The lists of a wardrobe for them. Theirs are the ids from kMoreBoards up to kMoreBoardsEnd, and from kModBoards on.
inline constexpr i32 kMoreBoards = 300, kMoreBoardsEnd = 1000, kModBoards = 100000;
class MoreBoards {
public:
  // `rider`: who chooses. `types` have to outlive this.
  MoreBoards(std::string rider, std::vector<RiderBoards> all, std::span<const ModBoard> mods, BoardTypeNames types);

  // The entry for them at the end of the rider's own boards.
  Wardrobe::Entry Way() const { return {.id = kMoreBoards, .name = "More boards", .opens = true}; }
  // And the one that they ride, to stand there before it. None if it is their own.
  std::optional<Wardrobe::Entry> Ridden(const OtherBoard& other) const;
  // Whether a list is one of these, and whether there is a board to be chosen in it.
  static bool Has(i32 list) { return (list >= kMoreBoards && list < kMoreBoardsEnd) || list >= kModBoards; }
  // `own`, `other`: what they ride. Empty for a list that isn't one of these.
  std::vector<Wardrobe::Entry> List(i32 id, int own, const OtherBoard& other) const;
  // Takes what was pressed. False if it was nothing of these, or is ridden already.
  bool Press(i32 id, int& own, OtherBoard& other) const;
  // One that is there, or none.
  OtherBoard Checked(const OtherBoard& other) const;
  const std::vector<RiderBoards>& All() const { return all_; }
  const std::vector<ModBoard>& Mods() const { return mods_; }

private:
  std::string rider_;
  std::vector<RiderBoards> all_;
  std::vector<ModBoard> mods_;
  BoardTypeNames types_;
};

}  // namespace ssx::online
