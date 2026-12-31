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
#include "ssx/core/types.h"

#include <map>
#include <atomic>
#include <string>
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
  // ("Icon.png"), for the lists they are chosen from.
  bool pieces = false;
  std::string board;                    // in the archive: a board's texture file, which one that a mod brings is made from
};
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
struct FoundBoard {
  int type = 0;  // of the rules
  std::string id, name, picture;
};
std::vector<FoundBoard> FindBoards(const OutfitRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes);
std::vector<FoundOutfit> FindOutfits(const OutfitRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes);

struct ModPicture {
  std::string archive, file;  // the texture file, and the archive it is in or none, lower case
  u32 number = 0;
  std::string place;          // of the PNG or DDS (BC7) file, or its part of one (platform::PartReader)
};
struct ModFiles {
  ModFiles(std::string folder) : files(std::move(folder)) {}
  ModFiles(const char* folder) : files(folder) {}
  std::string files;  // may not be there
  std::vector<ModPicture> pictures = {};
  struct Course {
    std::string archive = {};  // of the game's that it is made from ("data/models/gari.big"); empty for a mod without one
    std::string id = {}, name = {}, about = {};  // the mod's, for the player
    std::string screen = {}, banner = {};        // PNGs to show it by, a square one and a wide one, or empty
  };
  Course course = {};
};

// `mods`: the folders of the mods' files, in the order they are used in, a later one over the ones before. `out` is a folder for
// the list ("files.txt") and what had to be made for it; it has to be there and empty. False (with `error`) if it can't be written.
bool BuildModOverlay(const std::string& installFiles, const std::vector<ModFiles>& mods, const std::string& out, ModOverlay& result, std::string& error,
                     const std::atomic<bool>* stop = nullptr,  // once it is true this gives up
                     const ModOutfits* outfits = nullptr);

// The mark of picture `id`, and which one some pixels are marked with (0: none). See games/common/port/mod_files.h.
constexpr size_t kPictureMark = 16;

}  // namespace ssx::games::common
