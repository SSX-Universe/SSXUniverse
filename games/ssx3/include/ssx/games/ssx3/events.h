#pragma once

#include <string>
#include <vector>

namespace ssx::games::ssx3 {

enum class CourseType { Race, Slopestyle, BigAir, HalfPipe, Backcountry, PeakRace, PeakJam };
const char* CourseTypeName(CourseType type);
bool ScoredByPoints(CourseType type);  // rather than by time

// One of SSX 3's event courses. A stand-in for the content provider the host API will
// define (ROADMAP Phase 9): plain facts about the game, no game data.
struct EventCourse {
  const char* code;       // the game's own course code, e.g. "ARA1"; empty for the events down a whole peak
                          // Also the course's picture: <art>/courses/<code>.tga
  const char* name;       // full name
  const char* shortName;  // the game's short name
  int peak;               // 1-3
  CourseType type;
};

const std::vector<EventCourse>& EventCourses();

// One of SSX 3's riders.
struct EventCharacter {
  int id;                // the game's own character id
  const char* exeName;   // the game's short name for the rider (CHARDB or the executable's table)
  const char* name;      // full name, shown to the player
  const char* artKey;    // portrait: <art>/characters/<artKey>.tga (the file may be missing)
};

// The hidden characters come after these. They have one outfit each.
inline constexpr int kOwnRiders = 10;

// Sorted by id, 0 to 29.
const std::vector<EventCharacter>& EventCharacters();

}  // namespace ssx::games::ssx3
