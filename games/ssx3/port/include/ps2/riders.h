// Races with more riders than the PS2's six (Settings > Games > Race riders). Everything the game keeps per rider is
// sized by this; saves and network data keep their six.
#ifndef PS2_RIDERS_H
#define PS2_RIDERS_H

#define PORT_MAX_RIDERS 128

// How many computer riders a single event race has, from the race_riders option (which counts the player too) as it
// was when the event was set up (port_choose_riders, called by cGameModeMan::initGameMode).
int port_ai_riders();
void port_choose_riders();

#endif
