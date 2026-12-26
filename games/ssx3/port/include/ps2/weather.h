// The weather the player chose for races (Settings > Games > SSX 3 > Weather, port/game/weather.cpp), where the game's
// own code has to know. With "The course's own" all of these leave things as they are.
#ifndef PS2_WEATHER_H
#define PS2_WEATHER_H

struct tWorldPainterSnowfallParameters;

// The snow falling in a view, on top of what the course's areas say.
void port_weather_snow(int view, tWorldPainterSnowfallParameters& params);
// The same for the fog, the tint and the lightning just set for a view (cVisualEffectsMan::commonUpdate).
void port_weather_look(int view);
// How much of the sun and its flares shows, 0 to 1.
float port_weather_sun();
// The wind that pushes players: how strong (km/h) and where to (degrees).
float port_weather_wind(float own);
float port_weather_wind_angle(float own);
// How much of the difference between the wind's speed and the rider's pushes them, given that speed.
float port_weather_push(float difference, float wind);
// How hard flags blow, 0 to 1.
float port_weather_flags(float own);
// Once a view's world is drawn: rain, hail and fire.
void port_weather_render(int view);

#endif
