#pragma once

// A catalog with fixed install states, so launcher tests do not depend on a real library.
#include "ssx/launcher/game_catalog.h"

namespace ssx::test {

inline std::vector<launcher::GameEntry> MockCatalog() {
  auto games = launcher::CreateDefaultCatalog();  // SSX, Tricky, SSX 3, On Tour, Blur, 2012, Online
  games[1].state = launcher::InstallState::Installed;
  games[2].state = launcher::InstallState::Installed;
  games[4].state = launcher::InstallState::Copying;
  games[4].progress = 0.42f;
  return games;
}

}  // namespace ssx::test
