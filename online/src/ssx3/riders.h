#pragma once

// Loads an SSX 3 rider from the player's install: what they wear, put on one skeleton, and the animations they move by.
#include "../outfit_paint.h"
#include "animations.h"
#include "ssx/online/content.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

// By the rider's key, such as "zoe" (EventCharacter::artKey). False (with `error`) if there is none, or a file can't be read.
// `outfit` is a Clothes::Text, then what else is chosen; clothes that can't be worn give the usual ones. `painting`: Content::LoadPainted.
bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view outfit, online::Character& out, std::string* error, const online::Painting* painting = nullptr, std::span<const online::ModOutfit> mods = {});

// What another game's character needs to ride here: the bones of this rider's body and board, how this game has them ride
// (who, which foot, how large), and the moves for those, once their bones are as long as the character's.
struct RidersBones {
  Skeleton skeleton;
  Build build;
};
bool ReadBones(const std::string& filesDir, std::string_view key, std::string_view wear, RidersBones& out, std::string* error);
std::shared_ptr<const RiderMoves> MovesFor(const std::string& filesDir, Skeleton skeleton, const Build& build, std::string* error);

// The pictures of what they can wear, with the names the game has for them, or kModIcon and the id of a mod's piece that has one, in the order of Wardrobe::Pictures. None if they
// can't be read.
struct ClothesPictures {
  std::vector<Image> pictures;
  std::vector<std::string> names;
};
inline constexpr const char* kModIcon = "mod:";
ClothesPictures ReadClothesPictures(const std::string& filesDir, std::string_view key, std::span<const online::ModOutfit> mods = {});

// What they have to choose from, with `outfit` on. Null (with `error`) for who has nothing else to wear.
std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error, std::span<const online::ModOutfit> mods = {}, std::vector<online::BoardGame> boardGames = {});
// Content::OpenClothes.
std::unique_ptr<online::Wardrobe> OpenClothes(const std::string& filesDir, std::string_view key, std::string_view clothes, std::string* error);

// Content::Boards and LoadRiderBoard: every rider's that can be bought, by the piece's number in the table.
std::vector<online::RidersBoards> EveryonesBoards(const std::string& filesDir);
bool LoadRiderBoard(const std::string& filesDir, std::string_view key, int piece, online::Figure& out, std::string* error);
// The models its boards have, each with a layout of its own for the picture: how it is named in a BoardType's id, what is in the
// names of its pictures (mac_bord_A01.ssh), and the game's name for it. The first are every rider's; then come those that only a
// cheat character has, called after them. The North West Legend has none, and the other cheat characters ride a snowboard.
struct BoardModel {
  const char* code;
  const char* picture;
  const char* name;
  const char* rider = nullptr;  // whose, by EventCharacter::artKey
};
inline constexpr BoardModel kBoardModels[] = {
    {"snowboard", "_bord_A", "Snowboard"}, {"skateboard", "_bord_C", "Skateboard Deck"}, {"surfboard", "_bord_H", "Surfs Up"},
    {"cardboard", "_bord_I", "No Allowance"}, {"snowskate", "_bord_J", "Snowskate"}, {"ssx3000", "_bord_L", "SSX 3000"},
    {"cudmore", "_bord_", "Cudmore the Cow", "cudmore"}, {"bunnysan", "_bord_", "Bunny San", "bunnysan"}, {"churchill", "_bord_", "Churchill", "churchill"},
    {"gutless", "_bord_", "Gutless", "gutless"}, {"snowballs", "_bord_", "Snow Balls", "snowballs"}, {"canhuck", "_bord_", "Canhuck", "canhuck"},
    {"myth", "_eata_", "Far East Myth", "myth"}};
// Content::LoadBoard.
bool LoadBoard(const std::string& filesDir, const BoardModel& model, const online::Painting& painting, online::Figure& out, std::string* error);

// The game's own screen for choosing among it (dressing.cpp).
std::unique_ptr<online::DressingRoom> LoadEquipScreen(const std::string& filesDir, std::string_view key, std::span<const online::ModOutfit> mods, std::string* error);

// The game's gondola is small for a whole party: in ours each end is this much further from the middle (m). Only what lies
// between them is longer, so that everybody in a scene still touches what they sit on, lean on or hold.
inline constexpr float kLongerGondola = 0.6f;

// How the gondola's ride shakes the camera and sounds, from one of the game's scenes there, which all have the same. Nothing if the
// scene can't be read.
online::WaitingRoom::Ride GondolaRide(const std::string& filesDir);

// Has a rider that this read stand as in the game's equipment screen. `light` is the light there is on them.
std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& rider, const online::LightAround& light, std::string* error);
// The pictures of what riders throw up and what burns on them, by the game's numbers for its effect textures (its table in
// visualfx/boardtrailfx.cpp): only those that are used, the rest are empty.
std::vector<Image> ThrownPictures(const std::string& filesDir);
// The name of that light in the game's table, by the rider's number there (cFERider::render).
std::string_view FrontEndLight(const online::Character& rider);

}  // namespace ssx::online::ssx3
