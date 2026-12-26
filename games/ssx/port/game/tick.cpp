// The race's update rate (ps2/tick.h). For now SSX updates 60 times a second, as on the PS2: what lets it change
// (games/tricky/port/game/tick.cpp) comes once the races run. The game's code already asks for its steps here.
#include "common.h"

#include "port_game.h"
#include "ps2/tick.h"

int port_tick_hz = 60;
float port_tick_dt = 1.0f / 60.0f;
float port_tick_scale = 1.0f;
bool port_tick_frame60 = true;

int port::tick_clock_hz()
{
    return port_tick_hz;
}

bool port_uncapped()
{
    return false;
}

bool port_mirror_mode()
{
    return false;
}

int port_rule_difficulty()
{
    return 0;
}

bool port_test_seed(unsigned int* seed)
{
    const int option = port::test_seed();
    if (option <= 0) return false;
    *seed = (unsigned int)option;
    return true;
}

void port_test_race_start() {}
