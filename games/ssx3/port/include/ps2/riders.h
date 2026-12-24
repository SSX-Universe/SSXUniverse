// Races with more riders than the PS2's six (Settings > Games > Race riders). Everything the game keeps per rider is
// sized by this; saves and network data keep their six.
#ifndef PS2_RIDERS_H
#define PS2_RIDERS_H

#define PORT_MAX_RIDERS 128

// How many computer riders a single event race has, from the race_riders option (which counts the player too) as it
// was when the event was set up (port_choose_riders, called by cGameModeMan::initGameMode).
int port_ai_riders();
void port_choose_riders();
// A saved replay's riders: into its header as it is saved, and back before the race it loads makes them.
void port_save_replay_riders(struct tReplayManSaveHeader* header);
void port_load_replay_riders(const struct tReplayManSaveHeader* header);

// How good the computer riders are, from the options racer_difficulty, racers_wait and racer_ability; `own` is the
// game's own value, which comes back when an option is left at the original's. They can change during a race
// (port_update_racers, port/game/racers.cpp).
int port_racer_level(int own);  // eBEDifficultyLevel
bool port_racer_expert();       // as with the game's Super AI rule
int port_racer_glue(int own);   // eGlueStrengthLevel
// Gives a computer rider the ability level the replay was recorded with, from its restored state.
void port_racer_ability_from_replay(class cRider* rider);
void port_update_racers(class cAI* ai);
// The Impossible difficulty: Expert and full abilities, with endless boost held wherever the line allows, quick recovery
// (both in port/game/cheats.cpp), and time that runs faster for them. Whether a rider has it is part of its recorded
// state, so a replay goes by the race's.
bool port_racer_impossible(const class cRider* rider);
bool port_racer_warp(const class cRider* rider, float lead, float* warp); // lead: how far ahead of the player, in cm
int port_racer_score(int score);                                         // of slopestyle opponents who aren't seen

#endif
