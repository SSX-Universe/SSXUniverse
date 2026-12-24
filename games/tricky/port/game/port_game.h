// What the Tricky port's game-side code asks of the module (host/module.cpp). After SSX 3's game/port_game.h.
#pragma once

#include <stdint.h>

namespace port {

// The game itself: the boot sequence, then the game's main loop (game/boot_native.cpp).
int run_game(int argc, char** argv);

// The host holds the game (its in-game menu is open): the game's time waits.
bool host_holding();

// The host has asked the game to end.
bool quit_requested();

// Player port's controller as a DualShock 2 reports it: the buttons active low, the sticks 0..255 with 0x80 in the
// middle, and the 12 pressure bytes (right, left, up, down, triangle, circle, cross, square, L1, R1, L2, R2). False
// when no controller is there. SSX 3's port's.
struct PadState {
    uint16_t buttons;
    uint8_t rx, ry, lx, ly;
    uint8_t pressure[12];
};
bool read_pad(int port, PadState* state);
// Runs the pad's two motors, 0..1, until the next call.
void rumble(int port, float large, float small);

} // namespace port
