#pragma once

#include "ssx/core/types.h"
#include "ssx/online/course_effects.h"
#include "ssx/online/placement.h"

#include <vector>

namespace ssx::online {

// Things on a course that riders set going: signs that break, barrels to knock over, power-ups to take. What each of them
// does is its own game's business, whose style of play says where they are after every step. With another game's style they
// just stand there.

// One of them, as it stands until something happens.
struct CourseThing {
  std::vector<Placement> pieces;  // what its parts (CoursePart::piece) and lights hang on
  bool shown = true;
};

// How one is right now.
struct ThingNow {
  bool shown = true;
  float strength = 1.0f;  // below 1 it is seen through
  std::vector<Placement> pieces;  // as many as it has
};

// Particles from something that happened, rather than without end.
struct CourseBurst {
  CourseEmitter emitter;  // its place included; `count` is how many there are in all
  float age = 0.0f;       // seconds since it began
  float lasts = 0.0f;     // seconds over which they appear; below 0 it goes on without end
  u32 number = 0;         // tells it from the others: one keeps its number
  float stopped = -1.0f;  // seconds since it was told to stop, below 0 if it wasn't; what it made until then lives on
  // For one that moves: where it was and how fast its particles set off, the latest last, `every` seconds apart.
  struct Then {
    Vec3 place, velocity;
  };
  std::vector<Then> past;
  float every = 0.0f;
};

struct ThingsNow {
  std::vector<ThingNow> things;     // each of Course::things, or none at all if none of them changes
  std::vector<CourseHalo> halos;    // theirs, on the course
  std::vector<CourseBurst> bursts;
};

// Between two steps, for a picture taken in between.
ThingsNow Between(const ThingsNow& from, const ThingsNow& to, float part);

// What a game's content keeps about a course for its own style of play, such as what its things do: nobody else looks into it.
class CourseDetails {
public:
  virtual ~CourseDetails() = default;
  virtual const char* GameId() const = 0;
};

}  // namespace ssx::online
