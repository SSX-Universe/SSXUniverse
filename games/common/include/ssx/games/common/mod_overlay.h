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
// Whole files and folders can come together: the folder's go into the whole one.
#include "ssx/core/types.h"

#include <map>
#include <atomic>
#include <string>
#include <vector>

namespace ssx::games::common {

struct ModOverlay {
  int files = 0;     // the game's that are changed or added
  int pictures = 0;
  std::vector<std::string> notes;  // what of the mods had to be left out, and why
};

// `mods`: the folders of the mods' files, in the order they are used in, a later one over the ones before. `out` is a folder for
// the list ("files.txt") and what had to be made for it; it has to be there and empty. False (with `error`) if it can't be written.
bool BuildModOverlay(const std::string& installFiles, const std::vector<std::string>& mods, const std::string& out, ModOverlay& result, std::string& error,
                     const std::atomic<bool>* stop = nullptr);  // once `stop` is true it gives up

// The mark of picture `id`, and which one some pixels are marked with (0: none). See games/common/port/mod_files.h.
constexpr size_t kPictureMark = 16;

}  // namespace ssx::games::common
