#pragma once

// SSX Tricky's riders from the player's install: who they are, what they can wear and ride, and their figures. What the game
// keeps of them in its program (main/riderstats) is read from the player's own (SLUS_203.26).
#include "rider_model.h"
#include "ssx/core/image.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace ssx::online::tricky {

inline constexpr int kSuits = 7, kBoards = 12;  // kNumOutfits, kNumBoards

// What a rider has on. As a text, "suit-board" from 1 on, such as "3-7"; empty for the first of both.
struct Outfit {
  int suit = 0, board = 0;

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
  };
  std::array<Board, kBoards> boards;
};
// By the key, such as "zoe"; nothing if the game has no such rider. Without the program's tables they have plain names.
std::optional<RiderFacts> FactsOf(const std::string& filesDir, std::string_view key);

// False (with `error`) if there is no such rider or a file can't be read. An outfit that can't be read gives the usual one.
bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view outfit, online::Character& out, std::string* error);

// They stand there (standing.h), as LoadRider gave them.
std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& character, std::string* error);

inline constexpr i32 kSuitList = 100, kBoardList = 200;  // the wardrobe's lists
std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error);

}  // namespace ssx::online::tricky
