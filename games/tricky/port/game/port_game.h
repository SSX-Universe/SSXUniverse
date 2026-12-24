// What the Tricky port's game-side code asks of the module (host/module.cpp). After SSX 3's game/port_game.h.
#pragma once

namespace port {

// The game itself: the boot sequence, then the game's main loop (game/boot_native.cpp).
int run_game(int argc, char** argv);

// The host holds the game (its in-game menu is open): the game's time waits.
bool host_holding();

// The host has asked the game to end.
bool quit_requested();

} // namespace port
