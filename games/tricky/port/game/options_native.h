// The launcher's settings and its Cheats page for SSX Tricky (options_native.cpp), as SSX 3's port has them.
#pragma once

#include <stdint.h>

struct SsxCheat;

// Takes up what changed in the launcher's settings and on its Cheats page. On the game's thread, before each update.
void port_update_options();

namespace port {

// What the player has chosen of the settings and cheats that change how a race goes (ps2/tick.h's port_rule_...).
enum tRaceRule {
    kRule_Boost = 1 << 0,
    kRule_Speed = 1 << 1,
    kRule_NoCatchUp = 1 << 2,
    kRule_DifficultyShift = 3, // three bits
    kRule_All = (1 << 6) - 1,
};
int race_rules();

namespace cheats {

// For the host, on its thread, while the game waits in present.
const SsxCheat* list(uint32_t* count);
int32_t get(const char* key);
void set(const char* key, int32_t value);

} // namespace cheats
} // namespace port
