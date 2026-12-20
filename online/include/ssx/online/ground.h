#pragma once

#include "ssx/core/types.h"
#include "ssx/online/areas.h"
#include "ssx/online/course_motion.h"
#include "ssx/online/placement.h"
#include "ssx/online/vec3.h"

#include <array>
#include <span>
#include <unordered_map>
#include <vector>

namespace ssx::online {

// What can be ridden on. A style of play decides how each feels.
enum class GroundKind : u8 {
  PackedSnow, LooseSnow, Powder, DeepPowder, Ice, Water, Slush, Rock, Gravel, Wood, Metal, Glass, Sand,
  OffTrack,  // deep snow beside the course, to be stopped by
  BlackIce, Grass, Pavement, Concrete,
  Hazard,    // rock to crash on
  Count
};

// A curved piece of ground.
struct GroundPatch {
  // The place at u and v, both 0 to 1: for k from 0 to 3, p[k] = ((c[4k] u + c[4k+1]) u + c[4k+2]) u + c[4k+3], and the
  // place is ((p[0] v + p[1]) v + p[2]) v + p[3].
  std::array<Vec3, 16> c;
  GroundKind kind = GroundKind::PackedSnow;
  bool resets = false;   // whoever touches it is put back on the course
  bool landing = false;  // riders in the air turn to meet it
  bool boosts = false;   // it speeds riders up
  bool lip = false;      // the edge of a halfpipe, to take off from
  bool halfpipe = false;  // part of a course that is all halfpipe
  // How much of the sun gets to it, 255 for all: in four by four spots, u first.
  std::array<u8, 16> sun{255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
};

struct Ball {
  Vec3 centre;
  float radius = 0.0f;
};

// What something solid is made of, in its own space: triangles, or balls, or with neither of them the box around it.
struct SolidShape {
  std::vector<Vec3> points;
  std::vector<std::array<u32, 3>> faces;  // in `points`, counter-clockwise from outside
  std::vector<Ball> balls;
  bool bothSides = false;  // the triangles are as hard from behind
  Vec3 low, high;          // the box around all of it
};

// Something solid that stands on the course: to ride on, or to bump into.
struct CourseSolid {
  u32 shape = 0;  // in Course::solidShapes
  Placement place;
  float size = 1.0f;
  i32 motion = -1;      // in Course::motions: it moves along, and `place` is inside that
  bool ridden = false;  // it counts as ground
  GroundKind kind = GroundKind::PackedSnow;
  float bounce = 0.0f;  // how much of the speed against it comes back, 0 to 1
};

// A rail to slide along: one of Course::paths.
struct CourseRail {
  i32 path = -1;
  GroundKind kind = GroundKind::Metal;
  bool slippery = false;  // harder to keep in the middle of
};

struct RailHit {
  Vec3 place;      // on the rail
  Vec3 direction;  // along it there, unit length
  u32 rail = 0;    // which one, for Ground::Rail
};

struct GroundHit {
  Vec3 place;
  Vec3 normal;         // unit length
  float along = 0.0f;  // how far along the line, 0 to 1
  u32 patch = 0;       // which piece of the ground, for Ground::Patch
  Vec3 velocity;       // of what was hit, m/s
  float u = 0.5f, v = 0.5f;  // where on the patch
};

// Where a body is inside something.
struct Touch {
  Vec3 place;
  Vec3 normal;         // the way out, unit length
  float depth = 0.0f;  // and how far that is
  u32 patch = 0;       // for Ground::Patch, if it is ground
  float bounce = 0.0f;
  Vec3 velocity;       // of what is touched, m/s
};

// A body as balls: the first holds all the others, and is looked at first.
struct Body {
  Ball around;
  std::span<const Ball> balls;
};

// A course's ground and the solid things on it, made to be asked where a line or a body meets them. Safe to ask from
// several threads while nobody calls MoveTo.
class Ground {
public:
  Ground() = default;
  explicit Ground(std::span<const GroundPatch> patches, std::span<const SolidShape> shapes = {}, std::span<const CourseSolid> solids = {},
                  std::span<const CourseMotion> motions = {}, std::span<const CoursePath> paths = {}, std::span<const CourseRail> rails = {});

  void SetWind(CourseAreas<CourseWind> wind) { wind_ = std::move(wind); }
  const CourseWind* WindAt(Vec3 place) const { return wind_.At(place); }  // null where none ever blows

  // Puts what moves where it is at that time on the course. `step` (seconds) is how long it is until the next time.
  void MoveTo(double time, double step);
  size_t Moving() const { return moving_; }

  // What a piece of ground is like. Solid things that are ridden on come after the patches, and have no curve.
  const GroundPatch& Patch(u32 index) const { return index < patches_.size() ? patches_[index].from : solidGround_[index - patches_.size()]; }
  size_t Count() const { return patches_.size() + solidGround_.size(); }
  size_t PatchCount() const { return patches_.size(); }  // without the things
  // Adds everything to ride on that the line from `start` to `end` meets to `hits`: one hit for each patch and each
  // triangle of a thing.
  void Hits(Vec3 start, Vec3 end, std::vector<GroundHit>& hits) const;
  // The same for things to bump into, of those that are made of triangles.
  void HitsThings(Vec3 start, Vec3 end, std::vector<GroundHit>& hits) const;
  // The hit nearest `wanted` along the line. False if there is none.
  bool Nearest(Vec3 start, Vec3 end, float wanted, GroundHit& hit) const;
  // How much of the sun gets to someone there, 0 to 1, going by the ground under them.
  float Sun(Vec3 place) const;

  // The place on a rail nearest to `place`, looking about `within` metres around. False if no rail is that close.
  bool NearestRail(Vec3 place, float within, RailHit& hit) const;
  const CourseRail& Rail(u32 index) const { return rails_[index]; }

  // Adds what of the ground the body is in to `touches`, but for what faces within about 37 degrees of `floor`: that is
  // ridden on, not run into.
  void TouchesGround(const Body& body, Vec3 floor, std::vector<Touch>& touches) const;
  // Adds the things to bump into that it is in.
  void TouchesThings(const Body& body, std::vector<Touch>& touches) const;

private:
  static constexpr u32 kPoints = 10;  // along each side of a patch
  struct Cell {
    GroundPatch from;
    Vec3 low, high;
    std::array<Vec3, kPoints * kPoints> points;
  };
  struct Solid {
    CourseSolid from;
    Placement place;    // now, on the course
    Placement next;     // and a step later
    Vec3 low, high;     // the box around it, as `place` has it
    float step = 1.0f;  // seconds from one to the other
    u32 ground = 0;     // its number for Patch
  };
  using Squares = std::unordered_map<u64, std::vector<u32>>;  // of the map seen from above: what is over each
  void Place(Solid& solid) const;
  Vec3 VelocityAt(const Solid& solid, Vec3 place) const;
  void HitsSolid(Vec3 start, Vec3 end, const Solid& solid, const SolidShape& shape, std::vector<GroundHit>& hits) const;
  void TouchesSolid(const Body& body, const Vec3* floor, const Solid& solid, const SolidShape& shape, std::vector<Touch>& touches) const;
  template <typename Use> void ForSolids(Vec3 low, Vec3 high, bool ridden, Use&& use) const;

  std::vector<Cell> patches_;
  Squares squares_;
  std::vector<SolidShape> shapes_;
  std::vector<Solid> solids_;  // those that move first
  size_t moving_ = 0;
  Squares solidSquares_;       // without those that move
  std::vector<GroundPatch> solidGround_;
  std::vector<CourseMotion> motions_;
  std::vector<CoursePath> paths_;
  std::vector<Placement> places_, nextPlaces_;
  struct RailPiece {
    u32 rail = 0;
    std::array<Vec3, 4> c;  // as CoursePath::Piece has them
    Vec3 low, high;
  };
  std::vector<CourseRail> rails_;
  std::vector<RailPiece> railPieces_;
  Squares railSquares_;
  CourseAreas<CourseWind> wind_;
};

}  // namespace ssx::online
