// What the launcher's Cheats page (port/game/cheats.cpp) changes in the game's own code.
#ifndef PS2_CHEATS_H
#define PS2_CHEATS_H

// The sky section (a BE section ID, 44 to 48) to load for a location that has `sky`: the player's choice, else `sky`.
int port_choose_sky(int sky);

// Whether times show as minutes, seconds and milliseconds instead of the PS2's whole seconds: a
// setting (time_milliseconds), not a cheat, read as times are drawn.
bool port_time_milliseconds();
// Such a time as text, from 60ths of a second. The text is good until the next call.
char* port_time_text(int ticks);

// Whether the race HUD is hidden.
bool port_hud_hidden();

#endif
