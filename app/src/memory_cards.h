#pragma once

#include "ssx/launcher/memory_card_screen.h"

#include <string>
#include <vector>

namespace ssx::app {

// The PS2's memory cards, in the saves folder: card 1 is mc0/ in it, card 2 mc1/. Every PS2 game shares them, as on
// the console (the host API's memory_card_directory); a game's port keeps its card files there
// (games/ssx3/port/game/sdk_mc.cpp).
inline constexpr const char* kPs2MemoryCards = "PS2 Memory Cards";

// The cards as the launcher's memory card screen shows them. Card 2 is listed even while it doesn't exist yet, so that
// a save can be copied onto it.
std::vector<launcher::SaveShelf> GatherMemoryCards(const std::string& savesRoot);

// Saves from before the cards were shared (<saves>/<game id>/mc0 and mc1) go onto the shared cards, once. A save
// already on the shared card is left where it was, and logged. The games' own folders go once they are empty.
void MoveSavesToSharedCards(const std::string& savesRoot);

}  // namespace ssx::app
