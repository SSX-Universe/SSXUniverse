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

class cRider;

// How fast the rider may go, in cm/s: `limit`, the game's own, or as good as none for a player with Uncapped speed.
float port_speed_limit(const cRider* rider, float limit);
bool port_speed_uncapped(const cRider* rider);
// What pushes the rider along the snow by itself or by boosting: `force`, or more of it with Fast acceleration.
float port_boost_force(const cRider* rider, float force);
// The game is about to put the rider back on the course by itself: whether No reset keeps them where they are. A rider
// lying after a fall, who would have stayed there until the reset, gets up on the spot.
bool port_reset_refused(cRider* rider);

// Before every update, in menus and pauses too: what the Cheats page gives the player.
void port_cheats_before_update();

#endif
