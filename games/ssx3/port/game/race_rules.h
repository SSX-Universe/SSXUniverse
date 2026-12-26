// The settings and cheats that change how a race goes, as each of its updates had them: a replay plays the race again
// from its inputs, so it needs them to change where they did. What only changes the look isn't here.
#ifndef PORT_GAME_RACE_RULES_H
#define PORT_GAME_RACE_RULES_H

#include <stdint.h>

namespace port {

struct RaceRules {
    enum Cheat : uint32_t {
        kUnlimitedBoost = 1 << 0,
        kSpectral = 1 << 1,
        kMaxStats = 1 << 2,
        kNoSpeedLimit = 1 << 3,
        kFastAcceleration = 1 << 4,
        kNoReset = 1 << 5,
        kQuickRecovery = 1 << 6,
        kFreeze = 1 << 7,
        kFreezeOthers = 1 << 8,
        kSaveSpot = 1 << 9, // these two for one update
        kGoSpot = 1 << 10,
    };
    enum Difficulty : uint8_t { kOriginal, kEasy, kMedium, kHard, kExpert, kImpossible };

    uint32_t cheats = 0;
    uint8_t difficulty = kOriginal;
    uint8_t ability = 0; // 1 to 11, or 0 for the original's
    uint8_t racersWait = 1;
    uint8_t weather = 0; // weather.h's Kind; its wind and hail reach the riders

    bool has(Cheat cheat) const { return (cheats & cheat) != 0; }
    bool operator==(const RaceRules& o) const
    {
        return cheats == o.cheats && difficulty == o.difficulty && ability == o.ability && racersWait == o.racersWait &&
               weather == o.weather;
    }
};

// Those of this update: the player's, or in a replay the race's.
const RaceRules& race_rules();
// Whether this update of a replay is one the race's rules changed at, and what they were before. Only until
// race_rules_done, as updates also pass while a replay is paused.
bool race_rules_changed_in_replay(RaceRules* before);
void race_rules_done();

// Before every update, in the menus too: the player's own, which go unless a replay plays.
void race_rules_begin(const RaceRules& players);
void race_rules_end_playback();
// While recording, at an update; as playback comes to one; and as it jumps to one, before that update has run.
void race_rules_record(int tick);
void race_rules_playback(int tick);
void race_rules_jump(int tick);

// In a saved replay, after the update rates.
int race_rules_save(char* out, int size);
void race_rules_load(const char* data);
void race_rules_take_loaded();

} // namespace port

// The player's Racer settings into them (racers.cpp).
void port_racers_wanted(port::RaceRules* rules);

#endif
