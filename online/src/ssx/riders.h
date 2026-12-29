#pragma once

// SSX (2000)'s riders from the player's install: who they are, what they can wear and ride, and their figures. What the game
// keeps of them in its program (main/gamedata) is read from the player's own (SLUS_200.95).
#include "../more_boards.h"
#include "../outfit_paint.h"
#include "rider_model.h"
#include "ssx/online/dressing_room.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online::ssx1 {

inline constexpr int kSuits = 4, kBoards = 11, kStats = 4;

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

// What the game knows about a rider (tRiderDef, tBoardInfo, tOutfitDef).
struct RiderFacts {
  int id = 0;        // tGameRider
  std::string key;   // as their files are called
  std::string name;  // for the player
  float size = 1.0f;
  bool goofy = false;
  std::string body, head;  // the files of the parts, if they are shared with others; such riders have no finer ones
  std::vector<std::string> suits;  // kSuits, or one
  struct Board {
    std::string name;
    BoardKind kind = kBoardFreestyle;
    std::array<int, kStats> more{};  // what it adds to each of the rider's
  };
  std::vector<Board> boards;  // kBoards, or one
  std::array<int, kStats> stats{};  // edging, speed, stability and tricks, at their most
  int Has(size_t stat, float abilities) const { return begins[stat] + static_cast<int>(std::clamp(abilities, 0.0f, 1.0f) * static_cast<float>(stats[stat] - begins[stat]) + 0.5f); }  // with that share of what there is to win
  std::array<int, kStats> begins{};  // and as a new player's rider has them
  int blood = 7;  // tBloodType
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

// How a rider's own screen shows them (kCharCustomCameras, kRiderPreviews).
struct RiderPreview {
  float yaw = 0.28f, pitch = 0.06f;  // of the camera, to the right and down
  float boardX = 2.0f, boardZ = 80.0f;  // cm: the board beside them
  float arrows = 110.0f;  // how far apart the arrows on both sides of them are
};
// For any of the game's riders: those whom it never shows there have that of who is built like them.
RiderPreview PreviewOf(const std::string& filesDir, int rider);

// A board of one kind (tBoardKind) by itself (Content::LoadBoard).
bool LoadBoard(const std::string& filesDir, int kind, const online::Painting& painting, online::Figure& out, std::string* error);

// They stand there (standing.h), as LoadRider gave them.
std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& character, std::string* error);

inline constexpr i32 kSuitList = 100, kBoardList = 200, kModSuits = 1000;  // the wardrobe's lists, and the mods' outfits, after none of them, which is kModSuits - 1
std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error, std::span<const online::ModOutfit> mods = {},
                                               std::span<const online::ModBoard> boards = {}, std::vector<online::BoardGame> games = {});
// Whether a list of it is one of boards.
inline bool ListsBoards(i32 list) { return list == kBoardList || online::MoreBoards::Has(list); }


// The game's own screen for it (dressing.cpp).
std::unique_ptr<online::DressingRoom> OpenDressingRoom(const std::string& filesDir, std::string_view key, std::string* error);

}  // namespace ssx::online::ssx1
