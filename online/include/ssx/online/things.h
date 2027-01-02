#pragma once

#include "ssx/core/types.h"
#include "ssx/online/course_effects.h"
#include "ssx/online/placement.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online {

class CourseLife;
class CourseSounds;
class Ground;
struct CourseRoute;
enum class EventKind : u8;

// What a course's own game has to know of a race on it by another game's rules (CourseDetails::NewLife).
struct LifeRace {
  EventKind kind{};
  size_t riders = 0;
  size_t players = 1;  // of them, from the first on, who play at this window: each has a view
  std::string_view courseId;           // which of the game's courses it is
  const CourseRoute* route = nullptr;  // its way down; null where nobody knows
  Vec3 start, direction;               // of the first rider, whom this machine moves
  bool otherRules = false;             // they ride by another game's rules, and may be out of the gate quicker than its own
  bool sharesCollectables = true;      // what a rider takes is gone for the others; else each has their own (SharesCollectables)
};

// Things on a course that riders set going: signs that break, barrels to knock over, power-ups to take. What each of them
// does is its own game's business, whose style of play says where they are after every step. With another game's style the
// course's own game does (CourseLife), or they just stand there.

// One of them, as it stands until something happens.
struct CourseThing {
  std::vector<Placement> pieces;  // what its parts (CoursePart::piece) and lights hang on
  bool shown = true;
};

// How one is right now.
struct ThingNow {
  bool shown = true;
  float strength = 1.0f;  // below 1 it is seen through
  std::vector<Placement> pieces;  // as many as it has, or that many again for each further copy of it
  i32 picture = -1;  // which of its materials' flipbooks' pictures it shows; below 0 they turn by the course's time
  std::vector<u8> pictures;  // the same for each of `pieces`, where they differ
  bool jumps = false;  // its pieces are put where they are, not moved there: they aren't between two places in between two steps
  std::optional<Vec2> scroll;  // how far its textures have slid, in place of what its materials say
  u8 look = 0;  // which of its parts are to be seen: those with this CoursePart::look
};

// Something flat that is bent out of shape, such as a fence somebody hit: a grid of points in place of the thing.
struct CourseSheet {
  static constexpr size_t kRows = 2;
  u32 material = 0;
  u32 number = 0;  // tells it from the others: one keeps its number
  std::vector<Vec3> points;  // on the course, row by row, as many in each
  // At the corners: the first row's two ends, then the second's.
  std::array<Vec2, 4> uv;
  std::array<std::array<u8, 4>, 4> colours{};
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
  std::vector<CourseSheet> sheets;
};

// Between two steps, for a picture taken in between. A course has hundreds, so `at` is one that is used again and again.
void Between(const ThingsNow& from, const ThingsNow& to, float part, ThingsNow& at);

// What a game's content keeps about a course for its own style of play, such as what its things do: nobody else looks into it.
class CourseMap;  // course_map.h

class CourseDetails {
public:
  virtual ~CourseDetails() = default;
  virtual const char* GameId() const = 0;
  // What makes its things do what they do when it is ridden by another game's rules (course_life.h), for one race. `ground`
  // is the course's, and has to outlive it. Null where the game has nothing for that.
  virtual std::unique_ptr<CourseLife> NewLife(Ground& ground, const LifeRace& race) const;
  // How long an event lasts on it then, in seconds, if its game says so: what Style::TimeLimit is for a game's own courses.
  virtual std::optional<double> TimeLimit(std::string_view courseId, EventKind kind) const {
    (void)courseId, (void)kind;
    return std::nullopt;
  }
  // Whether that has what is heard as the starting gate opens, on the courses that have a gate. Otherwise a style whose own
  // courses have such a sound brings it along.
  virtual bool GateSounds() const { return false; }
  // What is heard of it then; it takes a moment to read. Null where there is nothing, or if it can't be read.
  virtual std::unique_ptr<CourseSounds> LoadSounds(std::string* error) const;
  // The game's map to go from place to place by in a freeride, whichever game is played; it takes a moment to read. Null for a
  // course that has none, or if it can't be read. It must not outlive this.
  virtual std::unique_ptr<CourseMap> LoadMap(std::string* error) const;
};

}  // namespace ssx::online
