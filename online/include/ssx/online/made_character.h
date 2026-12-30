#pragma once

#include "ssx/online/content.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Characters that a player makes from pieces of the games' own (docs/plans/character-creator.md). One is only a recipe: whose
// pieces, and how the body is built. Every machine puts them together from its own installs, so nothing of a game is ever sent.
namespace ssx::online {

inline constexpr std::array<const char*, kRegions> kRegionKeys{"head", "top", "hands", "legs", "feet"};

struct Recipe {
  struct From {
    std::string id;      // a character of a game's (Content::LoadCharacter)
    std::string outfit;  // and what they wear
    bool operator==(const From&) const = default;
  };
  From base;  // whose skeleton, board and stance they have
  std::array<From, kRegions> regions;  // with an empty id: the base's
  // In percent of the base's.
  struct Build {
    int height = 100, heft = 100, shoulders = 100, head = 100, arms = 100, legs = 100;
    bool operator==(const Build&) const = default;
  };
  Build build;
  bool operator==(const Recipe&) const = default;

  const From& Of(Region region) const { return regions[static_cast<size_t>(region)].id.empty() ? base : regions[static_cast<size_t>(region)]; }
};
// How far each part of a build can go: enough to be seen, and little enough for the games' animations to still fit.
struct BuildLimit {
  const char* key;
  int Recipe::Build::* value;
  int least, most;
};
inline constexpr BuildLimit kBuildLimits[] = {{"height", &Recipe::Build::height, 85, 115},      {"heft", &Recipe::Build::heft, 80, 130}, {"shoulders", &Recipe::Build::shoulders, 85, 120},
                                              {"headsize", &Recipe::Build::head, 80, 140}, {"armlength", &Recipe::Build::arms, 88, 112}, {"leglength", &Recipe::Build::legs, 88, 112}};

// As a text that is a ValidOutfit, so that it is saved, sent and kept in ghosts as any outfit is; empty if it would be too long.
std::string WriteRecipe(const Recipe& recipe);
// From such a text, which can come from anybody. False if it isn't one; a build beyond the limits is brought within them.
bool ReadRecipe(std::string_view text, Recipe& out);

// Whose voice somebody has: their own, or for one that was made (`outfit` is then their recipe) that of whose body they have.
std::string VoiceOf(const std::string& characterId, std::string_view outfit);

// Puts one together. `base` and `from` are the characters of the recipe, as their games load them; one of `from` may be null for the
// base's. `out` has a bone for each BodyPart and no moves: every game takes it in as another game's character (Style::AdaptCharacter).
bool MakeCharacter(const Recipe& recipe, const Character& base, const std::array<const Character*, kRegions>& from, Character& out, std::string* error);

// The game id of characters that were made.
inline constexpr const char* kMadeGame = "made";
// How bright white is on them, whichever game a piece is from (Content::PaintWhite).
inline constexpr u8 kMadeWhite = 255;
// Loads what a recipe asks for from the games there are, and makes it.
bool LoadMade(const Recipe& recipe, const std::vector<BoardGame>& games, Character& out, std::string* error);
// The content of made characters, as if they had a game of their own: an id is "made/rider/<which>", and their outfit is the recipe.
std::unique_ptr<Content> MakeMadeContent(std::vector<BoardGame> games);

}  // namespace ssx::online
