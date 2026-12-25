#pragma once

#include "ssx/core/math.h"
#include "ssx/core/types.h"
#include "ssx/online/placement.h"

#include <array>
#include <vector>

namespace ssx::online {

// How things on a course move by themselves: textures that slide, parts that follow curves over time or a path through
// the course, and cloth in the wind. All of it depends on the time alone, so every player sees the same.

// A texture sliding over its surface, `speed` in textures per second for `on` seconds, then still for `off`.
struct CourseScroll {
  enum class Kind : u8 {
    Steady,
    BackAndForth,  // turns round after every `on`
    Eased,         // so too, but starting and stopping gently
  };
  Vec2 start;
  Vec2 speed;
  float on = 1.0f;
  float off = 0.0f;
  Kind kind = Kind::Steady;
  friend bool operator==(const CourseScroll&, const CourseScroll&) = default;

  Vec2 At(double time) const;
};

// Textures shown one after the other, over and over.
struct CourseFlipbook {
  std::vector<i32> textures;  // in Course::textures
  float perSecond = 1.0f;
};

// One value over time, in pieces that each are a cubic of the time: ((c0 t + c1) t + c2) t + c3.
struct CourseCurve {
  struct Piece {
    std::array<float, 4> c{};
    float start = 0.0f;
    float end = 0.0f;
  };
  float constant = 0.0f;  // without pieces
  std::vector<Piece> pieces;

  float At(float time) const;
};

// A path through the course, in cubic pieces laid end to end.
struct CoursePath {
  struct Piece {
    std::array<Vec3, 4> c;          // the place: ((c0 u + c1) u + c2) u + c3
    std::array<float, 4> along{};   // u, the same way, from the distance into the piece
    float start = 0.0f;             // how far along the path it begins
    float length = 0.0f;
  };
  std::vector<Piece> pieces;
  float length = 0.0f;

  // The place this far along (it goes round at the ends) and the direction there, not normalised.
  void At(float distance, Vec3& place, Vec3& direction) const;
};

// A wire along a path, such as a cable car's.
struct CourseCable {
  i32 path = -1;           // in Course::paths
  u32 material = 0;
  std::array<u8, 4> colour{};
  float radius = 0.02f;    // metres; far away it stays as wide as a line of a 448-line picture
};

// Something that moves. Parts that name it have their vertices in its space.
struct CourseMotion {
  enum class Repeat : u8 { Once, Loop, BackAndForth };
  i32 parent = -1;  // another motion, earlier in the list, that this one moves with
  Placement base;   // where it belongs when nothing moves it: in the parent's space, or the course

  // Along curves: the place (metres) and the angles (radians, around x, then y, then z), inside `base`.
  bool keyed = false;
  std::array<CourseCurve, 6> curves;
  float from = 0.0f, to = 0.0f;  // which stretch of the curves' time is played
  float begin = 0.0f;            // and where in it the course's time starts
  float rate = 1.0f;             // the curves' seconds per second; below 0 backwards
  Repeat repeat = Repeat::Loop;

  // Along a path, in place of `base`.
  i32 path = -1;  // in Course::paths
  float speed = 0.0f;     // m/s
  float distance = 0.0f;  // where it starts
  bool turns = true;      // faces along the path
  bool tilts = true;      // and up and down with it
  float heading = 0.0f;   // radians it is turned by on top of that
};

// The rotation by angles around x, then y, then z, as SSX's games keep them.
Placement FromAngles(Vec3 place, Vec3 angles);

// Where every motion has got to at `time` (seconds), in the course's space.
void EvaluateMotions(const std::vector<CourseMotion>& motions, const std::vector<CoursePath>& paths, double time,
                     std::vector<Placement>& out);

// A cloth held at one or more sides, in a wind that gets stronger and weaker.
struct CourseCloth {
  struct Wave {
    float speed = 0.0f;      // times a second, in full wind
    float size = 0.0f;       // metres
    float frequency = 0.0f;  // how many fit on the cloth
    float begin = 0.0f;      // how far it has got at the start, 0 to 1
  };
  u32 material = 0;
  Placement place;
  // The cloth's corners at rest, in `place`: the first side's two ends, then the other side's.
  std::array<Vec3, 4> corners;
  std::array<Vec2, 4> uv;
  std::array<std::array<u8, 4>, 4> colours{};  // baked light
  bool firstHeld = true, lastHeld = false;     // the sides from which and to which the waves run
  bool topHeld = false;                        // the edge between the corners 0 and 1
  // Two along the cloth, then two that ripple it both ways.
  std::array<Wave, 4> waves;
  bool sideways = false;  // those along the cloth only push it from side to side, rather than letting it gather
  Vec3 calm, windy;       // where no wind and full wind push it
  float leastWind = 0.0f;  // 0 to 1
  Vec2 scroll;            // textures per second
};

// A cloth as a grid of points: its columns run from the first side to the last, its rows from the top down.
constexpr size_t kClothColumns = 8, kClothRows = 5;
using ClothPoints = std::array<Vec3, kClothColumns * kClothRows>;
// Where the points are at `time` in a wind of that strength (WindAt), in the course's space.
ClothPoints ClothAt(const CourseCloth& cloth, double time, float wind);

// The wind's strength, 0 to 1, which moves to a new one every second. `gust` is the most it changes by.
float WindAt(double time, float gust);

}  // namespace ssx::online
