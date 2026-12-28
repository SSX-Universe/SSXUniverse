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
// its stats are those of the rider's own best board of that type. Another game's can be ridden too, and brings its type
// where both games have it; otherwise it only looks different from their own.
namespace ssx::online {

// Such a board, as the end of an outfit's text: "@<rider>/<number from 1 on>", "@<type>:<id>" for a mod's, or
// "@<type>=<game>/<rider>/<which>" for another game's, there maybe without a type. The type stands there so that everybody agrees on
// the ride, whether they have the mod or that game or not.
struct OtherBoard {
  std::string rider;  // whose it is, by the key of their files
  int number = 0;     // from 0 on
  int type = -1;      // a mod's or another game's: which of this game's; -1 for that of their own board
  std::string mod;    // a mod's: its id
  std::string guest;  // another game's: Character::otherBoard

  bool None() const { return rider.empty() && mod.empty() && guest.empty(); }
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

// A game's boards as others can have them (Content::Boards), and which one of them an id means: whose, and the number from 0 on.
std::vector<RidersBoards> BoardsForOthers(std::span<const RiderBoards> all, BoardTypeNames types);
std::optional<std::pair<std::string_view, int>> BoardFor(std::string_view id);
// The boards that mods have for it, listed after its riders; their ids are "<type>:<mod's>". Nothing if there are none.
std::optional<RidersBoards> ModBoardsForOthers(std::span<const ModBoard> mods, std::span<const BoardType> types);

// The lists of a wardrobe for them. Theirs are the ids from kMoreBoards on: up to kMoreBoardsEnd the game's own, then mods', then other games'.
inline constexpr i32 kMoreBoards = 200000, kMoreBoardsEnd = 200700, kModBoards = 300000, kGameBoards = 1000000;
class MoreBoards {
public:
  // `rider`: who chooses, of `game`. `all`, `mods`: that one's boards. `types` have to outlive this. `games`: all there are to
  // choose from, in the order in which they are listed; `game` has its place among them. A game whose own boards aren't
  // chosen in this way leaves `game` empty, and is one like the others.
  MoreBoards(std::string rider, std::string_view game, std::vector<RiderBoards> all, std::span<const ModBoard> mods, BoardTypeNames types, std::vector<BoardGame> games);

  bool Any() const { return !games_.empty(); }

  // The entry for them at the end of the rider's own boards.
  Wardrobe::Entry Way() const { return {.id = kMoreBoards, .name = "More boards", .opens = true}; }
  // And the one that they ride, to stand there before it. None if it is their own.
  std::optional<Wardrobe::Entry> Ridden(const OtherBoard& other) const;
  // Whether a list is one of these, and whether there is a board to be chosen in it.
  static bool Has(i32 list) { return list >= kMoreBoards; }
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
  struct Game {
    BoardGame of;
    bool own = false;  // `all_` and `mods_`
    mutable std::optional<std::vector<RidersBoards>> boards;  // once they were asked for
    const std::vector<RidersBoards>& Boards() const;
  };
  int TypeOf(std::string_view type) const;  // -1 if this game hasn't it
  std::vector<Game> games_;
};

}  // namespace ssx::online
