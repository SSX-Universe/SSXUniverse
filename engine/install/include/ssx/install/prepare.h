#pragma once

#include "ssx/install/importer.h"

#include <functional>
#include <string>
#include <vector>

namespace ssx::install {

inline constexpr const char* kAnyGame = "any";  // for a disc of whichever game

struct PrepareDisc {
  std::string gameId;  // or kAnyGame
  std::string path;  // a disc image; never changed. Or a folder: the game is there already
};

// Gets the library ready without a window, for a launcher that starts this program (docs/recomplauncher.md): installs each disc
// whose game isn't there yet, and unpacks again what an older importer made, from the kept image where there is one. What is
// ready stays as it is. `say` gets lines as RecompLauncher reads them: "progress <0 to 1> <text>", "wrong-input <game id>
// <reason>", and last on failure the reason. Returns the program's exit code. May be stopped at any time and run again.
int Prepare(const std::string& libraryRoot, const std::vector<const GameImporter*>& importers, const std::vector<PrepareDisc>& discs,
            const std::function<void(const std::string&)>& say);

// Written last in the library, and gone while anything is being made and once a game was uninstalled: RecompLauncher then has each
// game set up again, which asks for the disc of what is gone.
inline constexpr const char* kPreparedFile = "ready.txt";
bool MarkPrepared(const std::string& libraryRoot);

}  // namespace ssx::install
