#pragma once

// Lays a game's mods over its install (docs/plans/mod-format.md). Nothing is written to the install, and no archive is made
// anew: what comes out is a list that says, for every file the mods change, which pieces of which files it is made of. The
// game's port reads its files by that list (games/common/port/mod_files.h), so whichever way the game opens an archive, it
// finds the mods' files in it.
//
// - A file takes the place of the install's with the same path. New ones are added.
// - In a folder with an archive's name (with or without ".BIG"), files take the place of the archive's, or are added to it.
// - In a folder with a texture file's name (with or without ".SSH"), "0000.png", "0001.png" and so on take the place of its
//   pictures, counted from 0. The game keeps its own picture, with a mark in its first pixels by which the port knows which
//   PNG to show instead, at whatever size that has.
//
// - A mod can also bring pictures for textures by their place in the install (ModPicture), as packs for PCSX2 come to be
//   (texture_index.h). They go over what the mod's files do, but only where the texture file is still the game's own.
//
// Whole files and folders can come together: the folder's go into the whole one.
//
// Outfits are new ones that a game lists beside its own: in a folder of a mod's outfits, one folder for each, with an
// "outfit.json" and a PNG for each texture. Each becomes new files in the riders' archive, copies of the game's with such marks,
// and the list says whose they are. Boards are the same, with a "board.json" and one "Board.png".
//
// A mod can bring a course of its own (ModFiles::Course): what it has for the archive of one of the game's courses then changes
// a copy of that, which the list has beside the game's, for its port to ride in place of it. The mods that change the game's
// own course are in the copy too, under this one.
//
// Or any number of them, each a folder with its files straight in it and a "level.json" (FindLevels): these can have sounds,
// cameras and details of their own as well. Whatever such a course leaves out is that of the game's course it is based on.
#include "ssx/core/types.h"
#include "ssx/platform/file_part.h"

#include <atomic>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::games::common {

struct ModOverlay {
  int files = 0;     // the game's that are changed or added
  int pictures = 0;
  int outfits = 0;
  int boards = 0;
  int courses = 0;
  std::vector<std::string> notes;  // what of the mods had to be left out, and why
};

struct FoundBoard {
  int type = 0;  // of the rules
  std::string id, name, picture;
  std::string icon = {};  // the PNG for it in the lists of pieces, or empty
};

// How a game calls the textures that somebody wears.
struct OutfitRules {
  struct Who {
    std::string key, name;  // in the names of their files, and for the player
  };
  std::vector<Who> characters;
  std::string archive;  // in the install, lower case
  struct Texture {
    std::string name, part;  // "Suit", and "suit": the file is <key>1_suit.ssh, or <key>_suit.ssh if it is the same with every outfit
    bool perOutfit = false;
  };
  std::vector<Texture> textures;
  std::vector<std::string> boardTypes;  // for the player, in the order of the game's numbers; none if mods can't have boards
  // Whether its characters choose each piece of clothing: then an "outfit" is one of those, painted. It says which ("piece", the
  // game's number for it), and has one picture, which goes over that one's texture as somebody puts it on. It may have an icon too
  // ("Icon.png"), for the lists they are chosen from. Its boards are laid over the game's in the same way.
  bool pieces = false;
  std::function<std::string(const FoundBoard&)> drawIcon = {};  // makes one for such a board that has none, a PNG; empty if it can't
  std::string board;                    // in the archive: a board's texture file, which one that a mod brings is made from
};
// How bright white is in a game's texture (games/<title>/textures.h), by archive (or none) and file, lower case. Given for a mod
// whose pictures are as people see them, where white is 255; null for one that has them as the game does.
using TextureWhite = int (*)(const std::string& archive, const std::string& file);

struct ModOutfits {
  OutfitRules rules;
  struct Folder {
    std::string mod, path;  // the mod's id, by which a game remembers what somebody has on
  };
  std::vector<Folder> folders;
  std::vector<Folder> boards = {};
};

// The outfits in one of those folders. Those that can't be used are left out, with a line in `notes`.
struct FoundOutfit {
  std::string character, id, name;  // the character's key; "<mod>/<folder>"; what to list it as
  std::vector<std::pair<const OutfitRules::Texture*, std::string>> pictures;  // of the rules, and the PNG
  int piece = -1;  // which one it is painted over, where they choose each
  std::string icon = {};  // the PNG for it in the lists of those, or empty
};
std::vector<FoundBoard> FindBoards(const OutfitRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes);
std::vector<FoundOutfit> FindOutfits(const OutfitRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes);

struct ModPicture {
  std::string archive, file;  // the texture file, and the archive it is in or none, lower case
  u32 number = 0;
  std::string place;          // of the PNG or DDS (BC7) file, or its part of one (platform::PartReader)
  u32 width = 0, height = 0;  // of that, if it is known (PictureSize): else it is looked up, which for thousands takes a while
};
// What such a file says of its size; none if it can't be used.
struct PictureSize {
  u32 width = 0, height = 0;
  bool png = false;  // it is one, whether or not it can be used
};
PictureSize ReadPictureSize(platform::PartReader& reader, const std::string& place);
struct ModFiles {
  ModFiles(std::string folder) : files(std::move(folder)) {}
  ModFiles(const char* folder) : files(folder) {}
  std::string files;  // may not be there
  std::vector<ModPicture> pictures = {};
  // Files of `files` that lie elsewhere, such as in the mod's zip: thousands of files of their own take a slow disk minutes.
  struct Placed {
    std::string name;  // their path in there
    std::string path;  // the file that they are a part of
    u64 offset = 0, size = 0;
  };
  std::vector<Placed> placed = {};
  struct Course {
    std::string archive = {};  // of the game's that it is made from ("data/models/gari.big")
    std::string id = {}, name = {}, about = {};  // for the player
    std::string screen = {}, banner = {};        // PNGs to show it by, a square one and a wide one, or empty

    // Where empty is what the game's has.
    std::string code = {}, cameraOf = {};                    // LevelRules::Course's
    std::string picture = {};                                // the PNG in the folder that `screen` and `banner` are to be cut from
    std::string loadingIcon = {};                            // the PNG to be `banner` in place of that one
    std::vector<std::pair<std::string, std::string>> parts = {};    // for the archive: what comes after the code ("_sky.pbd"), and the file
    std::vector<std::pair<std::string, std::string>> banks = {};    // sound banks: the game's name for one, or a new one, and the file
    std::string bankList = {}, camera = {};                  // files
    std::vector<std::pair<std::string, std::string>> details = {};  // for the list (games/common/port/mod_files.h)
  };
  TextureWhite white = nullptr;
  std::vector<Course> levels = {};  // courses beside the game's, each from a folder of its own
};

// How a game's courses are kept, for those that mods bring in a folder of their own.
struct LevelRules {
  struct Course {
    std::string code, name;  // in the names of its files, lower case; for the player
    std::string camera;      // its camera file in the install, lower case
  };
  std::vector<Course> courses;
  std::string folder, bankFolder, bankArchive, bankList;  // in the install: "data/models/", "data/audio/", the archive in that and the list of banks
  // See games/tricky/levels.h.
  std::string (*checkCamera)(std::span<const u8> file) = nullptr;
  std::string (*mergeBanks)(std::string_view game, std::string_view own, const std::string& code, std::vector<std::string>& notes) = nullptr;
};

// What a course's file is, by the end of its name ("_sky.pbd", ".ssf"), or null for another file.
const char* LevelEnding(std::string_view name);

// The courses in the folder of a mod's levels, each with "<mod>/<its folder>" for an id, or the mod's own if it is the only one.
std::vector<ModFiles::Course> FindLevels(const LevelRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes);

// `mods`: the folders of the mods' files, in the order they are used in, a later one over the ones before. `out` is a folder for
// the list ("files.txt") and what had to be made for it; it has to be there and empty. False (with `error`) if it can't be written.
bool BuildModOverlay(const std::string& installFiles, const std::vector<ModFiles>& mods, const std::string& out, ModOverlay& result, std::string& error,
                     const std::atomic<bool>* stop = nullptr,  // once it is true this gives up
                     const ModOutfits* outfits = nullptr, const LevelRules* levels = nullptr);

// The mark of picture `id`, and which one some pixels are marked with (0: none). See games/common/port/mod_files.h.
constexpr size_t kPictureMark = 16;

}  // namespace ssx::games::common
