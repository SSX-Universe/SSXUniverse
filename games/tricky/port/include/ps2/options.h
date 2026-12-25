// The game's own options, which the launcher has instead (port/game/options_native.cpp), as in SSX 3's port: choosing
// Options in any of the game's menus opens the launcher's, and what it says is put into the game's options as it runs.
#ifndef PS2_OPTIONS_H
#define PS2_OPTIONS_H

class cGame;

// Options was chosen: opens the launcher's menu, in place of the game's own screen.
void port_open_options();

// The text to show for a string of the game's table: `own`, or what it says now that Options leads to the launcher.
const unsigned short* port_option_text(const void* table, int id, const unsigned short* own);

// The same for what belongs to a race's riders and views, before each of its updates.
void port_update_race_options(cGame* game);

// What the game's options had that the launcher's don't (saving, loading and the credits; in a race the brightness and
// the song) is reached from the launcher's menu as well. Called while a screen that can go there is up: whether the
// player has chosen to.
bool port_front_end_options_chosen();
bool port_pause_options_chosen();

#endif
