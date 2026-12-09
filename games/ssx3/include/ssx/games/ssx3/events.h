#pragma once

#include <string>
#include <vector>

namespace ssx::games::ssx3 {

enum class CourseType { Race, Slopestyle, BigAir, HalfPipe, Backcountry, PeakRace };
const char* CourseTypeName(CourseType type);

// One of SSX 3's event courses. A stand-in for the content provider the host API will
// define (ROADMAP Phase 9): plain facts about the game, no game data.
struct EventCourse {
  const char* code;       // the game's own course code, e.g. "ARA1"; empty for peak races.
                          // Also the course's picture: <art>/courses/<code>.tga
  const char* name;       // full name
  const char* shortName;  // the game's short name
  int peak;               // 1-3
  CourseType type;
};

const std::vector<EventCourse>& EventCourses();

// One of SSX 3's riders.
struct EventCharacter {
  int id;                // the game's own character id; -1 where not known yet
  const char* exeName;   // the name as the executable spells it (often shortened); "" where not known
  const char* name;      // full name, shown to the player
  const char* artKey;    // portrait: <art>/characters/<artKey>.tga (the file may be missing)
};

// Sorted by id; riders whose id is not known yet come first.
const std::vector<EventCharacter>& EventCharacters();

}  // namespace ssx::games::ssx3
