// The game's own options, which the launcher has instead (port/game/options_native.cpp): choosing Options in any of the
// game's menus opens the launcher's, and what it says is put into the game's options as it runs.
#ifndef PS2_OPTIONS_H
#define PS2_OPTIONS_H

class cAI;
class cUIEngine;

// Options was chosen: opens the launcher's menu, in place of the game's own screen.
void port_open_options();
// Whether that happened since the last call: the menu it was pressed in then stays as it is.
bool port_options_opened();

// Every update: brings the game's options up to date with the launcher's.
void port_update_options();
// The same for what belongs to a race's riders and views, after the AI's update.
void port_update_race_options(cAI* ai);

// What the game's Options screen had that isn't an option (saving, loading, cheat codes, the credits) is reached from the
// launcher's menu as well. After the front end's update: opens that screen, with only those left on it, when asked for.
void port_front_end_updated(cUIEngine* ui);
// While a pause menu that can save is up: whether the player has chosen to.
bool port_save_chosen();

// The player's controls (an index into cSSXApp::InputMaps), or `own` for a player without a setting.
int port_controls(int player, int own);

// How loud the player wants music, effects and voices, 0..1.
enum ePortSound { kPortSoundMusic, kPortSoundEffects, kPortSoundVoice };
float port_sound_volume(ePortSound kind);

#endif
