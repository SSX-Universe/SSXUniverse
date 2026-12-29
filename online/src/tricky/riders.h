#pragma once

// SSX Tricky's riders from the player's install: who they are, what they can wear and ride, and their figures. What the game
// keeps of them in its program (main/riderstats) is read from the player's own (SLUS_203.26).
#include "../more_boards.h"
#include "../outfit_paint.h"
#include "rider_model.h"
#include "ssx/core/image.h"
#include "ssx/online/dressing_room.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online::tricky {

inline constexpr int kSuits = 7, kBoards = 12, kStats = 4;  // kNumOutfits, kNumBoards, kNumStats

inline constexpr std::pair<const char*, const char*> kBoardTypes[] = {{"bx", "BX"}, {"freestyle", "Freestyle"}, {"alpine", "Alpine"}};  // tBoardKind

// What a rider has on. As a text, "suit-board" from 1 on, such as "3-7"; empty for the first of both.
struct Outfit {
  int suit = 0, board = 0;
  online::OtherBoard other = {};  // over their own board, which they have again without it ("3-7@eddie/3")
  std::string mod = {};  // the id of a mod's outfit over the suit ("3-7+<id>"), or empty

  static std::optional<Outfit> Read(std::string_view text);
  std::string Text() const;
  bool operator==(const Outfit&) const = default;
};

// What the game knows about a rider (tRiderRecord, tBoardInfo, tFE3DOutfit).
struct RiderFacts {
  enum Kind : int { BX, Freestyle, Alpine };  // tBoardKind
  int id = 0;
  std::string key;   // as their files are called
  std::string name;  // for the player
  float size = 1.0f;
  bool goofy = false;
  std::array<std::string, kSuits> suits;
  struct Board {
    std::string name;
    Kind kind = Freestyle;
    std::array<int, kStats> more{};  // what it adds to each of the rider's
  };
  std::array<Board, kBoards> boards;
  // Edging, speed, stability and tricks as the game's menus show them: at the beginning, and the most they can become.
  std::array<int, kStats> stats{}, most{};
  int Has(size_t stat, float abilities) const;  // with that share of what there is to learn, as cGameData::setupEntry gives it to them
  // The character that a cheat brings has one outfit and one board, and is otherwise `id`, whom he stands in for.
  bool cheat = false;
};
// By the key, such as "zoe"; nothing if the game has no such rider. Without the program's tables they have plain names.
std::optional<RiderFacts> FactsOf(const std::string& filesDir, std::string_view key);
online::RiderBoards BoardsOf(const RiderFacts& facts);
// Of every rider who can have others' boards ridden: those with a table of their own.
std::vector<online::RiderBoards> EveryonesBoards(const std::string& filesDir);

// False (with `error`) if there is no such rider or a file can't be read. An outfit that can't be read gives the usual one.
// `painting`: with some of their pictures changed (Content::LoadPainted).
bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view outfit, online::Character& out, std::string* error, const online::Painting* painting = nullptr,
               std::span<const online::ModOutfit> mods = {}, std::span<const online::ModBoard> boards = {});

// A board of one kind (tBoardKind) by itself (Content::LoadBoard).
bool LoadBoard(const std::string& filesDir, int kind, const online::Painting& painting, online::Figure& out, std::string* error);

// They stand there (standing.h), as LoadRider gave them.
std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& character, std::string* error);

// Their place in the game's menus (dressing.cpp).
std::unique_ptr<online::DressingRoom> OpenDressingRoom(const std::string& filesDir, std::string_view key, std::string* error);

inline constexpr i32 kSuitList = 100, kBoardList = 200, kModSuits = 1000;  // the wardrobe's lists, and the mods' outfits, after none of them, which is kModSuits - 1
std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error, std::span<const online::ModOutfit> mods = {},
                                               std::span<const online::ModBoard> boards = {}, std::vector<online::BoardGame> games = {});
// Whether a list of it is one of boards.
inline bool ListsBoards(i32 list) { return list == kBoardList || online::MoreBoards::Has(list); }

}  // namespace ssx::online::tricky
