#pragma once

#include "ssx/core/types.h"
#include "ssx/online/vec3.h"

#include <span>
#include <vector>

namespace ssx::online {

// The way down a course, as lines that riders are followed along. Everyone's own machine works out from it how far a
// rider still has to go, where a lost one is put back, and which way is forward.

// A stretch of a line, by how far along it is. One that has no length is a place that is passed.
struct RouteMark {
  enum class Kind : u8 {
    Jump,       // nothing to stand on: who is put back here is put past it
    ResetFrom,  // who is put back here is put where it begins
    ResetTo,    // or where it ends
    Fork,       // another line may suit better from here
    Speed,      // best ridden at `speed`
    Rail,       // along a rail
    Press,      // up on one end of the board: the front one, or with `back` the other
    Checkpoint, // on the way: `seconds` more in an event against the clock for whoever is the first there
    Lap,        // where a round ends (CourseRoute::laps)
    Finish,
  } kind = Kind::Jump;
  float from = 0.0f, to = 0.0f;
  // For riders whom the machine moves, where a game's courses say it.
  float speed = 0.0f;                // m/s; with which a jump is best taken, too
  float seconds = 0.0f;
  bool back = false;
  bool spins = false, flips = false;  // what a jump is good for
  bool ontoRail = false, ontoPipe = false;  // and where it leads
};

struct RouteLine {
  std::vector<Vec3> points;  // two or more
  // How far along the line each point is, in metres from the first and never falling. A game may measure this its own way,
  // such as on the level, so that it isn't always the distance between them.
  std::vector<float> along;
  std::vector<RouteMark> marks;
  float left = 0.0f;         // of those in `ways`: how far it is to the finish from the first point
  bool resets = true;        // of those in `lines`: whether riders may be put back on it
  // Also of those, for riders whom the machine moves: for whom it is, between which speeds (m/s), and how much it is worth.
  bool easy = true, medium = true, hard = true, shortcut = false;
  float slowest = 0.0f, fastest = 1e9f;
  float worth = 0.0f;
};

struct CourseRoute {
  std::vector<RouteLine> ways;   // the course in pieces, one after another, by which progress is measured
  // For a course that is ridden round more than once: whoever passes the place `line` metres before the finish has done a
  // round of `length`, and the finish only counts once they have passed it `rounds` times after the first.
  struct Laps {
    i32 rounds = 0;  // 0: straight down to the finish
    float line = 0.0f, length = 0.0f;
  } laps;
  std::vector<RouteLine> lines;  // ways to ride it, side by side
  bool gate = true;  // riders wait in a starting gate; without one they sit in the snow until the race begins
  bool Known() const { return !ways.empty(); }
};

// For a line whose places are measured the plain way.
void MeasureLine(RouteLine& line);

// Leads a line that goes through something standing across it, from one end `from` to the other `to` as seen from above,
// round it by way of `around`, and back to itself past that if it goes on. What is marked along the part that is left out
// goes with it. False, and the line as it was, if it doesn't go through.
bool LeadRound(RouteLine& line, Vec3 from, Vec3 to, std::span<const Vec3> around);

bool ValidRoute(const CourseRoute& route);

float LengthOf(const RouteLine& line);

// Where a mark ends in a game's own units, of which a metre is `metre`: for one up to the very end of its line, exactly where
// the game has that, which is `length` as it adds it up. Rounding would have who is past the end just past the mark as well,
// and put back at the end of the line instead of where the mark says, over and over if there is nothing to stand on.
float MarkEnd(const RouteLine& line, const RouteMark& mark, float metre, float length);
Vec3 PlaceAlong(const RouteLine& line, float along);  // past its end, its last point
Vec3 HeadingAlong(const RouteLine& line, float along);

struct NearestOnLine {
  float along = 0.0f;  // how far along it
  Vec3 place;
  float aside = 0.0f;  // how far away that is, seen from above
  u32 part = 0;        // between which two points
};
// The nearest place as seen from above. With `from`, what was found last time, it looks on from there.
NearestOnLine FindNearest(const RouteLine& line, Vec3 at, const NearestOnLine* from = nullptr);

// Follows someone along a set of lines, and changes to another line when that suits better.
class RouteFollower {
public:
  // `lines` must outlive it.
  explicit RouteFollower(const std::vector<RouteLine>& lines) : lines_(&lines) {}
  void Start(Vec3 at, Vec3 velocity);
  // `look`: now and then, so that someone who has strayed looks for a nearer line.
  void Step(Vec3 at, Vec3 velocity, bool look);

  const RouteLine* Line() const { return line_; }  // null if there are none
  const NearestOnLine& Now() const { return now_; }
  Vec3 Ahead(float by = 7.96f) const;                // a place further along
  Vec3 Heading() const;                              // towards it, level
  float Left() const { return line_ ? line_->left - now_.along : 0.0f; }

private:
  void Change(Vec3 at, Vec3 velocity, bool other);
  const std::vector<RouteLine>* lines_;
  const RouteLine* line_ = nullptr;
  NearestOnLine now_;
};

// Where to put a rider who is lost at `at`, and which way they face. False if the route has no line for that.
bool FindResetPlace(const CourseRoute& route, Vec3 at, Vec3& place, Vec3& heading);

}  // namespace ssx::online
