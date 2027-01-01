#pragma once

#include "ssx/core/types.h"

#include <string>
#include <vector>

namespace ssx::launcher {

// Games, SSX Online, the Workshop and Install Extras share one selection list.
enum class EntryKind { Game, Online, Workshop, Extras };

// Stages of the install pipeline (see ROADMAP "Install pipeline"). The player only ever
// sees Install -> Copying -> Unpacking -> Play. Queued waits for another game's turn to end,
// and Removing is an uninstall in progress.
enum class InstallState { NotInstalled, Queued, Copying, Unpacking, Installed, Removing };

struct GameEntry {
  std::string id;    // matches the game's importer id (games/<title>), e.g. "ssx3"
  std::string name;
  int year = 0;
  EntryKind kind = EntryKind::Game;
  InstallState state = InstallState::NotInstalled;
  float progress = 0.0f;  // 0..1, meaningful while Copying or Unpacking
  bool started = true;       // false: work on hosting it hasn't begun; the list leaves it out until asked (U)
  bool available = true;  // false: cannot be launched yet; `unavailableReason` says why
  std::string unavailableReason;
  std::string versionLabel;  // installed version, e.g. "PlayStation 2 · NTSC-U"
  std::string logoPath;      // full logo extracted at install (TGA); empty = show the name as text
  std::string artDir;        // the install's art folder (install::kArt*); empty when not installed
  u64 keptImageBytes = 0;    // what the kept copy of its disc image takes; 0: there is none
};

// The committed games plus SSX Online, all not installed. The install controller fills in
// real install states from the library.
std::vector<GameEntry> CreateDefaultCatalog();

}  // namespace ssx::launcher
