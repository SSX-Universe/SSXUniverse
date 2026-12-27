#pragma once

#include <vector>

namespace ssx::games::ssx {

// One of SSX (2000)'s courses, as SSX Online's lobby lists them: plain facts about the game, no game data.
struct EventCourse {
  int id;            // the game's own number for it (its place in the decomp's gVenueRecords)
  const char* code;  // what its files are called: DATA/MODELS/<code>.BIG. Also its picture: <art>/courses/<code>.tga
  const char* name;
  bool showoffOnly = false;  // the game has no race on it
};

// In the order they are won in. Without the warm-up course, which is for the lessons, and the two whose files aren't on the
// disc (Ramstein Blitzschlag and the Big Air Dome).
const std::vector<EventCourse>& EventCourses();

// One of SSX (2000)'s riders.
struct EventCharacter {
  int id;              // the game's own number for them (tGameRider in the decomp)
  const char* name;    // for the player
  const char* artKey;  // what their files are called. Also their portrait, if the disc has one:
                       // <art>/characters/<artKey>.tga
};

// Sorted by id, from 0 on. The first eight are those a player can be in the game (kOwnRiders). The other sixteen only race
// against them there: they have one outfit and one board each, and neither a portrait nor a voice.
inline constexpr int kOwnRiders = 8;
const std::vector<EventCharacter>& EventCharacters();

}  // namespace ssx::games::ssx
