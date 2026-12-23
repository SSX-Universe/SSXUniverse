#pragma once

#include "ssx/launcher/launcher_screen.h"
#include "ssx/launcher/memory_card_screen.h"

#include <string>
#include <vector>

namespace ssx::app {

// The memory cards of every installed game, read from <saves>/<game id>/mc0 and mc1: the folders the PS2 games' ports
// keep their cards in (games/ssx3/port/game/sdk_mc.cpp). Card 2 is listed even while it doesn't exist yet, so that a
// save can be copied onto it.
std::vector<launcher::SaveShelf> GatherMemoryCards(const std::string& savesRoot, const std::vector<launcher::GameEntry>& games);

}  // namespace ssx::app
