#pragma once

#include <vector>

namespace ssx::games::tricky {

// One of SSX Tricky's courses, as SSX Online's lobby lists them: plain facts about the game, no game data.
struct EventCourse {
  int id;            // the game's own number for it (tVenue in the decomp)
  const char* code;  // what its files are called: DATA/MODELS/<code>.BIG. Also its picture: <art>/courses/<code>.tga
  const char* name;
  bool showoffOnly = false;  // the game has no race on it
};

// In the order of the game's own menu. Without the Big Air Dome, which isn't on the disc, and the trick tutorial.
const std::vector<EventCourse>& EventCourses();

// One of SSX Tricky's riders.
struct EventCharacter {
  int id;              // the game's own number for them (tRiderId in the decomp)
  const char* name;    // for the player
  const char* artKey;  // what their files are called, as DATA/CHAR's <artKey>_body.mpf. Also their portrait:
                       // <art>/characters/<artKey>.tga (the file may be missing)
  bool cheat = false;  // only there with a cheat: never a computer rider
};

// Sorted by id, 0 to 11, and after them the one that a cheat brings (12, the game's place for his files).
const std::vector<EventCharacter>& EventCharacters();

}  // namespace ssx::games::tricky
