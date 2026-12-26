// The weather's side towards the port (ps2/weather.h has the game's).
#ifndef PORT_GAME_WEATHER_H
#define PORT_GAME_WEATHER_H

#include <stdint.h>

class cAI;
struct t3Vector;

namespace port {

struct RaceRules;

namespace weather {

// The kinds, as RaceRules keeps them (saved with replays: add new ones at the end).
enum Kind : uint8_t {
    kCourse, kClear, kLightSnow, kSnow, kHeavySnow, kBlizzard, kWind, kRain, kThunderstorm, kHail, kFire, kKinds
};

// The player's setting into the rules.
void wanted(RaceRules* rules);

// After every update of a race: moves it all on, and hail hits riders.
void update(cAI* ai);

// Whether things of the course burn in the view being drawn, and a place on one of them that does.
bool burning();
void burn(const float* at, float size, uint32_t seed);

// Adds what it sounds like to a block of the mixer's (the sound thread).
void mix(float* left, float* right, int frames, int rate);

} // namespace weather
} // namespace port

#endif
